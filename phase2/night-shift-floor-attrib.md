# Floor lane F3 — TEV + vertex attribute path audit (tex 2097 static)

Source audit only (no code changed). Scope: `phase2/gl-layer/`
(`src/gl_core.c`, `src/gl_draw.c`, `src/gl_state.c`,
`src/jka_gl_internal.h`, `shader/vshader.pica`), the installed
citro3d/libctru headers + `libcitro3d.a` disassembly
(`/opt/devkitpro/libctru/`), and the renderer call sites in
`phase2/m2/rd-vanilla/tr_shade.cpp` / `tr_backend.cpp` where the
client texcoord pointers originate.

**Headline verdict: the GPU-side attribute interpretation is
provably correct and provably NOT aliased.** Every mechanism in
the assigned hypothesis space — tc1 loader aliasing tc0, wrong
per-field stride, float format/count mismatch, shader merging
the two texcoords, TEV stage↔unit↔texcoord mispairing, and
drawChunks chunk/base-offset errors at the floor batch's
144/108-vert counts — is **exonerated by source + citro3d
disassembly**, and most are additionally exonerated by the
known-good control: corridor walls (tex 2098, multitexture,
same batch shape) traverse the *identical* loaders, BufInfo,
shader and tevStage code and render correctly. The one genuinely
anomalous datum in the brief — identical `tptr` for both units
alongside *different* tc0/tc1 ranges — is **arithmetically
impossible through any fetch path in `gl_draw.c`**, which makes
it a client-pointer bookkeeping / measurement-point question,
not a GPU attribute question (Suspect 1). The Build 15
`tex2d[0]=0` gate found by lane F2 sits in front of all of this:
with it, stage 0 never samples tex 2097 at all in Build 15,
whatever the attributes do (Suspect 2, cross-lane).

---

## 1. The vertex layout vs the loaders — exact match, no padding, no alias

`JkaVertex` (`src/jka_gl_internal.h:31-36`):

```c
typedef struct {
    float pos[3];      /* bytes  0..11 */
    float col[4];      /* bytes 12..27 */
    float tc[2][2];    /* tc[0] bytes 28..35, tc[1] bytes 36..43 */
} JkaVertex;           /* 44 bytes */
```

All members are `float` arrays (4-byte alignment), so there is
**no padding anywhere**: field offsets are 0 / 12 / 28 / 36 and
`sizeof(JkaVertex) == 44` exactly. Any compiler inserting
padding would have to violate the C layout of an all-float
struct; the 44 B comment is arithmetic, not assertion.

AttrInfo loaders, set once at backend init
(`src/gl_core.c:288-293`):

```c
AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 3); /* v0 position   */
AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 4); /* v1 colour     */
AttrInfo_AddLoader(attr, 2, GPU_FLOAT, 2); /* v2 texcoord0  */
AttrInfo_AddLoader(attr, 3, GPU_FLOAT, 2); /* v3 texcoord1  */
```

Loader component sum = 3+4+2+2 = 11 floats = 44 B = the struct
stride passed to BufInfo (below). `GPU_FLOAT` is format 3
(`/opt/devkitpro/libctru/include/3ds/gpu/enums.h:299`), and
`AttrInfo_AddLoader` in `libcitro3d.a` (attribs.o, disassembled
for this audit) packs `(format & 3) | ((count-1) << 2)` as the
4-bit loader entry at slot = call order, and separately packs
the caller's `regId` into the AttrInfo permutation at that same
slot. Loaders are added in regId order 0,1,2,3, so AttrInfo's
permutation is the identity: **loader slot k feeds shader
register vk**.

## 2. BufInfo permutation 0x3210 — a second identity, decoded from citro3d itself

Both submission paths configure the buffer identically:

- `drawChunks`: `src/gl_core.c:887` —
  `BufInfo_Add(buf, jkaVBuf, sizeof(JkaVertex), 4, 0x3210);`
- `drawChunksIndexed`: `src/gl_core.c:913` — same call, verbatim.

`BufInfo_Add` (`libcitro3d.a` buffers.o, disassembled): stores
the permutation's low word **verbatim** into the buffer config's
`flags[0]`, and `(attribCount << 28) | (stride << 16)` into
`flags[1]`. The PICA200 vertex-loader semantics for the
permutation word are nibble-per-buffer-field, LSB first:
nibble k names the loader slot that consumes the k-th field in
the buffer. `0x3210` therefore reads:

| buffer field (in memory order) | bytes | nibble | → loader | → register |
|---|---|---|---|---|
| pos (3f) | 0..11 | 0 | slot 0 (FLOAT×3) | v0 |
| col (4f) | 12..27 | 1 | slot 1 (FLOAT×4) | v1 |
| tc[0] (2f) | 28..35 | 2 | slot 2 (FLOAT×2) | v2 |
| tc[1] (2f) | 36..43 | 3 | slot 3 (FLOAT×2) | v3 |

(Cross-check against the canonical citro3d idiom: a 3-field
pos/tex/normal vertex uses permutation `0x210` — exactly the
LSB-first identity for 3 fields. `0x3210` is the 4-field
identity.)

**Conclusion for assigned question (1): tc1's loader cannot
alias tc0.** The chain for tc1 is: struct bytes 36..43 →
BufInfo nibble 3 → loader slot 3 (FLOAT×2) → register v3. For
tc1 to sample tc0's values, one of the two identity
permutations, the loader table, or the struct offsets would
have to differ from the above — all four are pinned by source
or disassembly, and the walls control ( §5) exercises this
exact chain with a correct result. There is also exactly **one**
AttrInfo configuration site and **one** BufInfo call shape in
the whole programme: a tree-wide grep for
`AttrInfo|BufInfo|C3D_TexBind|C3D_SetTexEnv` outside
`gl_core.c` returns nothing in `gl-layer/src/` or
`m2/source/` — no second, divergent attribute setup exists for
any batch to fall into.

## 3. The vertex shader outputs both texcoords distinctly

`shader/vshader.pica:13-19, 35-37`:

```pica
.out outtc0 texcoord0
.out outtc1 texcoord1
.alias intc0 v2
.alias intc1 v3
...
mov outtc0, intc0
mov outtc1, intc1
```

Pure passthrough, no cross-write, no swizzle: `texcoord0`
output is fed only by v2, `texcoord1` only by v3. (The input
aliases match the AttrInfo loaders, as the shader's own header
comment requires.) A shader-side merge of the two sets is
**exonerated**.

## 4. TEV stage → texture unit → texcoord pairing

`tevStage` (`src/gl_core.c:538-588`) and its only call sites
(`src/gl_core.c:658-659`, inside `emitState`):

```c
GPU_TEVSRC texSrc = unit == 0 ? GPU_TEXTURE0 : GPU_TEXTURE1;   /* :541 */
...
tevStage(0, 0);
tevStage(1, 1);
```

Texture binding in the same function (`src/gl_core.c:650-657`):
for each unit u, `jkaTexReassert(u)` then
`C3D_TexBind(u, tex)` — unit index is passed through
untransformed. Stages 2–5 are forced to passthrough REPLACE of
`GPU_PREVIOUS` (`src/gl_core.c:660-671`), so no later stage can
re-sample a texture with a wrong coordinate set.

The pairing the brief asks about is **hardware-fixed on
PICA200 and not expressible in this layer at all**: a TEV source
of `GPU_TEXTURE0` samples texture unit 0 using the
`texcoord0` varying, and `GPU_TEXTURE1` unit 1 using
`texcoord1`. Neither `C3D_TexEnv` (see
`/opt/devkitpro/libctru/include/c3d/texenv.h` — src/func/op/
color/scale only) nor `C3D_Tex` carries a texcoord-index field,
so there is no register through which the layer *could* feed
unit 0's sampling with the texcoord1 varying. The only
layer-side mechanisms that can cross the two sets are in the
CPU fetch (§6, Suspect 1) and the deliberate debug swap
`tcMaybeSwap` (`src/gl_draw.c:82-93`, gated on `jkaTcSwap`,
STATELOG-proven to exchange the ranges exactly in P-D and to
be 0 in P-A/P-B/P-C — m3-ladder-mining.md §3.1).

**Conclusion for assigned question (2): the stage→unit→
texcoord pairing is correct by construction and has no
failure mode in this code.** `tevStage(0,0)`/`tevStage(1,1)`
is the only TEV programming in the programme.

One gate in front of the pairing, noted for completeness
(it is lane F2's convicted finding, not re-derived here):
`tevStage` first computes
`usable = jkaState.tex2d[unit] && jkaTexBoundHasImage(unit)`
(`src/gl_core.c:543`); an unusable stage becomes a passthrough
and its texture is never sampled, however correct the
attributes are. F2 proved Build 15 runs the floor batch with
`tex2d[0]=0` (LoadScreen desync), so in Build 15 stage 0 is
passthrough and tex 2097 is bound (`gl_core.c:656`) but never
sampled. That voids Build 15's *visual* test of everything in
this report; it does not affect Builds 13/14, where STATELOG
showed `tex2d[0]=1` on this batch and the static persisted —
for those builds the exonerations below stand at full weight.

## 5. The control batches — where the paths actually diverge

| | Floor (2097) | Walls (2098) | Ghoul2 chars |
|---|---|---|---|
| Entry | `DrawMultitextured` (`tr_shade.cpp:458-497`) → `jkaGLDrawElements` | same function, same stage shape | single-bundle stages → `jkaGLDrawElements` |
| Fetch | fast (both tc arrays) or generic | identical | fast **1U** variant (`fetchVertexFast1U`, `gl_draw.c:308-334`) — unit-1 array absent, `tc[1]` = current texcoord |
| Submit | expanded `drawChunks` (Builds ≤15) / indexed candidate (unnumbered) | identical | identical |
| AttrInfo / BufInfo / shader | the single global config of §1–§3 | identical | identical |
| TEV | stage0 MODULATE(2097), stage1 per phase | identical code, its own bound textures | stage0 only effectively |

Divergences are therefore limited to: (a) **which texture
object is bound** (outside this lane; FLOORLOG/TEXLIVE-cleared
in Build 15), (b) **per-phase TexEnv mode of unit 1** (STATELOG-
verified per phase, m3-ladder-mining.md §3.1), (c) **vertex
count** (§6.3 — no threshold is anywhere near), and (d) the
**tc value ranges** (tc0 out-of-range on the floor — but 296 of
316 temple wall faces also have out-of-range st and render
correctly, m3-floorhunt-build15.md, so range is not a
discriminator).

Note on the Ghoul2 control's limits: Ghoul2 renders correctly
but never consumes tc1, so it exonerates v0/v1/v2 only. The
**walls are the load-bearing control for the tc1 chain**: a
multitexture wall batch binds a diffuse on unit 0 and the
lightmap on unit 1, samples both through v2/v3 →
texcoord0/texcoord1 → GPU_TEXTURE0/GPU_TEXTURE1, and produces
correct detailed imagery. Every link assigned to this lane is
exercised by that control with a correct result.

## 6. Hypothesis space: "correct array values, garbage sampling"

### 6.1 Wrong attribute stride for one field — EXONERATED

There is no per-field stride on PICA200: one buffer, one
stride (44, `gl_core.c:887,913`), fields consumed sequentially
in loader-count order (3,4,2,2 floats). A stride error would
shift *every* field after the first and would corrupt walls
identically. The struct has no padding (§1), so the CPU-side
and GPU-side layouts coincide byte-for-byte.

### 6.2 Float format / loader-count mismatch — EXONERATED

All four loaders are `GPU_FLOAT` with counts 3/4/2/2
(`gl_core.c:290-293`); sum = 11 floats = stride. A count error
(e.g. colour as 3) would misalign tc0 *and* tc1 for every
batch, walls included. No other AttrInfo setup exists (§2).

### 6.3 drawChunks chunk-splitting at 144/108 verts — EXONERATED

`drawChunks` (`src/gl_core.c:870-889`): chunk threshold is
`JKA_VBUF_VERTS` = **65536** verts (`gl_core.c:233`); the loop
re-`BufInfo_Add`s the **same base pointer** `jkaVBuf` per chunk
and draws `C3D_DrawArrays(GPU_TRIANGLES, 0, chunk)` from the
chunk it just memcpy'd from `verts + offset`. At 144 or 108
verts there is exactly **one** chunk, `offset` is only ever 0,
and the split branch never executes. The indexed path
(`drawChunksIndexed`, `gl_core.c:900-929`) uploads the unique
verts once, calls `BufInfo_Add` once, and slices only the
*index* list at 65536 indices, triangle-aligned — the floor
batch's ≤144 indices are likewise a single slice. Walls submit
at varied counts through the same code, including counts in
the same range, correctly. No count-dependent divergence
exists between the floor batch and the controls anywhere in
either submit path. (The >65536-vert no-fence reuse hazard the
code logs once at `gl_core.c:880` is real but unreachable at
these counts, and it hazards the vertex buffer only.)

### 6.4 Interleaved buffer base offset for the floor's draw — EXONERATED

Every path lands the batch at offset 0 of the one linear
buffer: `drawChunks` memcpy's to `jkaVBuf` (never
`jkaVBuf + n`); the direct-fetch paths write `dv[i]` for
`i < trim` into `jkaBackend_DirectVerts(...)` == `jkaVBuf`
(`gl_core.c:934-938`) and `drawChunks`' pointer-identity check
(`verts + offset != jkaVBuf`, `gl_core.c:884`) correctly skips
the copy only in exactly that case; `submitConverted`
(`gl_draw.c:350-…`) passes triangle lists through un-offset for
`GL_TRIANGLES`. There is no per-batch base-offset state in the
layer at all — nothing batch-specific exists that *could* be
wrong for the floor alone on this axis.

### 6.5 State-change skip leaving stale GPU attribute/TEV state — EXONERATED for attributes, noted for TEV

`jkaSubmitInternal` skips `emitState` when a `memcmp` of
`jkaState` plus the bound-name check says nothing changed
(`gl_core.c:1011-1013`). This cannot stale the **attribute**
path: BufInfo is rebuilt inside `drawChunks` on *every* draw,
changed or not, and AttrInfo is set once at init and never
touched again — there is no cached attribute state to go
stale. It can in principle stale TEV/bind state, which is
exactly the Build 13 bug class already fixed by folding
`jkaEmittedTex[]` into the test (comment at
`gl_core.c:946-956`); F2's tex2d finding is a *value* bug in
`jkaState` itself, which the memcmp faithfully propagates, not
a skip bug.

### 6.6 The identical-tptr anomaly — NOT producible by the fetch code (see Suspect 1)

Brief's STATELOG facts for the floor batch: `tptr = 0x339870`,
`size=2`, `stride=0` for **both** units, yet tc0 range
s=[-1.5, 2.91] t=[-1, 2.5] and tc1 range [0.004, 0.98] ×
[0.004, 0.996]. (Contrast Build 12's log: the two pointers are
**distinct**, 0x336840 vs 0x338780 — m3-ladder-mining.md §3.1.)

Every fetch variant in `gl_draw.c` derives `tc[u]` from
`tptr[u]` or from a constant:

- generic `fetchVertex` (`gl_draw.c:163-196`): per unit,
  `fetchComp(&jkaState.tptr[u], idx, …)`, else the constant
  `jkaCurTC[u]`;
- fast `fetchVertexFast` (`gl_draw.c:279-306`):
  `memcpy(out->tc[u], fl->tcBase[u] + idx*8, 8)` where
  `tcBase[u]` is `tptr[u].ptr` verbatim (`gl_draw.c:255-266`);
- 1U variant (`gl_draw.c:308-334`): tc0 from `tcBase[0]`,
  tc1 = constant `jkaCurTC[1]`.

If `tptr[0].ptr == tptr[1].ptr` with equal size/stride at
fetch time, the first two variants yield `tc0[i] == tc1[i]`
for every vertex — the ranges could not differ. The 1U
variant yields a *constant* tc1 — its range could not be
[0.004, 0.98] × [0.004, 0.996]. And the renderer's own
wiring makes identical pointers surprising in the first
place: `DrawMultitextured` sets unit 0's pointer to
`svars.texcoords[0]` (`tr_shade.cpp:469`) and unit 1's to
`svars.texcoords[1]` (`tr_shade.cpp:485`), two arrays
`SHADER_MAX_VERTEXES × 8` bytes apart in `stageVars_t`
(`tr_local.h:1403`), reached via `GL_SelectTexture`, which
sets **both** ActiveTexture and ClientActiveTexture
(`tr_backend.cpp:84-…`), matching the layer's split
`activeUnit`/`clientActiveUnit` bookkeeping
(`gl_draw.c:920-946`).

So the brief's pair of facts cannot describe one
DrawElements fetch. The readings consistent with the code:

1. the quoted tptr lines and the quoted ranges come from
   **different submits** (STATELOG arms once per ladder phase
   and prints at the *first* submit after the arm —
   `gl_core.c:1004` — which need not be the floor's
   multitexture submit in every phase); or
2. the batch reached `Submit` through the **immediate-mode
   path**, where vertices are built from per-vertex
   `jkaCurTC[u]` set by `qglMultiTexCoord2fARB` /
   `qglTexCoord2fv` (renderer strip path, `tr_shade.cpp:57-60`;
   layer `pushCurrent`, `gl_draw.c:455-…`) — there the client
   pointers are never consulted, the two tc sets are
   genuinely distinct, and the `tptr` records STATELOG prints
   are stale leftovers that can legitimately read identical;
   or
3. a `clientActiveUnit` desync wrote one unit's pointer into
   the other unit's slot before this submit — the one
   mechanism that *can* manufacture identical tptr records —
   but as shown above it would then also have made the
   fetched sets identical, so it cannot simultaneously
   explain the differing ranges; it remains a latent
   bookkeeping hazard worth one log line, not a floor cause.

Whichever reading is right, the anomaly lives in **client
pointer bookkeeping / log attribution**, upstream of the GPU
attribute path this lane was asked to audit — and in all
three readings the submitted `JkaVertex` array (whose ranges
STATELOG computes from the array itself) still arrives with
correct, distinct tc0/tc1, which is the premise the rest of
this audit starts from.

---

## Ranked suspects (this lane)

1. **Client-pointer bookkeeping / STATELOG attribution
   (unresolved, log-decidable; NOT a GPU attribute defect).**
   The identical-tptr datum (§6.6) is the only unexplained
   item in the brief. It cannot produce garbage sampling by
   itself — in every consistent reading the submitted array
   is correct — but until it is attributed, "which submit did
   STATELOG actually capture for the floor batch in Build 15"
   is an open question for *all* lanes' log evidence.
   Decider: extend STATELOG to also print
   `clientActiveUnit`, `texCoordArray[u]`, and which fetch
   path (fast/fast1U/generic/indexed/immediate) produced the
   submit; one ladder cycle settles readings 1–3.
2. **TEV usability gate `tex2d[0]=0` (Build 15 only) —
   convicted by lane F2, cross-referenced.** With the gate
   closed, stage 0 is passthrough (`gl_core.c:543-553`) and
   tex 2097 is never sampled in Build 15 regardless of
   attributes; Build 15's floor photo therefore cannot test
   this lane's path at all. It does **not** explain the
   Builds 13/14 static (there `tex2d[0]=1`), so it is a
   Build 15 visual-test voider, not the static's cause.
3. **Everything in the assigned GPU-side hypothesis space —
   EXONERATED, as a group.** tc1-loader aliasing (§1–§2,
   double-identity permutations, decoded from `libcitro3d.a`),
   per-field stride error (§6.1), format/count mismatch
   (§6.2), shader texcoord merge (§3), TEV stage↔unit↔
   texcoord mispairing (§4 — hardware-fixed, inexpressible in
   the layer), chunk-splitting at 144/108 verts (§6.3), and
   buffer base offset (§6.4). Each is additionally refuted by
   the walls control traversing the identical code correctly
   (§5). **No fix in gl_core.c/gl_draw.c/vshader.pica is
   indicated by this lane.** If the static survives a build
   in which F2's tex2d fix lands and Suspect 1 is attributed,
   the remaining fault domain is the one the Build 15
   decision table already names: below the layer (citro3d
   emission / GPU state outside the texture and attribute
   blocks), reachable only by register-level capture or a
   minimal two-texture repro — the attribute path will not
   be where it is found.
