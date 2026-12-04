# M3 Frame-Cost Audit — where the 111.75 ms frame actually goes (Lane B, Build 12)

Evidence base: Nate's hardware log `~/workspace/user/files/build11.log` (1,164 lines,
re-verified line by line for this audit), the vendored rd-vanilla sources in
`phase2/m2/rd-vanilla/`, the harness in `phase2/m2/source/`, and the clean-room GL
layer in `phase2/gl-layer/src/`. All numbers below are from that log or from
arithmetic on it; anything not measured is labelled a suspect, not a finding.

---

## 1. The log, re-verified

### 1.1 The frame average is cumulative and bimodal — confirmed

`FRAME` lines print `(now - runT0) / frame`, a cumulative average. Differencing
consecutive FRAME lines (10 s windows) gives the instantaneous rate:

| Window (frames) | Δt | Instantaneous |
|---|---|---|
| 103 → 558 (spawn pan, phase A) | 10.2 s / 455 f | **22.4 ms/f** |
| 558 → 626 (first NPC-view window) | 10.0 s / 68 f | **147.1 ms/f** |
| 626 → 1554 (NPC view, phase B, 14 windows) | ~10 s each | **147–155 ms/f, stable** |

Final: 1,609 frames / 179,802 ms = 111.75 ms/f cumulative — exactly the weighted
mix of ~10 s of load-adjacent frames, 455 frames at ~22 ms, and ~1,050 frames at
~151 ms. **The number to explain is ~151 ms/f in phase B, i.e. ~129 ms/f more
than phase A on the same map, same renderer, same frame loop.**

The cut is the harness camera: phase A is Build 8's spawn pan; at t = 20 s the
camera cuts to the NPC group (`CAMERA phase B` line) — Kyle/Luke at their
academy5 spawns, Reborn staged, all three close to the camera and large on
screen.

### 1.2 What phase B is NOT — exclusions proven from the log

- **Not Ghoul2 skinning.** G2COST (M3 PATCH 04, `svcGetSystemTick` brackets
  inside the renderer) prices all of it: phase B skin = Kyle 5.62–6.58 +
  Luke 4.37–5.06 + Reborn 4.84–5.64 ≈ **14.8–17.3 ms/f** (6,497 verts/f);
  skeleton eval ≈ 0.01 ms/f. skinopt on/off differs by ~1.5 ms/f total.
  Phase A skin was already 6.7 ms/f (2,917 verts/f — LOD-reduced, characters
  at the edge of the pan), so skinning's *delta* is only ~+9 ms of the +129.
- **Not triangle count.** The renderer's own `r_speeds` counters exist
  only for frames ≤ ~240 (the harness turns `r_speeds` off after frame
  240, so **there is no phase-B RE data at all** — an earlier reading of
  this log misattributed the tail samples to phase B; they are the end
  of the phase-A pan). Within phase A, drawn tris fell from **8,839/f to
  ~284/f** (mean 5,210 over the first ~100 sampled frames, ~344 over the
  last ~140) while frame time stayed ~22 ms/f — across a 30× range,
  world triangle count does not move frame time. Phase B looks at the
  same academy5 room from the corner the pan ended facing, so its world
  load is at the low end of that already-tested range.
- **Not drawsurf count.** `r_speeds` shaders/surfaces over the sampled
  phase-A frames: 32/171 early, 27/134–145 late — same order throughout.
  For per-drawsurf overhead to explain 129 ms across ~140 drawsurfs it
  would need to be ~0.9 ms per drawsurf — and then phase A, with *more*
  drawsurfs, would show it too. It doesn't.
- **Not a leak / not allocator churn.** `ri mem live` is a constant
  3,398,456 B in every FRAME line, first to last.
- **Not per-frame texture uploads.** 645 upload lines exist in the log and
  **zero of them occur after the first FRAME line** (all at registration /
  first use). The two silent-path worries check out in source:
  - `glTexSubImage2D` — the layer's implementation is a stub that drops the
    upload and **logs once** (`gl_stubs.c`). No such line exists in the log,
    so it was never called in the entire run. Its only renderer caller is
    `tr_draw.cpp`'s dynamic-image path (fonts/videomap-style updates).
  - Lightmaps — uploaded once in `R_LoadLightmaps` at world load; there is
    no per-frame lightmap update path in rd-vanilla. `glCopyTexSubImage2D`
    is likewise a log-once stub, never logged.
- **Not stencil shadow volumes.** Ghoul2 shadow surfaces are only generated
  for `r_shadows == 2` (stencil) or `== 3` (`tr_ghoul2.cpp:2388,2409`); the
  harness never sets it, the default is 1, and `RB_ShadowFinish` early-outs
  unless `== 2` (`tr_shadows.cpp:421`).
- **Not dynamic glow.** `RB_DrawSurfs`' glow block needs
  `g_bDynamicGlowSupported && r_DynamicGlow`; glow support requires the
  rectangle-texture/combiner capability story this layer honestly does not
  advertise, and `r_DynamicGlow` defaults to 0. The `BindTexture
  unsupported target 0x84f5` lines at init are the (dead) glow-image probes.
- **Not a harness delay.** The frame loop in `source/main.cpp` has no sleep,
  no vsync wait, no frame cap: input poll, camera math, one
  `jkaGL_PlatformBeginFrame`, the RE calls, present, loop. The only
  `svcSleepThread` in the program is the *main* thread's 10 ms APT pump,
  which does not gate the worker thread's frame loop.

### 1.3 Per-frame work in phase B, enumerated from source

One harness frame is:

1. **Harness**: `hidScanInput`, camera/refdef setup, `M2_SetFrameTime`.
2. **`jkaGL_PlatformBeginFrame`** → `C3D_FrameBegin(C3D_FRAME_SYNCDRAW)` +
   `C3D_FrameDrawOn`. SYNCDRAW is the citro3d mode that **blocks until the
   previous frame's GPU work has completed** — this is the frame's sync
   point, and it sits *before* `RE_BeginFrame` in the harness loop.
3. **`RE_BeginFrame`** — queues RC_DRAW_BUFFER; no backend execution.
4. **`RE_ClearScene` + `G2Chars_AddToScene`** — 3 `AddRefEntityToScene`.
5. **`RE_RenderScene` (frontend)** — `R_RenderView`: frustum setup,
   `R_GenerateDrawSurfs` (BSP vis walk over ~17–27 leafs, entity surface
   generation incl. Ghoul2 skeleton evaluation via `R_AddGhoulSurfaces`),
   radix sort of ~140 drawsurfs. Produces *commands only*.
6. **`RE_EndFrame` → `R_IssueRenderCommands` → `RB_ExecuteRenderCommands`**
   — the backend actually runs here, synchronously, same thread:
   - `RB_DrawBuffer` (clear colour/depth via the layer),
   - `RB_DrawSurfs` → `RB_RenderDrawSurfList`: `RB_BeginDrawingView`
     (viewport/scissor, clear), then per drawsurf: shader-batch
     `RB_BeginSurface`/`RB_EndSurface` around `rb_surfaceTable[type]`.
     World faces/grids fill `tess` from BSP arrays; **Ghoul2 surfaces
     (`SF_MDX` → `RB_SurfaceGhoul`) skin into `tess`** (the G2COST-priced
     ~15 ms). `RB_EndSurface` runs the shader stage iterator
     (`RB_StageIteratorGeneric`, or `…Sky` for sky): per stage it computes
     texcoords/colours in `tess.svars` (lightmap + diffuse bundles,
     fog/dlight/dynamic-light passes where flagged) and submits via
     `R_DrawElements`/strip path into the GL layer.
   - `RB_SwapBuffers`: `qglFinish` is **skipped** in practice
     (`r_finish` defaults 0 ⇒ `glState.finishCalled` is set in
     `RB_BeginDrawingView`; and the layer's in-frame Finish is a no-op by
     design — citro3d has no mid-frame fence), then `ri.WIN_Present`.
7. **`WIN_Present` (harness `ri.cpp`)** → `jkaGL_PlatformPresent` →
   `C3D_FrameEnd(0)`: flushes the GX command list, kicks the display
   transfer, swaps. Flags = 0: no explicit CPU wait here — the wait, if
   any, is deferred to the next frame's SYNCDRAW `FrameBegin` (step 2).

**GL layer submission cost (bounded from source).** Every submitted vertex
is handled three times on the CPU: (i) `fetchVertex` snapshots it from the
renderer
...[truncated 7052 chars]'s
scattered client arrays into the interleaved `JkaVertex` (**44 bytes**:
pos 3f + col 4f + tc 2×2f) in the immediate accumulator — per component it
calls `fetchComp` (a `memcpy` + type switch per float, ~11 calls/vertex);
(ii) strip/fan conversion if the batch isn't already a triangle list;
(iii) `drawChunks` `memcpy`s the whole batch again into the single linear
vertex buffer (65,536 verts) before `C3D_DrawArrays`. State is diffed
(`memcmp` of the shadow `JkaState`) per submit and only re-emitted on
change, **but `uploadMvp` + `fogEmit` run on every submit** and
`emitState` re-binds both texture units and re-programs all 6 TEV stages
whenever state changed. Phase B submits ≈ world indexes (~1–10k) +
Ghoul2 6,497 skinned verts × their index counts ≈ **8–20k verts/f** →
~0.7–1.8 MB/f of CPU copies plus per-component fetch overhead: order
**2–6 ms/f**, not 130 (see suspect 3).

---

## 2. The double mip upload — mechanism proven, fix landed

**What the log shows.** 83 textures, 645 upload lines totalling
12,805,508 bytes, only 482 distinct (tex, level) pairs: **122 uploads
are at levels the texture never allocated, totalling 3,716 bytes**,
and 163 uploads (2,086,912 bytes) repeat an already-uploaded
(tex, level) — the authored chain overwriting the generated one
(in-range levels) plus the out-of-range tail.

**Mechanism (renderer + layer together).**

1. rd-vanilla `UploadImage` (`tr_image.cpp:698–731`) uploads level 0, then
   runs its *own* mip loop — `R_MipMap` + `qglTexImage2D(level = 1, 2, …)`
   while `width > 1 || height > 1`, i.e. all the way down to 1×1
   (a 256×256 texture: levels 1–8; a 16×16: levels 1–4).
2. The layer's level-0 handler (`gl_texture.c` `jkaGLTexImage2D`) builds
   the GPU texture immediately via `texBuild`. Because the renderer sets
   `GL_TEXTURE_MIN_FILTER` only *after* `UploadImage` returns, the filter
   at build time is the layer default `GL_NEAREST_MIPMAP_LINEAR` — a
   mipmap filter — so `texBuild` calls `C3D_TexInitMipmap` and uploads a
   full CPU-generated chain, levels `0..tex->maxLevel`.
3. citro3d's `maxLevel` stops at the 8×8 tile floor
   (`C3D_TexCalcMaxLevel`): 256×256 → levels 0–5, 16×16 → levels 0–1.
   The renderer's chain is longer than the allocation.
4. The layer's level->0 handler passed **any** level straight to
   `C3D_TexLoadImage` with no bounds check. citro3d addresses level *L*
   at `data + C3D_TexCalcTotalSize(size, L-1)` (`texture.h`
   `C3D_TexGetImagePtr`) — for *L* > maxLevel that pointer is **past the
   end of the texture's linear allocation**. Every one of the 122
   out-of-range uploads was therefore a DMA/memcpy write into heap
   beyond the texture. That it never crashed is luck of heap layout,
   not safety.

**Classification:** load-time only (zero frame-time cost — §1.2), small
in bytes (21 KB), but a live heap-corruption bug at registration.
In-range duplicate levels (1..maxLevel) are *not* waste to eliminate:
the renderer's authored `R_MipMap` chain overwriting the layer's
generated chain is desktop-parity behaviour and arguably the better
data.

**Fix landed** (`phase2/gl-layer/src/gl_texture.c`, level->0 path):
drop any upload with `level > tex->maxLevel`, with a per-upload log line
(`upload dropped — exceeds allocated mip chain`). Expected saving: the
122 out-of-bounds writes and their 3,716 bytes of upload work at load;
zero frame-time change; removes a corruption source that could have
been silently eating heap near texture allocations.

No other fix is landed. Everything in §3 is unproven, so per the brief
it stays instrumentation-only.

---

## 3. The missing ~129 ms — ranked suspects

What changed at the cut, and only this: three characters went from
small/edge-of-frame (2,917 LOD verts, ~6.7 ms skin) to **large,
close-up, centre-frame** (6,497 verts, ~15 ms skin), in front of the
same room. The delta must live in work that scales with the characters'
*screen area* or their *batch structure*, not their vertex count.

1. **GPU-bound: fragment/overdraw on close-up Ghoul2 surfaces, paid as
   CPU wait at the SYNCDRAW `FrameBegin`.** Each character surface runs
   multiple shader stages (diffuse + lightmap/specular bundles in the
   generic stage iterator), so screen pixels covered by a character are
   shaded several times, at 400×240 with the characters filling much of
   the frame. If the PICA200 is still rasterising frame *N* when the
   CPU arrives to start frame *N+1*, `C3D_FrameBegin(SYNCDRAW)` blocks
   — the cost would appear in FRAMET `present`, *not* in any backend
   section, which is exactly why no CPU-side accounting has found it.
   *For:* explains the cliff at the camera cut, the stability
   (~150 ms every window for 160 s), and why CPU-visible work
   (skinning, tris, drawsurfs) doesn't add up. *Against:* raw fill math
   (96,000 px × even 20× overdraw ≈ 2 M frags) only reaches ~130 ms if
   effective textured throughput is ~15 Mfrag/s — low for PICA200, so
   this likely needs a pathological multiplier (e.g. a stage forcing
   per-fragment work the TEV path handles badly, or command-buffer
   behaviour below).
2. **Command-buffer saturation inside the backend.** citro3d's default
   command buffer is finite; `C3D_FrameEnd(0)` doesn't wait, but a
   `C3D_*` call mid-frame that finds the GX command list full must
   flush/wait. Phase B's Ghoul2 batches submit many small draws with
   frequent state changes (each `emitState` re-binds textures and
   re-programs 6 TEV stages); if the buffer wraps repeatedly per frame,
   the waits land *inside* `RB_EndSurface` → FRAMET `ghoul2`/`world`
   would show them, inflated well beyond the CPU work §1.3 bounds.
3. **Vertex staging / per-index fetch overhead in the layer.** Bounded
   in §1.3 at ~2–6 ms/f for phase B volumes. *Against:* phase A staged
   comparable vertex counts (world `c_vertexes` up to 7,900/f in the
   `r_speeds` samples) at 22 ms total. Would need a phase-B-specific
   blow-up (e.g. Ghoul2 tess batches flushing per-surface through the
   strip path in tiny batches). FRAMET `ghoul2` minus G2COST skin
   prices exactly this.
4. **Shade-calc passes over Ghoul2 tess** (`RB_StageIteratorGeneric`:
   per-stage texcoord/colour generation, dynamic-light and fog passes
   over 6,497 verts × stages, on the CPU, in `RB_EndSurface`). Real
   work, plausibly several ms, unlikely to be 100+. Also priced by
   FRAMET `ghoul2` minus G2COST skin (suspects 2–4 share that bucket;
   they separate by what a follow-up build toggles — see §4).
5. **Frontend surprise** (vis/entity generation behaving differently
   with the characters in the centre leaf — e.g. Ghoul2 surface
   generation re-running LOD/surface splits per frame). G2COST already
   clears skeleton eval (0.01 ms/f); the rest of frontend is one
   `R_GenerateDrawSurfs` over ~27 leafs and ~140 drawsurfs. FRAMET
   `front` settles it directly.
6. **Present at `C3D_FrameEnd` itself** (display transfer of the
   400×240 RGBA8 target + buffer swap stalling on vsync cadence).
   Bounded by construction: a pure vsync miss costs ≤ 16.7 ms quanta,
   and 151 ms is not a multiple of the 60 Hz cadence — but a transfer
   back-pressure stall would still show in `present`.

---

## 4. What FRAMET discriminates on hardware (Build 12)

FRAMET prints one line per existing 10 s summary window, next to FRAME
and G2COST, e.g.:

```
FRAMET win=66f wall=151.20 front=… world=… ghoul2=… other=… present=… harness=… resid=… surfs(w/g/o)=…/…/…
```

Sections (full definitions in `rd-vanilla/jka_framet.h`): **front** =
`RE_RenderScene`; **world / ghoul2 / other** = `RB_RenderDrawSurfList`
split by surface class with inter-surface interval attribution (a
batch's `RB_EndSurface` flush is charged to the batch that produced the
tess data; sky batches, flares/entities/polys, `RB_BeginDrawingView`,
shadow finish and post-renders go to **other**); **present** =
`RB_SwapBuffers` finish + `WIN_Present` **plus** the harness's
`jkaGL_PlatformBeginFrame` (the SYNCDRAW sync point); **harness** =
harness work outside the RE calls; **resid** = wall − sections
(RE command plumbing, `ClearScene`, `AddRefEntityToScene`, logging).
`surfs(w/g/o)` gives the per-frame surface-call counts per class so a
section's ms can be read per surface.

Decision table for the phase-B windows:

| Observation | Verdict |
|---|---|
| `present` ≈ 100+ ms | Suspect 1 (GPU-bound, SYNCDRAW wait) — or 6 if `present` is high already in phase A windows. Next step is GPU-side: stage/overdraw reduction, not CPU optimisation. |
| `ghoul2` ≈ 100+ ms, ≫ G2COST skin (~15) | Suspects 2–4: the Ghoul2 *flush* path. Separate next build: count submits/verts per class in the layer, and A/B `r_g2SkinOpt`-style toggles for stage passes. |
| `world` jumps in phase B | Not expected (same room) — would indict state re-emission on world batches interleaved with Ghoul2 batches (`emitState` per batch switch). |
| `front` ≈ 100+ ms | Suspect 5 — frontend; profile `R_GenerateDrawSurfs` next. |
| `resid` large | The split is missing something structural (command plumbing / entity add) — read before optimising anything. |
| All sections small, `wall` still ~151 | Contradiction ⇒ the time is outside the worker's frame loop entirely (thread scheduling / APT interference) — a new suspect, and FRAMET will have earned its keep by exclusion. |

Phase A windows are the control: FRAMET should roughly sum to ~22 ms
there, validating the attribution before phase B's numbers are trusted.

---

## 5. Files touched

| File | Change |
|---|---|
| `phase2/m2/rd-vanilla/jka_framet.h` | **New.** FRAMET section enum, accumulators, `JKA_FT_ADD` (no-op off-3DS). |
| `phase2/m2/source/framet.cpp` | **New.** Accumulator storage + `jkaFtReset()` (G2COST pattern). Picked up by the m2 Makefile's `source/*.cpp` wildcard — no Makefile edit. |
| `phase2/m2/rd-vanilla/tr_scene.cpp` | `RE_RenderScene` bracketed → `front`. |
| `phase2/m2/rd-vanilla/tr_backend.cpp` | `RB_RenderDrawSurfList` interval attribution → `world`/`ghoul2`/`other` + surface counts; `RB_SwapBuffers` bracket → `present`. |
| `phase2/m2/source/main.cpp` | Harness segment brackets → `harness`; `PlatformBeginFrame` bracket → `present`; FRAMET print + reset in the 10 s summary block. (Additive only — the Build 12 red-smear ladder from the parallel lane is untouched.) |
| `phase2/gl-layer/src/gl_texture.c` | **The one proven fix:** drop `TexImage2D` levels above the allocated mip chain (§2). |

Verified: `make -C phase2/gl-layer` and `make -C phase2/m2` (the exact
flags of `build-build11.sh`) both build and link clean with these
changes (only pre-existing warnings). No CIA was built — Build 12
convergence (Makefile TARGET/title, build script, packaging) is the
coordinator's, per the brief.
