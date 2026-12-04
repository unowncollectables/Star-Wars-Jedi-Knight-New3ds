# Build 5 invisible geometry — clip-space analysis (Build 6)

## Symptom (Nate's hardware verdict, Dec 3, 2026)

Build 5's log was flawless — both textures DMA-uploaded (texB into the
very VRAM address that faulted in Build 4), FRAME 0 presented, 5,284
frames at a steady 16.9 ms, clean suspend/resume/exit — and the top
screen was **solid clear-blue**. Clear colour and present work; no
triangle, no quad. Both submission paths (client arrays and immediate
mode) converge on `jkaBackend_Submit`, so the defect had to be in the
shared path: MVP upload, state emission, buffer submission, or the
shader.

## Suspect list, ranked (pre-fix)

1. **MVP / clip-space path** (`uploadMvp` in gl_core.c) — the only
   component that can make *correctly submitted* geometry vanish
   wholesale without touching the clear.
2. **Draw submission** (BufInfo permutation, attribute loaders, draw
   count) — would equally kill both paths.
3. **Depth test** — inverted-depth convention mishandled could reject
   every fragment while leaving colour writes enabled.
4. **Face culling / winding** — the smoke app never enables
   GL_CULL_FACE, so the layer emits GPU_CULL_NONE; exonerated by
   reading the app + state defaults before any hardware run.
5. **Viewport / scissor** — state reset defaults the viewport to
   400×240 and scissor test is off; emitState's swapped argument
   order lands on (0, 0, 240, 400), the full tilted framebuffer.
   Exonerated by reading.
6. **TEV / texture state** — even a total texture failure shows
   vertex colours under MODULATE-with-passthrough; the clear is
   dark blue (0.05, 0.07, 0.16), not a texture colour. Exonerated
   by reading.

## The proof (citro3d ground truth, from the installed toolchain)

Suspect 1 was settled without hardware, from citro3d's own binaries
in /opt/devkitpro (arm-none-eabi-objdump of libcitro3d.a members):

- **`C3D_FVUnifMtxNx4` is a plain struct copy** (c3d/uniforms.h):
  `ptr[i] = mtx->r[i]`. Uniform register (id+i) receives C3D_Mtx
  row i verbatim; the shader's `dp4 outpos.k, mvp[k], pos` therefore
  consumes row k as clip row k. No transposition happens on upload.
- **`Mtx_PerspTilt`'s z row** (mtx_persptilt.o): r[2].z = near/(near−far),
  r[2].w = near·far/(near−far), r[3].z = −1. For eye z = −near:
  clip z/w = −1. For eye z = −far: clip z/w = 0.
- **`Mtx_OrthoTilt`'s z row** (mtx_orthotilt.o) agrees: eye-space
  [−near, −far] maps into clip z ∈ [−1, 0].

**PICA200 clip space is z ∈ [−1, 0] — near = −1, far = 0.** Buffer
depth is −z/w (1.0 at near), which is why citro3d's own 3D examples
test with GPU_GREATER and why the layer's depth-func flip
(GL_LEQUAL → GPU_GEQUAL) and its clear-depth word ((1−d)·2²⁴) were
already correct.

## The three defects (all in Build 5's `uploadMvp`)

1. **Wrong target range for the z fold — the total kill.** The fold
   used a = −(far−near)/2, b = 1−(near+far)/2, mapping GL NDC z
   [−1,1] into **[0,1] with near at +1**. Every vertex the layer ever
   produced had clip z ∈ [0, +w]; the hardware z-clips everything
   outside [−w, 0]. The smoke scene sits at GL z = 0 → folded
   z = +0.5w → **the entire scene clipped, both primitives, every
   frame.** Clear is a GX fill and never passes through clipping —
   hence a flawless log and a perfect blue screen.
2. **Transpose on upload.** The old code scattered transformed row
   i's components across all four FVecs (out.r[0..3].comp_i), so the
   shader received the transpose of the intended matrix. For the
   smoke scene's near-diagonal ortho this alone would still have
   landed in clip space (mirrored) — a real defect, not the kill.
3. **Tilt permuted within rows instead of swapping them.** The old
   o = (r1, −r0, …) permuted each row's own components; citro3d's
   tilt takes clip.x's row from the GL **Y row** verbatim and
   clip.y's row as the negated **X row**. For diagonal matrices the
   results differ in scale and sign — again distorting, not killing.

## The fix (gl_core.c, Build 6)

`jkaClipRows()` builds the four clip rows the shader consumes:
rows[0] = GL y-row, rows[1] = −(GL x-row),
rows[2] = a·(z-row) + b·(w-row) with **a = (depthFar−depthNear)/2,
b = −(depthFar+depthNear)/2** (GL NDC z −1 → −1, +1 → 0), rows[3] =
w-row. `uploadMvp` assigns each row to its own FVec — no scatter.
The stale "[0,1] with 1.0 at the near plane" claim in the file
header is corrected.

Expected values for the smoke ortho (depthRange 0..1), triangle v0
(−0.80, −0.55, 0): clip = (−0.733, +0.800, −0.500, 1.0) — in range,
buffer depth 0.5 vs cleared 0.0, GPU_GEQUAL passes.

## Build 6 = confirmation ladder (not an open question)

The cause is proven, so the ladder is reduced to the fixed path plus
discriminators, in case a second defect is hiding behind the first:

- **P1 RAW** — identity matrices, untextured vertex-colour triangle,
  depth off. Isolates submission + TEV passthrough.
- **P2 SCENE** — the exact Build 5 scene.
- **P3 NODEPTH** — P2 with depth test off, magenta clear. P2✗ + P3✓
  would re-implicate depth.
- **P4 CULL** — P2 with GL_CULL_FACE on. Only-P4✗ would implicate
  the cull/winding mapping.

The layer gained a permanent diagnostic: `jkaGLDebugArmClipLog()`
arms a one-shot log at the next Submit (vertex count, emitted
cull/depth state, and the first vertices' clip coordinates computed
by `jkaClipRows` itself, with an in-range flag using the PICA
volume −w ≤ x,y ≤ w, −w ≤ z ≤ 0). The ladder app arms it at every
phase start, so build6.log carries the numbers next to Nate's eyes.
