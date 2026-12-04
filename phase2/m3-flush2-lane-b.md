# M3 Flush-2 — Lane B: where Build 13's 109 ms of g2flush actually goes

Evidence base: Build 13 hardware log `~/workspace/user/files/build13.log`
(FRAMET/G2COST character-view windows), the Build 13 ELF
(`phase2/m2/jka3ds_build13.elf`, disassembled), the vendored rd-vanilla
sources, the clean-room GL layer sources, and a host timing harness
(`/tmp/fetchbench.c`, NO_BACKEND build of the real layer) run for this lane.

Build 13 character windows (stable over ~15 windows):

```
wall≈154  ghoul2≈126  g2surf≈16.5–18.9  g2flush≈108.6–109.2
lsub(w/g)=~31/23.0  lemit(w/g)=~22/23.0  lvert(w/g)=~1100/23,925
lemitT≈0.8  ldrawT≈13.5   G2COST skin total ≈15 ms/f (inside g2surf)
```

The strip-path fix worked exactly as designed: Ghoul2 submits fell
~7–8k/f → **23/f** (≈ one per stage-batch; the 54 drawn surfaces merge
into 23 shader/entity batches), verts submitted = 23,925 indexes/f.
But g2flush did not fall. This lane prices the residue.

---

## 1. What the existing accumulators actually bracket (source-verified)

- `lemitT` = `jkaGlSubmitEmitTicks`: wraps **only** `emitState()` calls
  inside `jkaBackend_Submit` (gl_core.c `jkaSubmitEmitTimed`).
  0.8 ms/f over ~53 emits ≈ 17 µs/emit. Dead as a suspect.
- `ldrawT` = `jkaGlSubmitDrawTicks`: wraps **only** `drawChunks()`
  (gl_core.c `jkaSubmitDrawTimed`) — the memcpy of the interleaved
  verts into the linear vertex buffer + `BufInfo_Init/Add` +
  `C3D_DrawArrays` per chunk. 13.5 ms/f for ALL classes (world+ghoul).
- Everything else inside `jkaBackend_Submit` (424-byte JkaState memcmp,
  `uploadMvp()`, texture-name compares) is per-**submit** — 53 submits/f,
  so even 10 µs each would be 0.5 ms/f. Not the residue.
- `g2flush` = whole `RB_EndSurface` at the two `RB_RenderDrawSurfList`
  call sites (tr_backend.cpp `JKA_FtEndSurface`), i.e.
  `RB_StageIteratorGeneric` end-to-end.

**Residue: 109 − 13.5 − 0.8 ≈ 94 ms/f** sits in `RB_EndSurface` but
outside both layer accumulators. Confirmed from source: the vertex
fetch/conversion in gl_draw.c (`jkaGLDrawElements` → `fetchVertex` per
index) runs **before** `submitConverted` → `jkaBackend_Submit`, so it is
inside g2flush and inside **neither** accumulator. The brief's
bracketing claim is CORRECT.

## 2. Everything inside the g2flush bracket, priced

Per frame: 23 Ghoul2 batches, 6,497 unique skinned verts, 23,925 indexes.

| Region | Where | Granularity | Cost model |
|---|---|---|---|
| `RB_DeformTessGeometry` | tr_shade_calc.cpp | per batch | implicit shaders have numDeforms=0 → loop body never runs. **≈0** |
| `GL_Cull`, pointer setters, Lock/Unlock stubs | tr_shade.cpp / gl_draw.c | per batch | fixed stores + bookkeeping. **≈0** |
| `ComputeColors` → `RB_CalcDiffuseColor` | tr_shade.cpp / tr_shade_calc.cpp | per unique vert (6,497) | dot product + 3× Q_ftol + clamps ≈ 100–200 cyc → **~1–2 ms/f** |
| `ComputeTexCoords` (TCGEN_TEXTURE copy ×bundles) | tr_shade.cpp | per unique vert | 2-float copies → **<0.5 ms/f** |
| `GL_Bind` / `GL_State` | tr_backend.cpp | per stage (23) | hash lookup + state diff; layer calls only on change. **<0.5 ms/f** |
| `jkaBackend_Submit` unbracketed part (memcmp, uploadMvp) | gl_core.c | per submit (23 g) | **<0.5 ms/f** |
| emitState (lemitT, ghoul share) | gl_core.c | 23 emits | **≈0.4 ms/f** (measured) |
| drawChunks (ldrawT, ghoul share) | gl_core.c | 23 submits, 23,925 verts | **≈12 ms/f** (measured, all-class 13.5) |
| **index decode + `fetchVertex` per index** | **gl_draw.c** | **per index (23,925)** | **the residue: ≈94 − ~3 (shade/bind/misc) ≈ 90 ms/f ⇒ ≈3.8 µs/index** |
| fog pass / dlight pass | tr_shade.cpp | — | not run for Ghoul2 batches (fogNum=0, `tess.dlightBits` never set by `RB_SurfaceGhoul`); either would add submits and lsub(g)=23 shows none. **0** |

Cross-check from the world class: wflush ≈ 7.3–10.5 ms/f with only
~1,100 world indexes/f and ldrawT world share ~1.5 ms — the same
multi-µs-per-index residue appears in the world flush (world batches
fetch **11** components incl. the lightmap texcoord set, vs Ghoul2's 9).
The residue scales with **indexes × components fetched**, not with
batches, surfaces, or unique verts. Only the fetch path has that shape.

### Why fetch costs µs, not ns — the mechanism (ELF-verified)

Disassembly of `jka3ds_build13.elf`:

- `fetchComp` is **NOT inlined** into `fetchVertex`: `fetchVertex`
  (156 insns) makes **9 real `bl fetchComp` calls per vertex** for the
  Ghoul2 layout (pos 3 + colour 4 + texcoord unit 0 ×2; unit 1's array
  is disabled, so its two components take the cheap current-value path).
- Each `fetchComp` call is a 99-instruction body: it re-derives
  `typeSize(type)` (a switch), recomputes `stride` and the component
  byte address (`idx*stride + comp*ts` — a multiply per component),
  then dispatches on type again. The colour path executes **`vdiv.f32`
  per component** (÷255 normalisation ×4/vertex) — VFP11 divides are
  multi-cycle and unpipelined.
- Per index the path therefore executes roughly: fetchVertex's own
  body + 9 × (call/return + prologue + ~30–60 executed insns) +
  4 VFP divides + 9 address multiplies, writing a 44-byte JkaVertex —
  while the 44 B/index output stream (≈1.05 MB/f) thrashes the 32 KB
  L1 D-cache, so the three scattered source arrays (xyz stride-16,
  colours, texcoords) are repeatedly re-fetched from FCRAM.
- Host anchor: the same code (real layer, NO_BACKEND, host `-O2`)
  times **152 ns/index** (1-unit layout) / **179 ns/index** (2-unit)
  in the bench harness mimicking the Build 13 batch shape
  (23 × ~1040 indexes over 282 unique verts). An in-order ARM11 at
  804 MHz with slow VFP divides and FCRAM latency landing at
  ~25× the modern out-of-order x86 host figure is unremarkable;
  3.8 µs/index on hardware is consistent with this path and with
  nothing else in the bracket.

**Verdict: the fetch/conversion path in gl_draw.c is convicted.**
Build 14's new `lfetchT` accumulator (§3) will print its exact share
on hardware; the fix (§4) ships on the bracket arithmetic + host
timing, per the lane brief.

## 3. Instrumentation added (Build 14)

All additive; no renderer behaviour change.

**Layer fetch accumulator** (`gl-layer/src/gl_draw.c`, exported via the
existing submit-stats path):

- `jkaGlFetchTicks` / `jkaGlFetchVerts` / `jkaGlFetchFastVerts`
  (volatile accumulators in gl_draw.c; externed in
  `jka_gl_internal.h`). The fetch loops of `jkaGLDrawElements` and
  `jkaGLDrawArrays` are bracketed with `svcGetSystemTick()`
  (`__3DS__`-guarded; host builds accumulate 0, same pattern as the
  submit accumulators). Index decode is inside the bracket — it is
  part of the convicted region. `jkaGLArrayElement` is deliberately
  NOT bracketed (dead path since Build 13; per-call tick overhead
  would distort it anyway).
- `JkaGlSubmitStats` (`gl-layer/include/jka_gl_platform.h`) gains
  `fetchTicks`, `fetchVerts`, `fetchFastVerts`;
  `jkaGLDebugGetSubmitStats` / `jkaGLDebugResetSubmitStats`
  (gl_core.c) copy/reset them, so they share the FRAMET window
  exactly (framet.cpp's reset hook already calls the layer reset).

**Shade-calc bracket** (`rd-vanilla/jka_framet.h` + `tr_shade.cpp`):

- New FRAMET sub-section `JKA_FT_SHADE` (= 9, `JKA_FT_N` 9 → 10;
  excluded from the resid sum like G2SURF/G2FLUSH/WFLUSH).
- Brackets: `RB_DeformTessGeometry()` in `RB_StageIteratorGeneric`,
  and the `ComputeColors` + `ComputeTexCoords` pair in
  `RB_IterateStagesGeneric` (their only call site — grep-verified).
  Both classes accumulate into the one section; the Ghoul2 share
  dominates it in character windows by construction.

**FRAMET print** (`m2/source/main.cpp`): the line gains

```
lfetchT=<ms/f> lfetchFast=<%> shade=<ms/f>
```

`lfetchFast` = fetchFastVerts/fetchVerts — the fast-path coverage
discriminator. Predictions for Build 14 character windows:
`lfetchFast` ≈ 100% (both tess layouts match the fast shape),
`shade` ≈ 1–3 ms/f, and the split closes:
g2flush ≈ ghoul share of (lfetchT + ldrawT + shade) + ~2 ms misc.

## 4. The fix: direct-copy fast fetch in gl_draw.c

`fetchFastLayout()` inspects the current client-array state once per
DrawElements/DrawArrays call. If every enabled array matches the
tess layout **exactly** —

- vertex: FLOAT, size 3, stride 16 (`tess.xyz`, vec4_t)
- colour (if enabled): UNSIGNED_BYTE, size 4, stride 0 or 4
  (`tess.svars.colors`, color4ub_t)
- texcoords per unit (if enabled): FLOAT, size 2, stride 0 or 8
  (`tess.svars.texcoords[b]`, vec2_t)

— the draw takes `fetchVertexFast()`: direct `memcpy` of the 3 position
floats and 2 texcoord floats per unit, colour via a 256-entry table
built with the identical `(float)i / 255.0f` division the generic path
performs (bit-identical results, no per-component VFP divide).
Disabled arrays keep generic semantics (current colour/texcoord);
the P-D texcoord-swap instrumentation is honoured. **Any** deviation
in type/size/stride on any enabled array falls back to the generic
`fetchVertex` for the whole call — the generic path is untouched.

Layout verification notes (the brief asked for these explicitly):
positions are size **3** with explicit stride 16 (not a vec4 fetch —
the 4th float is padding the generic path also never reads); colour
stride is **0** (tight 4), not a padded stride; texcoord stride is
**0** (tight 8) per set — the brief's "stride 16 per set" describes
`tess.texCoords` (the renderer's internal array), but the pointers
the layer actually receives point at `tess.svars.texcoords[b]`,
which is what the fast path keys on.

**Host evidence** (real layer objects, NO_BACKEND; bench harness
mimicking the Build 13 batch shape, 23 × ~1040 indexes over 282
unique verts; the host backend's Submit is a no-op so this isolates
decode+fetch):

| layout | generic | fast | ratio |
|---|---|---|---|
| 1 texcoord unit (Ghoul2) | 152.2 ns/index | 29.0 ns/index | **5.2×** |
| 2 texcoord units (world) | 178.8 ns/index | 24.1 ns/index | **7.4×** |

**Output equivalence** (host, capturing `jkaBackend_Submit`): fast
vs generic streams are **bit-identical** over 999-index draws in four
cases — Ghoul2 layout, two-unit layout, current-colour fallback
(no colour array), and DrawArrays. A counter check confirms the
fast path engages on the tess layout (99/99 verts) and disengages
when a layout parameter deviates (colour stride 8 → generic).

**Expected Build 14 effect** (estimate, to be verdicts by the log):
fetch was ≈90 ms/f of the 109 ms g2flush; at the host ratio that
falls to ~15–20 ms/f on hardware (ARM's slower divides/calls argue
for a better ratio; the streaming floor argues worse). Expect
g2flush ≈ 30–40 ms/f and wall ≈ 80–90 ms/f in character windows,
with `lfetchT` printing the true post-fix fetch cost.

## 5. Zero-copy verdict: BLOCKED (documented, not implemented)

Pointing citro3d's BufInfo straight at the tess arrays (separate
per-attribute buffers with native strides) would eliminate both the
fetch AND the drawChunks memcpy. It is blocked by three precise
things, in order of severity:

1. **GPU-visible memory.** citro3d attribute buffers must live in
   linear memory (physically contiguous, GPU-mapped) — that is the
   entire reason `drawChunks` copies into the `linearAlloc`'d
   `jkaVBuf`. The tess arrays are fields of the static
   `shaderCommands_t tess` in rd-vanilla's .bss — not linear memory.
   Handing their addresses to BufInfo would give the GPU pointers
   it cannot DMA from. Removing this blocker means moving the
   vendored renderer's tess allocation into linear memory — a
   renderer change well outside this lane's ownership and risk
   envelope.
2. **The shared AttrInfo contract.** The backend programs the
   attribute loaders ONCE at init for the interleaved format
   (float3 / float4 / float2 / float2). Separate tess buffers need
   the colour attribute as UBYTE4; the PICA200 loader's conversion
   semantics for integer attributes vs the layer's explicit
   `/255.0f` would need hardware verification, and AttrInfo is
   global — immediate-mode and quicksprite submissions use the
   interleaved format through the same loaders, so zero-copy would
   force per-draw AttrInfo reprogramming, re-dirtying exactly the
   state Build 13 made cheap.
3. **The index buffer.** Indexed drawing needs a u16 index buffer
   in linear memory; `tess.indexes` are u32 in .bss. The u32→u16
   conversion itself is cheap, but with blockers 1–2 standing it
   buys nothing on its own.

The remaining copy (fetch output → `jkaVBuf` inside drawChunks) is
inside `ldrawT` (≈13.5 ms/f all-class) and is the floor under the
current submit contract. **Next lever, for a future lane:** fetch
directly into the linear vertex buffer instead of the heap
accumulator, eliminating one 44 B/vert copy — needs care around
the two-sided-stencil double-submit (same verts submitted twice)
and the >65536-vert chunking path before it is safe.

## 6. Verification

- `make -C phase2/gl-layer` (ARM, devkitARM): clean; `libjkagl.a`
  rebuilt; `jkaGlFetch*` symbols present, `fetchVertexFast` in
  gl_draw.o.
- `make -C phase2/gl-layer hostcheck`: clean.
- ARM g++ `-fsyntax-only` (exact m2 Makefile flags, `-D__3DS__`,
  armv6k/hard-float): `tr_shade.cpp`, `source/main.cpp`,
  `source/framet.cpp` all clean (only pre-existing upstream
  typedef warnings).
- Host g++ `-fsyntax-only` (no `__3DS__`): `tr_shade.cpp` clean.
- Host equivalence + engagement + timing harnesses: §4.
- No full CIA build run (coordinator integrates); gl_texture.c,
  build scripts untouched.

## 7. Files changed

- `phase2/gl-layer/src/gl_draw.c` — fetch accumulators, fast layout
  detection + `fetchVertexFast`, timed/fast fetch loops in
  DrawElements/DrawArrays, stale-header/LockArrays comment updates.
- `phase2/gl-layer/src/gl_core.c` — getter/reset extended for the
  fetch accumulators (accumulators only, per lane ownership).
- `phase2/gl-layer/src/jka_gl_internal.h` — fetch accumulator externs.
- `phase2/gl-layer/include/jka_gl_platform.h` — `JkaGlSubmitStats`
  extended (fetchTicks/fetchVerts/fetchFastVerts).
- `phase2/m2/rd-vanilla/jka_framet.h` — `JKA_FT_SHADE` section.
- `phase2/m2/rd-vanilla/tr_shade.cpp` — jka_framet.h include +
  shade-calc brackets (Deform; ComputeColors+ComputeTexCoords).
- `phase2/m2/source/main.cpp` — FRAMET print gains
  `lfetchT/lfetchFast/shade`.
