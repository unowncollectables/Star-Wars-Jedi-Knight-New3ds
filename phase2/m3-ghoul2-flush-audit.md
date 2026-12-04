# M3 Ghoul2 Flush-Cost Audit — where the ~2.3 ms per Ghoul2 surface goes (Lane B, Build 13)

Evidence base: Build 12 hardware log `~/workspace/user/files/build11-358200a3.log`
(FRAMET/G2COST lines re-read for this audit), the vendored rd-vanilla sources in
`phase2/m2/rd-vanilla/`, the clean-room GL layer in `phase2/gl-layer/src/`, the
installed libctru/libcitro3d binaries (disassembled where behaviour mattered),
and the retail data in `phase0/run-data/base/assets*.pk3` (players.shader census
+ .glm surface/triangle census parsed from the files themselves).

Established inputs (from the brief, not re-derived): character windows run
FRAMET ghoul2 ≈ 125–128 ms/f over 54.0 Ghoul2 surface calls (≈2.3 ms/surface),
G2COST skinning ≈ 15 ms/f, world ≈ 7–10 ms/f, present ≈ 13–16 ms/f. So
≈110 ms/f sits somewhere in the Ghoul2 batch flush. This audit traces it.

---

## 1. One Kyle surface, traced end-to-end

Kyle's surfaces have **no scripted shader** — no `models/players/kyle/*`
entry exists in any pk3 shader file (grep over all four assets pk3s).
`R_FindShader` therefore builds an **implicit shader** (tr_shader.cpp:3513):
exactly **1 stage**, bundle[0] = the surface texture only (no bundle[1],
so `DrawMultitextured` is never taken), `rgbGen = CGEN_LIGHTING_DIFFUSE`,
`stateBits = GLS_DEFAULT`. Scripted player shaders in players.shader are
1–3 stages of the same shape (diffuse + optional env/specular), but Kyle,
Luke and Reborn ride the implicit one. The .glm census (LOD 0, parsed):
Kyle 82 surfaces / 2,920 verts / 2,948 tris; Luke 80 / 2,208 / 2,712;
Reborn 81 / 2,318 / 2,878 — **≈8,538 tris total**, of which the drawn
subset (54 surfaces/f, 6,497 skinned verts/f per G2COST) is ≈7–8k tris.

Per drawn Ghoul2 surface, in order:

| # | Operation | Where | Cost class |
|---|---|---|---|
| 1 | DrawSurf sort change → `RB_EndSurface` (prev batch) + `RB_BeginSurface` | tr_backend.cpp:805/813 | fixed, small |
| 2 | Entity change (per character) → `R_RotateForEntity`, `qglLoadMatrixf` | tr_backend.cpp | fixed, small |
| 3 | `RB_SurfaceGhoul`: index fill (3 stores/tri) + skin loop (G2COST ≈0.28 ms/surf) + texcoord copy | tr_ghoul2.cpp:2884 | **priced: ~15 ms/f total** |
| 4 | Next batch change → `RB_EndSurface` → `RB_StageIteratorGeneric` | tr_shade.cpp:2200/2050 | below |
| 5 | `RB_DeformTessGeometry` — no deform stages on implicit shaders | tr_shade_calc | ~0 |
| 6 | `GL_Cull` (same cull type every surface → renderer-side no-op) | tr_backend.cpp:130 | ~0 |
| 7 | Per stage (×1): `ComputeColors` CGEN_LIGHTING_DIFFUSE — per-vertex dot/clamp over ~120 verts; `ComputeTexCoords` TCGEN_TEXTURE copy | tr_shade.cpp:1369/1658 | O(verts), µs |
| 8 | `GL_Bind` (texture differs per surface → layer `jkaGLBindTexture`: hash lookup + `jkaTexBound[unit]` store — **not part of JkaState**, see §3.3), `GL_State(GLS_DEFAULT)` (identical bits every surface → no layer calls) | tr_backend.cpp:60/211 | ~0 |
| 9 | **`R_DrawElements(numIndexes ≈ 3×tris)` → strip path → one layer submit per triangle** | tr_shade.cpp:173/72 | **THE COST — §2** |
| 10 | Dlight pass: skipped (`RB_SurfaceGhoul` never sets `tess.dlightBits`) | — | 0 |
| 11 | Fog pass: only if the entity's drawSurf carries a fogNum; the new counters discriminate it (it would double the submit count) | tr_shade.cpp:1333 | 0 or ×2 submits |

Batch structure: GLM surfaces are shader-sorted, one shader per surface
(mdx_format.h: "each surface = 1 shader"), and character surfaces differ in
shader and/or entity, so **≈54 surfaces ≈ 54 batches ≈ 54 stage iterations**
per frame — but, per §2, ≈7–8k layer submits.

## 2. The mechanism: the strip path restarts per triangle

The Build 12 log states it in the renderer's own words:

```
RE rendering primitives:
RE multiple glArrayElement
RE compiled vertex arrays: disabled
```

`r_primitives` defaults to 0 (auto); auto resolves to 2 (single
`glDrawElements`) only if `qglLockArraysEXT` is non-NULL. The layer does
not advertise GL_EXT_compiled_vertex_array, the pointer stays NULL
(tr_init.cpp:556), so **every** `R_DrawElements` takes primitives==1:
`R_DrawStripElements` (tr_shade.cpp:72), which walks the index list as a
*hypothetical* triangle strip and, at every triangle whose first two
indexes don't continue the previous triangle, does `qglEnd(); qglBegin();`.

Ghoul2 index lists are plain triangle lists (`RB_SurfaceGhoul` copies the
MDX triangle triples verbatim). **Measured, not argued:** simulating
`R_DrawStripElements` exactly over the real LOD-0 triangle lists of all
three models gives a strip-continuation success rate of **zero** —
submits/triangle = 1.000 for Kyle (2,948/2,948), Luke (2,712/2,712) and
Reborn (2,878/2,878). The loop degenerates to:

> **one `qglBegin`/`qglEnd` pair — i.e. one `submitConverted` → one
> `jkaBackend_Submit` — per triangle.** ≈125 tris/surface → ≈125 submits
> of 3 verts each, ≈7–8k submits per character frame (drawn subset).

What one 3-vert submit costs in the layer (gl_draw.c + gl_core.c):

- 3× `jkaGLArrayElement` → `fetchVertex`: 11 `fetchComp` calls
  (pos 3 + col 4 + tc 2×2), each a type-switch + memcpy; plus the
  renderer's own per-triangle strip bookkeeping.
- `submitConverted(GL_TRIANGLE_STRIP)`: strip→list expansion into the
  conversion buffer (3 JkaVertex copies, 44 B each).
- `jkaBackend_Submit`: 424-byte `memcmp` of JkaState; `uploadMvp()`
  (one 4×4 multiply + clip-row fold + `C3D_FVUnifMtx4x4` — **on every
  submit**, dirtying the MVP uniform every time); `drawChunks`:
  memcpy 132 B into the linear vertex buffer, `BufInfo_Init/Add`
  (**re-dirties the attribute-buffer binding on every submit**), then
  `C3D_DrawArrays` → `C3Di_UpdateContext`, which — because BufInfo and
  uniforms are dirty *every* time — re-emits the buffer binding and
  re-uploads the uniforms, plus DrawArrays' own ~11 GPUCMD_Add calls.
  `GPUCMD_Add` itself is heavyweight for a 1-word write (11-register
  prologue + chunked bounds-checked memcpy loop; disassembly of the
  installed libctru gpu.o). Estimate ≈35–45 GPUCMD_Add per submit.

Honest arithmetic: ≈7–8k submits × an estimated 10–16 µs of fixed
per-submit CPU (fetch + conversion + Submit + UpdateContext + ~40
GPUCMD_Add) at 804 MHz lands at **80–125 ms/f — the missing ~110 ms**,
at ≈1.7–2.3 ms per ~125-tri surface. No other candidate in §3 comes
within an order of magnitude. This also retro-explains the world
section: world batches pay the *same* per-triangle submit cost, but a
phase-B corner view carries only a few hundred world triangles
(world ≈ 7–10 ms), and the phase-A pan-start window (FRAMET world =
16.83 ms, the high-triangle part of the pan) shows world cost scaling
with triangles, not surfaces.

## 3. Ranked suspects, with verdicts

1. **Strip-restart submit storm (§2) — PRIMARY, mechanism proven from
   source + the log's own "multiple glArrayElement" line; magnitude
   closes by arithmetic.** Hardware confirmation is now a counting
   exercise (see §4): expect lsub(g) ≈ 7–8k/f, lvert(g) ≈ 21–25k/f
   (3 verts × tris) vs 6,497 skinned verts.
2. **Shade-calc passes** (`ComputeColors`/`ComputeTexCoords`,
   `RB_DeformTessGeometry`): real CPU work but O(verts/stage) with
   ~120 verts/stage — single-digit µs per surface. Bounded, excluded as
   the main term; `g2flush − ldrawT − lemitT` prices what remains of it.
3. **`emitState` re-programming (6 TEV stages + both texture binds per
   state change)** — *mostly dead for Ghoul2*. Between consecutive
   Ghoul2 batches nothing in JkaState changes: same GLS_DEFAULT bits
   (renderer-side `GL_State` diff is empty → no layer calls at all),
   same client-array pointers (tess is a static struct — xyz/svars
   addresses are constant), same cull/texenv. The 424-byte memcmp
   therefore reports "unchanged" and emitState is skipped for nearly
   every Ghoul2 submit. It fires on world↔Ghoul2 transitions and
   multitexture world stages, i.e. tens of times per frame, not
   thousands. `lemit(w/g)` + `lemitT` will put the number on it.
   **Side finding (correctness, source-proven, hardware-unverified):**
   texture binding is *not* part of JkaState — `jkaGLBindTexture`
   records into `jkaTexBound[]` (gl_texture.c), which the memcmp never
   sees. When only the texture changes, emitState is skipped and
   `C3D_TexBind` never runs, so the submit draws with the previously
   *emitted* texture. Flagged for the picture lane; it also means
   emitState frequency is even lower than a naive read suggests.
4. **citro3d command-buffer wrap waits** — **DEAD as a wait
   mechanism**. In the installed libctru, `GPUCMD_Add` has no flush
   path at all: if a write would exceed the buffer it calls `svcBreak`
   (gpu.o disassembly). Buffer splitting (`GPUCMD_Split`, via citro3d's
   `C3Di_SplitFrame`) happens only at frame boundaries
   (`C3D_FrameBegin`, renderqueue.o). So a mid-frame fill cannot stall
   the CPU — it would crash, and 1,609 frames ran clean, i.e. the
   buffer never fills in practice. The command buffer's only possible
   contribution to the Ghoul2 interval is the CPU cost of the Add
   calls themselves, which is already counted inside suspect 1's
   per-submit cost. (`C3D_GetCmdBufUsage` exists if a future build
   wants the occupancy number.)
5. **`texParamCommon` promote-rebuild** (gl_texture.c:583) — **DEAD**
   for frame cost. It fires only when a texture with an image gets a
   mipmap min-filter while non-mipmapped, and it *logs* when it does
   ("promoted to mip chain"). The Build 12 log contains **zero**
   "promoted" lines in the whole run; filters are set once at image
   registration. No per-frame TexParameter path exists in the stage
   iterator (only TexEnv/TexCoordPointer/Bind).
6. **Per-frame texture re-upload** — already dead in the Build 12 audit
   (zero upload lines after the first FRAME line).
7. **GPU fragment/overdraw paid at SYNCDRAW** — already dead in the
   Build 12 audit (present ≈ 13–16 ms by FRAMET).
8. **FRAMET attribution artefact** — checked and cleared: at both
   `RB_EndSurface` call sites in `RB_RenderDrawSurfList`,
   `jkaFtPrevClass` still names the batch being flushed (the flush
   precedes the next surface's `JKA_FtFlushTo`), so flush time is
   charged to the batch that produced the tess data, as designed. The
   one real subtlety: a Ghoul2 interval also contains the *next*
   batch's `RB_BeginSurface` + entity setup (matrix load) — small,
   fixed per batch, and now separately visible via `g2surf`/`g2flush`.

## 4. Instrumentation landed (Build 13) and what it discriminates

FRAMET line gains, per summary window:

```
... g2surf=<ms/f> g2flush=<ms/f> wflush=<ms/f>
lsub(w/g)=<submits/f>/<submits/f> lemit(w/g)=<emitState calls/f>/<...>
lvert(w/g)=<verts/f>/<verts/f> lemitT=<ms/f> ldrawT=<ms/f>
```

- `g2surf` — whole `RB_SurfaceGhoul` (tr_ghoul2.cpp entry/exit
  brackets, JKA_FT_G2SURF). Prediction: ≈ G2COST skin + <1 ms. If it
  instead reads ≫ skin, something inside SurfaceGhoul beyond the skin
  bracket is real and this audit's census is wrong there.
- `g2flush` / `wflush` — whole `RB_EndSurface` at the two
  RB_RenderDrawSurfList call sites, classed by the batch being flushed
  (JKA_FT_G2FLUSH / JKA_FT_WFLUSH). Prediction: g2flush ≈ 105–115 ms,
  wflush ≈ world − (world surface fill) and *also* large per world
  triangle.
- `lsub(w/g)` — `jkaBackend_Submit` calls/f by class hint. **The
  discriminator:** lsub(g) ≈ 7–8k ⇒ §2 confirmed on hardware;
  lsub(g) ≈ 54 ⇒ the strip analysis is wrong and the cost is inside
  the ~54 stage iterations instead (then lemitT/ldrawT vs g2flush
  residuals split layer vs shade-calc).
- `lemit(w/g)` — actual emitState calls/f. Prediction: lemit(g) ≈
  tens, killing suspect 3 outright; a reading in the thousands would
  revive it (and point at a JkaState field churning per submit).
- `lvert(w/g)` — verts submitted/f. Prediction: lvert(g) ≈ 3× drawn
  tris ≈ 21–25k (vs 6,497 skinned): every MDX vertex is fetched ~3×
  (once per index) and copied ~3 more times downstream.
- `lemitT` / `ldrawT` — layer ms/f inside emitState vs drawChunks
  (accumulators in gl_core.c, getter `jkaGLDebugGetSubmitStats`).
  Prediction: ldrawT dominates lemitT by ≫10×, and
  g2flush − ldrawT − lemitT ≈ fetch/convert/shade-calc residue —
  i.e. most of the per-submit fixed cost sits in
  UpdateContext/GPUCMD_Add traffic *inside* C3D_DrawArrays, which is
  inside drawChunks' bracket.

Class hint plumbing: `JKA_FtFlushTo` calls
`jkaGLDebugSetSubmitClass` (the flush of batch N runs before batch
N+1's FlushTo, so its submits keep batch N's class); the list entry
resets the hint to world/other. `jkaFtReset()` also resets the layer
counters, so the census shares the FRAMET window exactly.

Files: `rd-vanilla/jka_framet.h` (sections 6–8), `rd-vanilla/tr_backend.cpp`
(class hint + EndSurface brackets), `rd-vanilla/tr_ghoul2.cpp` (G2SURF
bracket), `source/framet.cpp` (reset hook), `source/main.cpp` (print),
`gl-layer/src/gl_core.c` + `src/jka_gl_internal.h` +
`include/jka_gl_platform.h` (accumulators, timed emit/draw wrappers,
getter/reset/setter). All additive; renderer behaviour unchanged.

## 5. The fix considered PROVEN from source (described, NOT applied)

Make `R_DrawElements` take the single-draw path for tess batches:
advertise GL_EXT_compiled_vertex_array in the layer's capability story
so tr_init resolves `qglLockArraysEXT`/`qglUnlockArraysEXT` to the
layer's existing bookkeeping stubs (gl_draw.c — explicitly written for
this, audit §2c there), flipping the renderer's auto-resolution to
primitives==2. Each stage then issues **one** `qglDrawElements` →
the layer's `jkaGLDrawElements` expands the index list through
`fetchVertex` once per index into **one** `jkaBackend_Submit` per
stage. Expected effect, from the census: Ghoul2 submits/f fall
≈7–8k → ≈54 (+ world submits fall to one per stage-batch), and with
them ~99% of the per-submit fixed costs (MVP re-upload, BufInfo
rebind, UpdateContext, ~40 GPUCMD_Add each). The irreducible remainder
is one fetchVertex per index (~20k/f for characters) plus one
interleaved copy — the audit's original 2–6 ms/f class. Risks to
verify before applying (coordinator's call): the LockArrays calls in
`RB_StageIteratorGeneric`/DrawTris become live (they hit the layer's
bookkeeping-only stubs — safe by design); `r_primitives` cvar override
behaviour changes accordingly; the only other rd-vanilla consumer of
`qglLockArraysEXT` is tr_quicksprite.cpp (grep over rd-vanilla:
tr_init/tr_shade/tr_quicksprite), also NULL-guarded today.

A layer-only alternative with the same shape — batching in
`submitConverted` — does **not** work: the per-triangle cost is paid
at `qglEnd` → `jkaBackend_Submit`, below the renderer's Begin/End
granularity the layer sees; only the renderer-side path change (or
making the layer defer submits across End calls, a much riskier
state-semantics change) removes it.

## 6. Build checks

- `make -C phase2/gl-layer` (ARM, devkitARM): clean, libjkagl.a
  rebuilt; new symbols present (nm: jkaGLDebugGetSubmitStats /
  ResetSubmitStats / SetSubmitClass + accumulators).
- `make -C phase2/gl-layer hostcheck` (NO_BACKEND): OK.
- Host g++ `-fsyntax-only` (Makefile includes/defines, no `__3DS__`):
  tr_backend.cpp, tr_ghoul2.cpp, framet.cpp clean. main.cpp cannot be
  host-checked (its unconditional `<3ds.h>` needs the ARM newlib).
- ARM g++ `-fsyntax-only` with the exact m2 Makefile flags
  (`-D__3DS__ -DFINAL_BUILD -DRENDERER -D_JK2EXE -include m2_prefix.h`,
  armv6k/hard-float): tr_backend.cpp, tr_ghoul2.cpp, main.cpp,
  framet.cpp all clean — this is the pass that exercises the new
  `__3DS__`-guarded code.
- No full 3DS build run (coordinator's build-build13.sh); gl_texture.c,
  build scripts, test cards and the rsf untouched.
