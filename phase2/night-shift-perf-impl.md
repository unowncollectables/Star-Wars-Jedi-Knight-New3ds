# Night-shift perf implementation — candidates 1 + 3

Implements `night-shift-perf-plan.md` candidate 1 (indexed
unique-vertex submission) and candidate 3 (fetchVertexFast
force-inline / single-unit specialization + fetch directly into the
VBuf, deleting the drawChunks memcpy). Nothing pushed; no build
number taken (the floor verdict owns 16). Candidate artifacts are
UNNUMBERED, in `phase2/scratch/perf-candidate/`.

## What changed

### gl-layer/src/gl_draw.c
- **Indexed path** (`drawElementsIndexed`, new, called from
  `jkaGLDrawElements`): for `GL_TRIANGLES` draws on the Build 14 fast
  layout, pass 1 finds the widest index (direct loads — tess index
  arrays are aligned `glIndex_t` arrays; candidate 3), pass 2 fetches
  each unique vertex once into the destination buffer while emitting
  a remapped u16 index buffer, then submits via
  `jkaBackend_SubmitIndexed`. Destination is the backend's linear
  VBuf/IBuf when offered (`jkaBackend_DirectVerts/DirectIndices`),
  else layer scratch buffers — so on hardware the common path has
  **no submit copy at all**.
- **Fallback discipline** (Build 14 style): A/B switch off, non-fast
  layout, non-TRIANGLES mode, any index ≥ 65,536 (unique count must
  fit the u16/VBuf design), or any allocation failure → return 0 and
  the original expanded per-index path runs unchanged. Strips, fans,
  quads, generic layouts and the immediate-mode path are untouched.
- **Candidate 3 fetch**: `fetchVertexFast` is now
  `static inline __attribute__((always_inline))` (the Build 14 ELF
  had it as a real `bl` per index), plus `fetchVertexFast1U`, a
  single-unit specialization used whenever `tcBase[1]==NULL` (the
  Ghoul2 case: unit-1 texcoord array unbound) in the indexed,
  direct-expanded and accumulator loops. It is exactly the two-unit
  loop with u==1 resolved to the current-texcoord branch.
- **Candidate 3 direct fetch**: `jkaGLDrawElements` (expanded
  fallback, TRIANGLES) and `jkaGLDrawArrays` (TRIANGLES) fetch
  directly into the backend VBuf when offered and call
  `jkaBackend_Submit` on it; `drawChunks` recognises its own pointer
  and skips the memcpy.
- **New counter** `jkaGlFetchUniqueVerts`: unique vertices actually
  fetched (indexed path: per-batch uniques; all other paths: the
  per-index fetch count, since no dedup happens there).

### gl-layer/src/gl_core.c
- Backend: new linear index buffer `jkaIBuf` (65,536 u16) allocated
  in `jkaBackend_Init`, freed in Shutdown.
- `drawChunks`: memcpy skipped when the source already is `jkaVBuf`.
- `drawChunksIndexed` (new): uploads unique verts once (skip if
  already in `jkaVBuf`), points BufInfo at `jkaVBuf`, submits with
  `C3D_DrawElements(GPU_TRIANGLES, chunk, C3D_UNSIGNED_SHORT,
  jkaIBuf)`; index list chunked at triangle boundaries above 65,536
  indices. Both stencil-split passes share the one upload (the plan's
  two-sided-stencil note).
- `jkaBackend_Submit` refactored into `jkaSubmitInternal`;
  `jkaBackend_SubmitIndexed` is the same body with the indexed draw
  dispatch. The submit census counts **indexCount** verts for indexed
  draws, so `lvert(g)` stays at 23,925 and remains comparable with
  the expanded path — that is the plan's proof condition.
- `jkaGLDebugGetSubmitStats`/`Reset` carry the new counter; host
  (NO_BACKEND) stubs added for the new backend entry points
  (Direct* return NULL, so host builds exercise the scratch-buffer
  indexed path).

### gl-layer/include/jka_gl_platform.h
- `JkaGlSubmitStats.fetchUniqueVerts` (appended).
- A/B switch API `jkaGLDebugSetIndexedOpt` / `jkaGLDebugIndexedOpt`
  (same debug-setter pattern as `jkaGLDebugSetTcSwap`).
  **Default ON**, per the task rule: host verification (below) is
  bit-exact.

### gl-layer/src/jka_gl_internal.h
- Extern for the new counter; backend prototypes for
  SubmitIndexed/DirectVerts/DirectIndices.

### m2/source/main.cpp (harness A/B wiring, r_g2SkinOpt pattern)
- `jkaGLDebugSetIndexedOpt(1)` at run start; summaries alternate it
  per window (`NOTE indexedOpt -> N` log line), exactly like the
  r_g2SkinOpt A/B.
- FRAMET line gains `lfetchUniq=%.0f` (unique verts fetched/frame).

## Host verification — BIT-EXACT ✅

`phase2/scratch/perf-candidate/hostcheck.c` links the real
`gl_draw.c` + `gl_state.c` against capture stubs for the backend
seam: `Submit` appends the expanded vertex stream;
`SubmitIndexed` appends `verts[indices[i]]` (the GPU's expansion).
Baseline streams were captured from the **original** gl_draw.c
(snapshot in `scratch/perf-candidate/orig/`), then the patched code
was run on identical inputs. 10 scenarios: fast layout u32/u16/u8,
single-unit, no-colour-array, two generic-layout deviations
(stride-12 positions, float colours), TRIANGLE_STRIP conversion,
tcSwap armed, DrawArrays, non-multiple-of-3 trailing drop.

Result: **all 10 captured streams byte-identical** (`cmp` clean,
FNV-1a hashes equal, e.g. s1 `bf54afdb1c120925` before and after).
Two extra scenarios with the A/B switch OFF (expanded path with the
new force-inlined/1U fetch) are also byte-identical to baseline.
Dedup is live in the counters: s1 3,000 indexes → 880 unique fetched;
generic fallbacks report unique == fetch count, as designed.
`make -C gl-layer hostcheck` passes.

Caveat, stated plainly: on host, DirectVerts/DirectIndices return
NULL, so the verified path is the scratch-buffer indexed path. The
direct-to-VBuf branch differs only in destination pointer (same
fetch code) and the backend memcpy-skip (pointer-equality), which
the ARM build + code review cover; hardware FRAMET is the verdict.

## Candidate build

**SUCCESS** (exit 0, full layer + m2 harness compile + makerom).
Artifacts: `jka3ds-PERFCAND.cia` (870,336 B), `jka3ds-PERFCAND.3dsx`
(1,339,784 B), `jka3ds-PERFCAND.elf` — build log at
`scratch/perf-candidate/build.log` (only pre-existing upstream
warnings).

Built with `scratch/perf-candidate/build-perf-candidate.sh`
(Build 15 script mechanics; m2 Makefile TARGET unchanged, outputs
renamed on copy). Artifacts:
`phase2/scratch/perf-candidate/jka3ds-PERFCAND.cia` / `.3dsx` /
`.elf`. The CIA uses the Build 15 RSF/title slot — it is a scratch
candidate, not a numbered build.

## Expected FRAMET movement (from the plan, Build 14 baseline)

- `lfetchUniq` ≈ 6.9k/frame in character windows (vs `lfetchVerts`
  ≈ 25.9k), at **unchanged `lvert(g)=23,925`**.
- `lfetchT` 17.3 → ≈4.6–6 ms; `ldrawT` 13.8 → ≈4.5–5.5 ms
  (candidate 1) with candidate 3's residual (inline fetch +
  direct-to-VBuf) folded in, since both land together here.
- Counted expectation ≈ −21 ms standalone (plan candidate 1) plus
  part of candidate 3's −3…−5 post-1 residual; wall ≈72 → ≈48–51
  in character windows if the plan's pricing holds. Refutation
  signature per the plan: `lfetchT` stays ≈17 despite uniques-only
  fetch → cost is per-unique cache misses, not redundancy.
- A/B reading: alternate windows have `indexedOpt` 1/0; in 0 windows
  `lfetchUniq` == `lfetchVerts` and the Build 14 numbers should
  reappear.

## Not done / deliberately out of scope
- Candidate 2 (r_lodbias preseed), 4a (SYNCDRAW A/B), 7 (MVP cache /
  TEV hygiene): not in this task's scope.
- No push, no build number, work-log.md and the shift log untouched.
