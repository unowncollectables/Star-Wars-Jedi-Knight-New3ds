# M3 Red-Smear Audit — Build 11 world render (Lane A, for Build 12)

Nate's eyes on Build 11 (first real BSP world render, `maps/academy5.bsp`,
rd-vanilla, 1,609 frames, clean exit): **"red smeared texture on a static
like screen."** Academy5 is Yavin — green/brown palette. A red, smeared,
full-screen-dominant result with only ~33–56 drawsurfs / ≤8,810 tris per
frame means one/few large surfaces are sampling *wrong texels*, not that
geometry or visibility is broken.

This audit ranks mechanisms from source + the Build 11 log
(`~/workspace/user/files/build11.log`), and lands **discriminating
instrumentation only** — no speculative fix. Build 12 runs a 4-phase
ladder (§3) whose outcome names the culprit.

---

## 1. What is already PROVEN good (exonerated by Build 9 + the log)

- **Single-texture sampling, clip fold, basic state** — Build 9's synthetic
  single-texture scenes rendered correctly on hardware through this same
  GL layer. Anything the world path shares with that path (RGBA8 convert,
  Morton swizzle for ≥8×8 levels, TEV stage 0, MVP/clip fold) is proven.
- **RGBA channel order** — `convertPixels` (`gl-layer/src/gl_texture.c`,
  the `GL_RGB`/`GL_RGBA` + `GL_UNSIGNED_BYTE` branch) copies R,G,B,A
  straight through; lightmaps go through the *same* branch (see §2.3).
  An RGB→BGR swap would have reddened Build 9 too. **Exonerated.**
- **Per-unit texcoord fetch in the layer's hot path** —
  `fetchVertex` (`gl-layer/src/gl_draw.c`) loops `u in [0,2)` and reads
  `jkaState.tptr[u]` per unit into `out->tc[u]`; `jkaGLTexCoordPointer`
  records into `tptr[jkaState.clientActiveUnit]`, and rd-vanilla's
  `GL_SelectTexture` (`rd-vanilla/tr_backend.cpp`) sets **both**
  `qglActiveTextureARB` and `qglClientActiveTextureARB`. In
  `DrawMultitextured` (`rd-vanilla/tr_shade.cpp:457–496`) the diffuse
  pointer is set under unit 0 and the lightmap pointer under unit 1.
  **The client-array cross-feed hypothesis is exonerated as written** —
  with two live exceptions ranked as Suspect 2 below.
- **Lightmap expansion** — `R_LoadLightmaps` (`rd-vanilla/tr_bsp.cpp:174`,
  `LIGHTMAP_SIZE 128` at :173) expands the 3-byte lump to RGBA correctly
  (`image[j*4+3]=255`), channel order preserved by
  `R_ColorShiftLightingBytes` (:106; its overbright shift scales all
  channels by one normalising factor — hue-preserving, and the log says
  "0 overbright bits", `build11.log:159`). Log evidence: exactly **22
  lightmaps**, textures **2075–2096**, each `128x128 RGBA8 levels=5`,
  L0 upload 65,536 bytes — dimensions, count and sizes all correct, and
  (unlike diffuse textures) **no second caller mip chain** — because
  lightmaps are created `mipmap=qfalse`, so `Upload32`
  (`rd-vanilla/tr_image.cpp:557`) uploads L0 only (`goto done`).

## 2. Ranked suspects

### Suspect 1 — MOST LIKELY: caller mip levels written **past the end of the allocated chain** corrupt neighbouring textures in linear memory

- **Mechanism.** Two mip chains exist for every mipmapped texture.
  (a) At `TexImage2D` level 0 the layer builds its own chain in
  `texBuild` (`gl_texture.c`), stopping at the 8×8 level:
  `C3D_TexInitMipmap` reports `levels=6` for 256×256 (256…8), `levels=5`
  for 128×128, `levels=2` for 16×16. (b) The renderer then uploads its
  own chain down to 1×1 via `TexImage2D` levels 1…N (`Upload32`'s
  `while (width > 1 || height > 1)` loop). Levels that fit are merely
  overwritten twice (wasteful, content-equivalent). **Levels beyond the
  layer's chain — 6, 7, 8 for every 256×256 texture; 5, 6, 7 for
  128×128; up to 4 for 16×16 — fall into the level>0 path in
  `jkaGLTexImage2D` and are handed to `C3D_TexLoadImage(tex, …, level)`
  with a level the `C3D_Tex` was never allocated for.** citro3d computes
  the level's offset inside/after the texture allocation; textures live
  back-to-back in linear heap (log data pointers are dense:
  lightmaps at `0x144f5b00, 0x1450b000, 0x14520500, …`). An
  out-of-chain write lands in the *next* texture's texels.
- **Log evidence.** Every mipmapped diffuse texture shows the double
  chain plus the beyond-chain tail, e.g. tex 2108 (256×256, `levels=6`):
  L0–L5 (layer), then L1–L5 again **plus L6 (64 B), L7 (16 B), L8 (4 B)**
  (caller). Same pattern for 2097–2107 and 2109–2114. The texture
  immediately before lightmap 0 (tex 2075) is tex 2074 (32×32,
  `levels=3`), whose caller chain runs to L5 — its beyond-chain writes
  land directly ahead of the lightmap block. Sub-8×8 levels are also
  staged **raw (memcpy), not Morton-swizzled** (`gl_texture.c` level>0
  path: `if (width >= 8 && height >= 8) swizzle else memcpy`), so even
  in-chain small levels are layout-suspect.
- **Predicted signature.** Corruption is *adjacency-dependent garbage*,
  not a clean transform: smeared/wrong-colour texels on surfaces whose
  texture happens to neighbour an over-written allocation; a dominant
  colour (here red) from whatever mip data landed there; static-looking
  because the corruption is baked at load, not per-frame. Fits Nate's
  description exactly, and explains why Build 9 (few small textures,
  no dense packing, no world) never showed it.
- **Discriminator in Build 12.** New log line at the level>0 path:
  `texture %u level %d BEYOND allocated chain (levels=%d …)` — the
  Build 12 log will enumerate every out-of-chain write. P-A (lightmap
  only) vs P-B (diffuse only) then shows *which* texture family carries
  the visible corruption. (Fix, once proven, is the coordinator's call:
  clamp/drop beyond-chain levels, or let the layer own the whole chain.)

### Suspect 2 — texcoord sets swapped at the GPU attribute fetch (BufInfo permutation), not in the fetch code

- **Mechanism.** §1 exonerates the CPU-side wiring. What source alone
  cannot prove is the last hop: `drawChunks` (`gl-layer/src/gl_core.c`)
  submits the interleaved `JkaVertex {pos[3], col[4], tc[2][2]}`
  (44 B) with `BufInfo_Add(buf, jkaVBuf, sizeof(JkaVertex), 4, 0x3210)`
  against AttrInfo loaders v0=pos, v1=col, v2=tc0, v3=tc1
  (`jkaBackend_Init`) and the picasso shader's `.out outtc0 texcoord0 /
  outtc1 texcoord1` passthrough (`gl-layer/shader/vshader.pica:17–18`).
  If the permutation/loader mapping exchanges v2/v3, the diffuse unit
  samples with lightmap coords (small atlas subrange → one edge region
  stretched across the face = **classic smear**) and the lightmap unit
  samples with diffuse coords (tiled lightmap → blotchy multiply).
  Build 9 cannot exonerate this: its scenes used one texture unit, so a
  tc0/tc1 exchange is invisible there.
- **Predicted signature.** Clean, geometry-following smear on *every*
  multitextured surface (not adjacency garbage); diffuse detail gone,
  replaced by stretched edge texels; colour cast from whichever lightmap
  edge texels dominate.
- **Discriminators in Build 12.** (a) **P-D**: the layer exchanges the
  two texcoord sets per-vertex (`jkaGLDebugSetTcSwap`). If the stock
  image is already effectively cross-fed, **P-D will look correct** —
  the inversion is the proof. (b) **STATELOG** (armed at each phase
  change) prints per-unit bound texture, texenv mode, the client
  `tptr` pointers (identical pointers would prove a CPU cross-feed in
  the log), and the submitted vertices' tc0/tc1 ranges — lightmap sets
  sit in a small subrange, diffuse sets span [0,1]+, so a swap is
  numerically visible.
- **Related landmine (NOT live in Build 11, do not chase):**
  `R_ArrayElementDiscrete` (`tr_shade.cpp:52`) calls
  `qglMultiTexCoord2fARB(0, …)` / `(1, …)` with literal 0/1 instead of
  `GL_TEXTURE0_ARB`/`GL_TEXTURE1_ARB`; the layer's
  `jkaGLMultiTexCoord2fARB` validates the enum and drops both calls.
  That path only runs at `r_primitives=3`; the log says
  "multiple glArrayElement" (primitives=1, strip path via the layer's
  `ArrayElement`, which uses the correct client arrays). Noted for the
  record; the ladder does not exercise it.

### Suspect 3 — TEV: unit 0's texenv mode is inherited, never set by the multitexture path

- **Mechanism.** `DrawMultitextured` sets `GL_TexEnv` only on unit 1
  (`tess.shader->multitextureEnv`, normally `GL_MODULATE`; `GL_REPLACE`
  when `r_lightmap`). Unit 0 keeps whatever mode a previous stage/draw
  left in `jkaState.texEnvMode[0]` (reset default `GL_MODULATE`,
  `gl-layer/src/gl_state.c:19`). The layer's `tevStage`
  (`gl_core.c`) faithfully implements MODULATE as
  `prev × texture` per stage, with stage 1's `prev = GPU_PREVIOUS` —
  that part is correct. But if any earlier additive stage left unit 0 at
  `GL_ADD`, world diffuse would be *added* to vertex colour instead of
  modulated — washed/bright, colour-shifted toward the diffuse palette.
- **Predicted signature.** Overbright, low-contrast world; not a smear
  per se. Ranked below 1–2 because it cannot stretch texels.
- **Discriminator.** STATELOG prints `texEnvMode` per unit at the first
  draw of every ladder phase; a non-MODULATE unit-0 mode in P-C is
  visible in the log without needing Nate's eyes.

### Suspect 4 — sky surface dominance (low)

- `RB_StageIteratorSky` (`rd-vanilla/tr_sky.cpp:798`) draws the outerbox
  single-textured via `DrawSkyBox` + cloud data through the generic
  iterator. The spawn view is indoors-ish Yavin with small drawsurf
  counts; a corrupted sky texture (as a Suspect-1 adjacency victim)
  could fill much of the frame. The ladder discriminates for free:
  sky is single-texture, so if P-A/P-B show a correct world but the
  *background* stays smeared in all phases, look at the skybox texture's
  allocation neighbours, not the multitexture path.

### Exonerated, for the record

- Lightmap *content* (§1): count/dims/format/order all verified in log
  + source. The layer does build lightmaps an unrequested 5-level mip
  chain (default min filter `GL_NEAREST_MIPMAP_LINEAR` at texture
  creation) before `Upload32` sets `GL_LINEAR` — generated by box
  downsampling the correct L0, so content-safe; noted only as context
  for Suspect 1's double-chain mechanics.
...[truncated 6155 chars]