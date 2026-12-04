# Night-shift perf plan — next reductions toward a ~22 ms-class character view

Lane: performance audit only. Nothing implemented. Evidence base: Build 14
hardware log (`~/workspace/user/files/build14.log`), current sources in
`phase2/gl-layer/src/` and `phase2/m2/` (incl. rd-vanilla), the Build 14 ELF
(`phase2/m2/jka3ds_build14.elf`, disassembled), `m3-ghoul2-flush-audit.md`
(Build 13) and `m3-flush2-lane-b.md` (Build 14). The Build 13 submit-storm
fix and the Build 14 fetchVertex fast path are taken as proven and are NOT
re-litigated; this plan prices what is left *after* them.

## 0. Baseline (Build 14, stable character windows, r_g2SkinOpt=1)

```
wall≈71–74  front≈1.5  world≈4.4–4.8  ghoul2≈51–54  other≈1.05
present≈11.5–11.9  harness≈0.2  resid≈0.9
g2surf≈16.6 (skin, G2COST sum ≈14.9)   g2flush≈34.3
lfetchT≈17.3 (lfetchFast=100%)  ldrawT≈13.8  shade≈3.5  lemitT≈0.8
lvert(w/g)≈1032/23925   lsub(w/g)≈30/23   lemit(w/g)≈21/23
unique skinned verts/f = 6,497 (Kyle 2599 + Luke 1895 + Reborn 2003)
```

The g2flush bracket now closes: ghoul share of lfetch ≈16.3 + ldraw ≈13.2 +
shade ≈3.3 + lemit ≈0.4 + ~1 residual ≈ 34.3 ✓. There is no unexplained
mass left in the frame; every remaining ms below is attributed.

**Honesty note on the target:** summing every optimistic estimate in this
plan lands at ≈33–38 ms/f, not 22. The pan windows prove why: a view with
*zero* Ghoul2 still costs ≈20–22 ms, of which present alone is ≈11. A
22 ms character view therefore requires present/GPU work (candidate 4)
to pay out beyond its conservative estimate, or a step not yet visible in
the counters. The ranked stack below is the provable path; the plan says
at each step what the counters must show.

---

## Candidate 1 — Indexed unique-vertex submission (dedup the fetch) — RANK 1

**Sites:**
- `gl-layer/src/gl_draw.c:594–625` — `jkaGLDrawElements` fetch loop:
  one `fetchVertexFast` per *index*.
- `gl-layer/src/gl_core.c:863–880` — `drawChunks`: `C3D_DrawArrays`
  only; no indexed path exists in the layer.
- `/opt/devkitpro/libctru/include/c3d/base.h:24` — `C3D_DrawElements`
  exists in the installed citro3d. The blocker list in
  `m3-flush2-lane-b.md` §5 was about pointing BufInfo at tess memory;
  it does **not** block an indexed path that still copies through the
  layer's own linear buffers (unique verts → `jkaVBuf`, u16 indexes →
  a second linear buffer).

**Mechanism:** 23,925 Ghoul2 indexes reference only 6,497 unique verts —
every vertex is fetched **3.68×** and the expanded 44 B stream
(≈1.05 MB/f) is then memcpy'd a second time in `drawChunks`. Tess
indexes are batch-local (they index `tess.xyz` from 0 for the batch
being flushed), and tess batches cap <1,000 verts (M0 audit), so a u16
index buffer is provably wide enough. Fetch each batch's unique verts
once, upload the batch's index list as u16, submit with
`C3D_DrawElements`. World batches get the same treatment (their
unique/index ratio is worse: ~1,032–1,479 indexes over a few hundred
unique verts).

**Estimated saving (from baseline):**
- lfetchT: unique/total ≈ 6,900/25,900 ≈ 0.27 → 17.3 → ≈4.6, **−12.5 ms**
  (conservative −10 if per-unique gather misses are worse than average).
- ldrawT: VBuf traffic 1.14 MB → ≈0.30 MB verts + ≈52 KB indexes →
  13.8 → ≈4.5–5.5, **−8.5 ms**.
- Possible present dividend (GPU vertex-shader invocations fall ~3.7×;
  PICA vertex cache may already absorb some) — **not** counted above.
- **Total counted: ≈ −21 ms** (wall ≈72 → ≈51 standalone).

**FRAMET proof/refutation:** needs one new counter pair —
`lfetchVerts` already exists; add unique-verts fetched/f. Proof:
lfetchT ≤6 and ldrawT ≤6 in character windows at *unchanged*
lvert(g)=23,925 (submitted index count must not move) and unchanged
G2COST verts. Refutation: lfetchT stays ≈17 despite fetching uniques
only → the cost is per-unique-vertex cache misses, not per-index
redundancy, and candidate 3 becomes the main lever instead.

**Risk notes:** two-sided-stencil split submits the same verts twice —
with indexes, both passes can share the one VBuf/index upload (better
than today). Chunking: unique verts per batch ≪ 65,536, single chunk.
Multi-stage world shaders re-fetch per stage today and would re-upload
per stage under this design too — no regression, smaller win there.

---

## Candidate 2 — Engage LOD 1 at the character camera (r_lodbias A/B) — RANK 2

**Sites:**
- `rd-vanilla/tr_ghoul2.cpp:923–997` — `G2_ComputeLOD`:
  `flod = 1 − projectedRadius × r_lodscale`, `lod = flod × numLods`,
  then `lod += lodBias`, with `r_lodbias` floored in at :934–936.
- `rd-vanilla/tr_init.cpp:1611` — `r_lodbias` default **0**;
  `:1613` — `r_lodscale` default **10**.
- `m2/source/main.cpp:411` — character camera at pair midpoint +
  (0,175,58), i.e. ≈184 units from the characters.
- Census (`m3-model-census.md` §1.1/§1.2): Kyle total verts
  2,920 → 2,146 (LOD1), tris 2,948 → 1,953; Reborn 2,318 → 1,831,
  tris 2,878 → 2,077. Luke's LOD0 visible is 2,067 verts / 2,665 tris.

**Mechanism:** at ≈184 units with lodscale 10, `projectedRadius` keeps
flod ≤0 for all three models — the drawn counts prove LOD 0 is engaged
(G2COST verts 2,599/1,895/2,003 vs LOD0-visible 2,779/2,067/2,177,
the delta being culled/off surfaces; LOD 1 would read ≈2,040/≈1,600/
≈1,720). Nothing is broken — retail LOD simply never engages at this
distance. Preseeding `r_lodbias = 1` in the harness (same preseed
pattern as `r_picmip`/`r_g2SkinOpt`, alternating per summary window
like the existing skinopt A/B) forces LOD 1 with **zero renderer or
layer code**: unique verts −≈25% (≈6,497 → ≈4,900), indexes −≈30%
(23,925 → ≈16,500). Every per-vert and per-index section scales:
skin, fetch, draw copy, shade, GPU vertex load.

**Estimated saving (standalone, from baseline): ≈ −13 to −16 ms**
(skin −3.7, lfetch −5, ldraw −4, shade −0.9, g2surf residue −0.4,
present −1…−2 unproven). After candidate 1 lands, the same LOD step is
worth ≈ −8 to −10 (the per-index terms it scales are already smaller).

**FRAMET proof/refutation:** G2COST verts/f must fall 6,497 → ≈4,900
and lvert(g) 23,925 → ≈16,500 in bias=1 windows, with g2surf/g2flush/
lfetchT/ldrawT/shade scaling roughly proportionally. Refutation:
verts unchanged → the bias is not reaching `G2_ComputeLOD` (check the
`mLodBias` path, `G2_API.cpp:819/833`, and the RF_G2MINLOD branch at
`tr_ghoul2.cpp:2769–2774`), and this candidate is dead until that path
is understood.

**Quality caveat (explicit):** this is a *fidelity trade*, not a free
win — LOD 1 hands/faces are visibly coarser at 184 units on a 400-px
screen. It is ranked 2 because it is the cheapest large lever and is
fully A/B-able in one log; whether it ships is a judgement call the
numbers should inform, not make.

---

## Candidate 3 — Why the "direct copy" fetch still costs 17 ms, and the micro-fix — RANK 3

**Sites:**
- `gl-layer/src/gl_draw.c:280–303` — `fetchVertexFast`.
- `gl-layer/src/gl_draw.c:594–625` — the DrawElements loop that calls it.
- `gl-layer/src/gl_core.c:873` — `drawChunks`' `memcpy(jkaVBuf, …)`.

**Why 17 ms for ~24k indexes (0.67 µs ≈ 540 cycles per index @804 MHz):**
1. **It is not inlined.** In the Build 14 ELF, `fetchVertexFast` is a
   real function (at 0x1604ec) called with `bl` per index from
   `jkaGLDrawElements` (0x1617cc) — ≈55–70 executed instructions in the
   body (three gathers, four dependent table loads for colour, a
   branchy two-unit texcoord loop that runs even though Ghoul2 uses
   one unit), plus caller loop overhead, the per-index ×44 destination
   computation, and a 4-byte `memcpy` index decode per index.
2. **The gathers miss.** Unique source working set per frame ≈
   xyz 6,497×16 B + colours 6,497×4 B + texcoords 6,497×8 B ≈ 182 KB
   against a 32 KB L1D — most of the 3 gathers per index are served at
   FCRAM latency, and the 1.05 MB/f interleaved write stream to
   `jkaAcc` evicts the sources as it goes (write-allocate).
3. **Redundancy** — the 3.68× refetch (candidate 1's target).

The host bench's 29 ns/index (flush2 §4) assumed an out-of-order core
with the batch resident in cache; neither holds on hardware.

**The fix (if candidate 1 is not taken, or for the world path):**
force-inline the fast fetch into the DrawElements loop (or move the
loop into the fetch function), add a single-unit specialization (skip
the unit-1 branch work for the Ghoul2 layout), replace the per-index
index `memcpy` with a direct u32 load (tess indexes are an aligned
`glIndex_t` array), and fetch **directly into `jkaVBuf`** — the
"next lever" already named in `m3-flush2-lane-b.md` §5 — deleting the
`drawChunks` memcpy for the common single-chunk, non-split case.

**Estimated saving:** fetch −4 to −7 ms (call/loop/decode overhead is
roughly a third of the executed instructions); direct-to-VBuf −5 to
−7 ms (the memcpy share of ldrawT: 13.8 total, of which per-submit
BufInfo/DrawArrays for 53 submits is only ≈1–2). **Total ≈ −9 to
−13 ms standalone; largely subsumed by candidate 1** (indexed
submission shrinks both terms first). Sequence it *after* 1 and
re-price from the new counters.

**FRAMET proof/refutation:** lfetchT and ldrawT are already separate
counters — proof is lfetchT falling at constant lfetchFast=100% and
constant fetched-vert count, and ldrawT falling toward the
≈1–2 ms submit-only floor. Refutation: either counter unmoved →
the cost is memory latency, not instruction count, and only
candidates 1/2 (fewer accesses) can help.

---

## Candidate 4 — present ≈11.5–11.9 ms: it is the GPU meter — RANK 4

**Sites:**
- `m2/source/main.cpp:506–514` — FRAMET charges
  `jkaGL_PlatformBeginFrame()` to PRESENT by design: its
  `C3D_FrameBegin(C3D_FRAME_SYNCDRAW)` (`gl-layer/src/gl_core.c:316`)
  blocks until the previous frame's GPU work completes.
- `rd-vanilla/tr_backend.cpp:1656–1667` — the other half:
  `qglFinish()` (in-frame no-op in this layer, `gl_core.c`
  `jkaBackend_Finish`) + `ri.WIN_Present` → `C3D_FrameEnd(0)`
  (`gl_core.c:327`).

**Mechanism / evidence:** present is ≈11.1 even in the zero-Ghoul2 pan
window (493f window: wall 20.31, present 11.06) and *scales with world
surfaces, not Ghoul2* (surfs(w)=64 → present ≈11.8–12.2; surfs(w)=87 →
14.4–15.2, Ghoul2 constant). So present ≈ GPU frame time (vertex +
fragment + display transfer for the 400×240 RGBA8 target) surfaced as
a sync wait. There are no other syncs to move: grep-verified, the only
fence points are FrameBegin(SYNCDRAW), FrameEnd, and the no-op
in-frame Finish; `drawChunks` never fences mid-frame (single chunk at
these counts).

**Sub-candidates:**
- **4a. SYNCDRAW → async FrameBegin A/B (one line).** Expected ≈0:
  with a single render target the wait should move, not vanish. Worth
  one build precisely because it is falsifiable — if wall drops >2 ms,
  citro3d's cmdbuf splitting behaves differently than the Build 13
  audit assumed and this becomes a real lever. Proof/refutation is
  the wall + present pair moving (or not) together.
- **4b. Fewer GPU vertex invocations** — arrives free with candidates
  1/2 (25.9k → 6.9k unique shader invocations; tris unchanged).
  Estimated −1 to −3 ms of present; the FRAMET present line at
  constant world-surfs is the meter.
- **4c. 3-attribute program for single-unit draws.** The vertex
  program always loads 4 attributes (`gl_core.c` backend init:
  loaders 0–3, incl. texcoord1); Ghoul2 batches never use unit 1.
  A second AttrInfo/program variant for unit-1-disabled submits cuts
  per-vertex GPU fetch. Estimated −0.5 to −2 ms, all inside present;
  medium layer surgery, do only if 4b shows present is vertex-bound.
- **Investigated and rejected: depth prepass / drawing characters
  first.** World is drawn before the characters that occlude it, so
  occluded world fragments are shaded then overdrawn — but a prepass
  costs a second fetch+draw of the characters (≈+30 ms CPU at current
  rates) to save fragment time inside an ≈12 ms present. Negative
  until candidates 1–3 land; revisit only then.

**Estimated saving counted: −1 to −3 ms (4b only).**

---

## Candidate 5 — Skin loop residue: g2surf 16.6, of which skin ≈14.9 — RANK 5

**Sites:** `rd-vanilla/tr_ghoul2.cpp:3110–3199` (PATCH 04 optimised
path; bone-pointer hoist at :3120–3124), weight decode at
`tr_ghoul2.cpp:505` (`G2_GetVertBoneWeightNotSlow`, `static inline` —
decode is already cheap), `G2COST` brackets.

**Mechanism:** ≈2.3 µs per unique vert for the normal transform
(3 DotProducts against bone 0) plus 1–4 weighted position transforms,
all scalar VFP on an in-order core, reading `mdxmVertex_t` records
strided through the GLM in FCRAM. The A/B already in the log prices
the hoist at ≈2.3 ms (skinopt 1 vs 0 windows: g2surf 16.6 vs 18.9).
What remains is arithmetic density, not call overhead: per vert
≈9 (normal) + 9–27 (position) multiply-adds plus weight unpacking.

**Options, in order:** (a) skip the normal transform for verts whose
bone-0 matrix is shared with the previous vert (common within a
surface run — normals still differ per vert, so this only helps via
matrix *load* reuse, est. −1…−2); (b) a 1-weight fast path that skips
weight decode entirely when `iNumWeights==1` (the path exists at
:3136 but still decodes bone index + calls the weight path for the
normal's bone first; census says most verts are 1–2 weights);
(c) **half-rate skinning** via the Phase-1 A4 hook
(`G2Chars_CrowdLOD_Stub`, `m2/source/main.cpp` calls it per frame as
a named no-op): the idle anim is a 2-frame 20 fps loop, so at the
current ≈14 fps render rate the pose changes on most frames — a
frame-exact skin cache would hit rarely and is **not** recommended;
half-rate (skin at 10 Hz, reuse prior tess) would halve skin to
≈7.5 (−7.5) but tess is rebuilt by the renderer per frame, so this
needs a renderer-side skinned-tess cache keyed by instance+anim-time
— real surgery, visual judder risk on a 20 fps anim. Listed for
completeness; not in the counted stack.

**Estimated saving counted: −2 to −3 ms (a+b).**
**Proof/refutation:** G2COST skin sum per model (already printed per
slot) falls at constant G2COST verts; g2surf − skin-sum residue
(≈1.6 ms of index fill + per-surface setup over 54 surfaces) should
not move — if it does, the bracket attribution is wrong.

---

## Candidate 6 — shade ≈3.5 ms: diffuse colour is the bulk — RANK 6

**Sites:** `rd-vanilla/tr_shade_calc.cpp:1106–1157`
(`RB_CalcDiffuseColor`), called from `tr_shade.cpp:1440` via
`ComputeColors` (:1370); `ComputeTexCoords` at `tr_shade.cpp:1659`
(TCGEN_TEXTURE is an 8 B/vert copy — minor).

**Mechanism:** per unique vert per stage: one DotProduct(normal,
lightDir) + up to three `Q_ftol` + clamps. Ambient/directed light are
entity-constant, so the only per-vert input is the normal. 6,497
verts × ≈0.5 µs ≈ 3.3 ms ✓ (matches shade≈3.5 with the world share).
Options: replace the three `Q_ftol` conversions with one vectorised
float→byte conversion path (VFP `vcvt` per component is already one
instruction; the cost is the surrounding clamp branches — a
branchless clamp via the existing 256-entry-style table is not
applicable to a continuous dot product, but `incoming` can be
quantised to a 256-entry RGB triple per entity since light is
entity-constant and `incoming` ∈ [0,1] — a 256×3 B lookup table per
entity turns the inner loop into dot + index + 4-byte store).
Estimated **−1.5 to −2 ms**. Proof: `shade` counter falls at constant
verts; refutation: shade unmoved → the tc-copy/deform share was
underestimated and this candidate is dead. Visual risk: ≤1/255
quantisation of diffuse — below texture noise, but it is an
approximation and should be flagged as one if taken.

---

## Candidate 7 — Submit fixed-cost diet: MVP re-upload, TEV stages 2–5, texture re-assert — RANK 7

**Sites:**
- `gl-layer/src/gl_core.c:939` — `uploadMvp()` is called
  **unconditionally on every submit**, before the state-change test
  at :932. Within one entity's batches (and across all world batches)
  the MVP is identical; `C3D_FVUnifMtx4x4` re-uploads 16 floats and
  re-dirties the uniform every time (53 submits/f).
- `gl-layer/src/gl_core.c:649–662` — every `emitState` re-inits and
  re-emits TEV stages 2–5 as passthrough, plus `tevStage(0/1)`,
  `fogEmit`, viewport/scissor/depth/alpha/stencil/blend calls, and
  (Build 15) `jkaTexReassert` + `C3D_TexBind` for both units.
- `gl-layer/src/gl_core.c:932` — the change test itself is fine
  (424 B memcmp + two texture-name compares).

**Verdict on the brief's questions:** texture binds per surface and
TEV pass count are **not** a hidden cost — they are already inside
lemitT, which totals **0.79 ms/f** for ≈44 emits (≈18 µs/emit).
lemit(g) = lsub(g) = 23 simply because every Ghoul2 batch changes
texture (post-Build-13 fix), so emitState fires per batch — but at
18 µs it is priced and small. The whole candidate's ceiling is
lemitT + the unbracketed uploadMvp share of the ≈0.3–1.3 ms resid:
**−0.5 to −1.0 ms** from (a) caching the last uploaded MVP rows and
skipping `uploadMvp` when unchanged, (b) emitting TEV stages 2–5
once per frame instead of per emit. Worth doing as hygiene while
touching gl_core.c for candidate 1; not worth its own build.
Proof: lemitT falls and resid shrinks at constant lsub/lemit counts;
if resid doesn't move, uploadMvp was already negligible and (a) is
dead.

---

## Candidate 8 — Stage collapsing in Ghoul2: DEAD for this scene — NO RANK

Proven, not assumed: Kyle/Luke/Reborn have no scripted shader, so
`R_FindShader` builds the implicit shader — **exactly 1 stage**,
bundle[0] only (`m3-ghoul2-flush-audit.md` §1). lsub(g)=23 confirms
one submit per batch on hardware; the fog and dlight passes do not
run for Ghoul2 batches (fogNum=0, `tess.dlightBits` never set —
flush2 §2), and there is no shadow pass in this harness. The 54
surfaces already merge into 23 batches by shader/entity sort; the
floor is texture-distinct batches per entity (≈8 distinct textures
per character: legs/torso/extras/hand/head/face/eyes/caps), and
batches cannot merge across entities (different MVP and bone pose).
World multitexture shaders are likewise already one submit carrying
two TEV stages. **Estimated saving: 0.** Do not spend a build here.

## Candidate 9 — Flush/sync placement: DEAD except 4a — NO RANK

Grep-verified across the layer and backend: no mid-frame fences exist
to move. `jkaBackend_Finish` inside a frame is a logged no-op;
`drawChunks` chunks only above 65,536 verts (never at these counts);
the command buffer cannot stall mid-frame (Build 13 audit §3.4 — an
overflow would `svcBreak`, and no build has). The only sync whose
placement is even questionable is FrameBegin's SYNCDRAW, which is
candidate 4a. **Estimated saving: 0 (beyond 4a).**

---

## Ranked stack and expected trajectory

| Step | Candidate | Est. saving | Wall after (cumulative, approx.) |
|---|---|---|---|
| — | Build 14 baseline | — | ≈72 |
| 1 | Indexed unique-vertex submission | −21 | ≈51 |
| 2 | LOD 1 A/B (r_lodbias preseed) | −8…−10 (post-1) | ≈42 |
| 3 | Fetch inline + direct-to-VBuf (residual) | −3…−5 (post-1) | ≈38 |
| 4 | present: GPU vertex dividend (4b) | −1…−3 | ≈36 |
| 5 | Skin micro (1-weight path, matrix-load reuse) | −2…−3 | ≈34 |
| 6 | Diffuse lookup table | −1.5…−2 | ≈32 |
| 7 | MVP cache + TEV 2–5 once/frame | −0.5…−1 | ≈31–32 |

**Bottom line:** the provable stack reaches the low-30s. Closing the
last ≈10 ms to a true 22 ms character view needs one of: present/GPU
paying out well beyond 4b's estimate (4a/4c are the probes), the
half-rate skin cache (candidate 5c, rejected above on hit-rate
grounds for this anim but the only other −7-class item identified),
or a reduction in the pan-floor itself (present ≈11 + world ≈5 +
front/other/harness ≈3 ≈ 19 ms before any character is drawn).
Recommended next build: candidate 1 alone (biggest, cleanest
counter proof), with candidate 2's r_lodbias window A/B folded into
the same log at zero code cost, and 4a as a third window toggle if
the build system allows — three verdicts from one hardware run.
