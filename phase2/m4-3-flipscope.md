# JK M4-3 FLIP-SCOPE — complete scope audit of the M4-2 texture row flip

Lane: M4-3 FLIP-SCOPE. **Analysis only** — no code was edited, nothing
was built, Azahar was not run for this lane. All claims below are
code-reading claims with file/line evidence; hardware claims are
limited to what `phase2/hardware-verdict-m4-2.md` already proved.

**Question settled:** what exactly does the texture row flip added in
M4-2 cover — every upload path in the GL layer, every client texture
class built on those paths, and the consistency hazards between them.

**One-line answer:** the flip is a single choke point —
`uploadStagedLevel()` in `gl-layer/src/gl_texture.c` — and *every*
real upload path in the layer routes through it, so in an M4 build
every texture the layer actually uploads is flipped exactly once, in
both pixel formats, at every mip level, by every route (initial,
generated-mip, caller-mip, and TexSub re-upload). The only GL texture
entry points that do **not** flip are the ones that upload nothing at
all (the `CopyTex*` stubs, dropped by design). There is no
double-flip and no LOD-dependent flip in the code as written. The
remaining hazards are conditional/latent, listed in §4.

---

## 1. The flip implementation

### 1.1 Gate

| Fact | Evidence |
|---|---|
| Macro defaults to **0** | `gl-layer/src/jka_gl_internal.h:30-32` (`#ifndef JKA_GL_FLIP_UPLOAD_ROWS / #define … 0`) |
| Defined **only** by M4 builds | `phase2/build-m4-2.sh` and `phase2/build-m4-3.sh`: `make -C gl-layer … JKA_GL_EXTRA_CFLAGS=-DJKA_GL_FLIP_UPLOAD_ROWS=1`; `phase2/m4/Makefile:28-32` (`M4DEFS … -DJKA_GL_FLIP_UPLOAD_ROWS=1`) |
| Harness builds do not define it | e.g. `phase2/build-build16.sh`: plain `make -C gl-layer -j2` (no `JKA_GL_EXTRA_CFLAGS`); `gl-layer/Makefile` documents the variable as empty-by-default |
| Init log proves which binary has it | `gl-layer/src/gl_core.c:157-158` logs the flip line only `#if JKA_GL_FLIP_UPLOAD_ROWS` |

### 1.2 The helper

`uploadStagedLevel(JkaTex *t, int level, const unsigned char *src,
int w, int h)` — `gl-layer/src/gl_texture.c:476-513`.

- Flip block: `gl_texture.c:487-500`, compiled only
  `#if JKA_GL_FLIP_UPLOAD_ROWS`. Guarded by `h > 1 && bytes`.
  It mallocs a second buffer and copies rows in reverse order
  (`src + (h-1-y)*row` → `flipped + y*row`), where
  `row = w * t->bpp`. The source buffer is **never mutated**
  (`src` is `const`; the flipped copy is freed after staging,
  `gl_texture.c:505`).
- Flip happens **before** Morton swizzling: the (possibly flipped)
  `eff` buffer is what `swizzleLevel()` consumes
  (`gl_texture.c:501-504`), or is memcpy'd raw for sub-tile levels
  (`w < 8 || h < 8` — the flip still applies on that branch, because
  the flip block precedes the branch).
- The staged buffer is handed to the layer's **only**
  `C3D_TexLoadImage` call site (`gl_texture.c:507`). A tree-wide
  grep for `C3D_TexLoadImage` over `gl-layer/` and `m4/` returns no
  other call site — there is no direct-upload shortcut around the
  helper anywhere in the layer or the M4 host.
- Retained CPU copies and caller buffers stay in **caller order**
  (the design invariant, stated at `gl_texture.c:465-475` and in
  `jka_gl_internal.h:20-29`). Everything in §4 follows from whether
  each path honours that invariant — they all do.

---

## 2. Path × flip table (layer upload paths)

| # | Upload path | Route / evidence | M4 build (macro ON) | Harness build (macro OFF) |
|---|---|---|---|---|
| P1 | **TexImage2D level 0** → `texBuild`, non-mipmap | `jkaGLTexImage2D` level-0 branch `gl_texture.c:782-830` stores the converted+padded buffer as `t->cpuCopy` (caller order) and calls `texBuild(t, filterIsMipmap(t->minFilter))` at `:825`; `texBuild` loop calls `uploadStagedLevel` per level at `:639` | **Flipped once** | Not flipped |
| P2 | **TexImage2D level 0** → `texBuild`, **layer-generated mip chain** | `texBuild` `gl_texture.c:598-665`: level 0 from `cpuCopy`, each next level from `downsample()` (`:647`, box filter, `gl_texture.c:517-551`) applied to the *caller-order* previous level; every level staged via `uploadStagedLevel` (`:639`) | **Flipped once per level** — each level flipped independently from caller-order data; flipping commutes with the symmetric box downsample, so the chain is orientation-consistent | Not flipped (any level) |
| P3 | **TexImage2D level > 0** (caller-supplied mip, e.g. renderer's own `R_MipMap` chain) | `gl_texture.c:714-780`: converts caller pixels (`:728`), drops levels `> tex->maxLevel` (`:741-747`), otherwise `uploadStagedLevel(t, level, lin, …)` at `:768` | **Flipped once** — overwrites the P2-generated level with a flipped caller level; same orientation | Not flipped |
| P4 | **TexSubImage2D level 0** (M4-2 real impl) | `jkaGLTexSubImage2D` `gl_texture.c:915-976`: `convertPixels` (`:947`), merge into retained `cpuCopy` (`:958-962`), full-level-0 re-upload via `uploadStagedLevel(t, 0, t->cpuCopy, …)` at `:966` | **Flipped once** (the re-upload flips the whole merged level; see §4.2 for why the merge needs no coordinate transform) | Not flipped (merge + re-upload still happen; TexSub is real in both build families — only the flip differs) |
| P5 | **TexParameteri promotion** to a mip chain (min-filter change on an existing texture) | `texParamCommon` `gl_texture.c:862-867`: `texBuild(t, 1)` re-run from the retained caller-order `cpuCopy` → P2 route | **Flipped once per level** (a rebuild, not a re-flip of staged data — no double-flip) | Not flipped |
| P6 | TexImage2D level 0 with **NULL pixels** (allocate-only) | `gl_texture.c:784-789`: zeroed buffer → P1 route | Flipped, but identity (all-zero rows reverse to themselves) — orientation moot | Same, moot |
| P7 | **CopyTexImage2D / CopyTexSubImage2D** (framebuffer→texture) | `gl-layer/src/gl_stubs.c:87-105`: log-once stubs, upload **dropped and counted** | **No upload — flip N/A.** Any texture depending on these stays stale/empty regardless of the macro | Same (also dropped) |
| P8 | **Compressed / ETC1 uploads** | **Do not exist in the layer.** No `CompressedTexImage*` entry point exists (only the S3TC *constant defines* at `gl-layer/include/jka_gl.h:247-249`); `jkaGLTexImage2D` ignores `internalformat` (`gl_texture.c:706`, `(void)internalformat`) and `convertPixels` (`:351-420`) accepts only uncompressed format/type pairs, logging + rejecting anything else. The renderer never asks: the layer's extension string (`gl-layer/src/gl_core.c:100`) advertises no S3TC extension, so `glConfig.textureCompression` resolves to `TC_NONE` in `tr_init.cpp`'s capability check | **No bypass exists** — compressed-internal-format requests still arrive as `GL_RGBA`/`GL_UNSIGNED_BYTE` data and go through P1–P3 | Same |
| P9 | TexImage2D with target ≠ `GL_TEXTURE_2D` (e.g. the `GL_TEXTURE_RECTANGLE_ARB` glow/scene targets in `R_InitImages`) | `gl_texture.c:707`: `GL_INVALID_ENUM`, return | **No upload — flip N/A** | Same |

### 2.1 Format split (RGB565 vs RGBA8)

The flip is format-agnostic by construction: it reverses whole rows
of `w * t->bpp` bytes (`gl_texture.c:489`), where `t->bpp` is 4 for
RGBA8 and 2 for RGB565 (`convertPixels` outputs, `gl_texture.c:351-420`:
RGBA/RGB+UBYTE → RGBA8 with the PICA `[A,B,G,R]` texel order;
`GL_RGB`+`GL_UNSIGNED_SHORT_5_6_5` → RGB565 verbatim memcpy;
5551/4444 → expanded to RGBA8). Both formats therefore flip
identically. Note the 565 path is reachable in the layer but no
rd-vanilla caller found in this audit uploads 565 (all renderer
callers below pass `GL_RGBA`/`GL_UNSIGNED_BYTE`); the claim for 565
is a layer-level code claim, not a client-usage claim.

### 2.2 Generated mipmaps

There is **no** `glGenerateMipmap`-style entry point in the layer.
Mip chains come from exactly two sources, both covered above:
layer CPU generation inside `texBuild` (P2) and the renderer's own
`R_MipMap` chain uploaded level-by-level (P3). No third generator
exists to disagree with them.

---

## 3. Class × path scope table (client texture classes)

Renderer references are to the port's copy at
`phase2/m2/rd-vanilla/` (the tree both build families link).

| Class | Client route | Layer paths used | (a) M4 builds | (b) Harness builds | Witness status |
|---|---|---|---|---|---|
| **Static images — splash** | `R_Splash` (`tr_init.cpp:292`, called from `R_Init` at `:786`) → `R_FindImageFile("menu/splash", mipmap=qfalse, …)` → `R_CreateImage` (`tr_image.cpp:982`) → `Upload32` non-mip branch: single `qglTexImage2D(…, 0, …)` (`tr_image.cpp:698`) | P1 (+ P2 chain generated at creation because a fresh texture's default min filter in `texFind` is `GL_NEAREST_MIPMAP_LINEAR`, `gl_texture.c:118`; `Upload32` sets `GL_LINEAR` afterwards, so the chain is generated but unsampled) | **Upright** (flip ON) | Inverted (flip OFF) — same code state as M4-1 | **Hardware-proven for M4** (M4-2 photo, verdict §1; tex 2056 = splash downscaled to 256×256 by `Upload32`'s max-texture-size loop) |
| **Static images — menu art / shader images** (`WINDOW_STYLE_SHADER` items etc.) | `tr_shader.cpp` `R_FindImageFile` sites (`:1259`, `:1284`, `:1325`) → `R_CreateImage` → `Upload32`: non-mip single L0, or mipmapped L0 + caller chain (`tr_image.cpp:704` + `:727` loop) | P1, or P1+P2 then P3 overwriting levels | **Upright** (flip ON) | Inverted (flip OFF) | Not witnessed on screen in M4-2 — the art items don't reach the screen at all (separate defect, verdict §4). Orientation claim is **by construction** (same paths as the proven splash) |
| **Fonts / glyph atlases** | `RE_RegisterFont` → `CFontInfo` ctor `RE_RegisterShaderNoMip(m_sFontName)` (`code/rd-common/tr_font.cpp:1072`) → shader path above → `R_FindImageFile(…, mipRawImage=qfalse …)` (`tr_shader.cpp:3502`) → `Upload32` non-mip | P1 | **Upright** (flip ON) | Inverted (flip OFF) | By construction. (The M4-2 text-as-slabs defect is an alpha/TEV-path problem per verdict §5, explicitly not an orientation or upload problem; glyph *inversion* in the M4-1 photo was this flip's absence) |
| **RoQ cinematic — shader `videoMap` route** (the menu background video, `video/ja01`) | `R_BindAnimatedImage` (`tr_shade.cpp:228-236`): `CIN_RunCinematic` + `CIN_UploadCinematic(handle)` (`cl_cin.cpp:2121`) → `re.UploadCinematic` → `RE_UploadCinematic` (`tr_draw.cpp:143-166`) on `tr.scratchImage[client]` | First frame / size change: `qglTexImage2D` L0 (`tr_draw.cpp:151`) → P1. Every later dirty frame, same size: `qglTexSubImage2D(…, 0, 0, 0, cols, rows, GL_RGBA, UBYTE, …)` (`tr_draw.cpp:161`) → P4. In the menu case the frame is resampled to 256×256 first (`cl_cin.cpp:2146`), so the TexSub is a **full-frame, full-size, offset-(0,0)** update | **Upright** (flip ON, both routes — see §5) | Inverted (flip OFF) | TexSub *liveness* hardware-proven in M4-2 (`texSubApplied=5040, dropped=0`, verdict §2); on-screen orientation **not witnessed** (window doesn't draw, verdict §4) — verdict in §5 is code-only |
| **RoQ cinematic — fullscreen `DrawStretchRaw` route** (intro/FMV playback) | `CIN_DrawCinematic` (`cl_cin.cpp:1749`) → `re.DrawStretchRaw` → `RE_StretchRaw` (`tr_draw.cpp:46-141`) on the same `scratchImage` | Identical split: `qglTexImage2D` L0 on size change (`tr_draw.cpp:80`) → P1; `qglTexSubImage2D` full-frame otherwise (`tr_draw.cpp:109`) → P4. The draw quad itself uses unmodified texcoords (`tr_draw.cpp:126-139`) | **Upright** (flip ON) | Inverted (flip OFF) | By construction; not yet exercised on hardware in either family as far as this audit's records show |
| **Lightmaps** | `R_LoadLightMaps` (`tr_bsp.cpp:198+`): `R_CreateImage("$<map>/lightmapN", …, mipmap=qfalse, allowTC=r_ext_compressed_lightmaps, GL_CLAMP)` (`tr_bsp.cpp:271-276`) → `Upload32` non-mip single L0. The `$` prefix only sets `isLightmap` for internal-format choice inside `Upload32`; the data still arrives as `GL_RGBA`/UBYTE (and per P8 the layer ignores the internal format anyway) | P1 | **Upright** (flip ON) — *if a lightmap were ever uploaded by an M4 build* | Inverted (flip OFF) | Harness-only in practice: no M4 build loads a world. The harness orientation is exactly the pre-flip state; whether the world sampler path inverts the same way the menu path does is **not settled by the M4-2 photo** (verdict §1, open item 3) — code scope only: harness lightmaps are unflipped |
| **World / model / sky textures** (mipmapped shader images) | `R_FindImageFile(…, mipmap=qtrue, …)` → `Upload32` mip branch: L0 (`tr_image.cpp:704`), then renderer `R_MipMap` chain `qglTexImage2D(…, miplevel, …)` down to 1×1 (`tr_image.cpp:710-732`) | P1+P2 (layer chain generated first), then P3 (caller levels ≤ `maxLevel` overwrite; levels above the 8×8-tile floor chain are dropped by the layer, `gl_texture.c:741-747`, and are unreachable because `maxLevel` caps sampling) | **Upright at every sampled LOD** (flip ON) — *hypothetical for M4; no M4 build loads a world* | Inverted at every sampled LOD (flip OFF) | By construction both ways; harness world orientation on hardware remains the open harness question, not settled by M4-2 |
| **Renderer-internal images** (`*white`, `*default`, `*identityLight`, `*dlight`, `*fog`, `*scratchN` initial content, dissolve images) | `R_CreateImage` sites (`tr_image.cpp:1141-1390`, `tr_draw.cpp:878-894`) → `Upload32` | P1 (+P2/P3 for `*default`, the one `mipmap=qtrue` internal) | Flipped (ON) — orientation moot for the solid/radial ones; `*scratchN` initial content is immediately replaced by the cinematic routes above | Not flipped (OFF), equally moot | By construction |
| **Framebuffer-capture textures** (dynamic glow / scene rectangle targets, shadow capture) | `qglCopyTexImage2D` / `qglCopyTexSubImage2D` (`tr_backend.cpp`, `tr_shadows.cpp:585`) and RECTANGLE `TexImage2D` (`tr_image.cpp:1338-1364`) | P7 / P9 — **dropped** | **Nothing uploaded** — flip scope does not extend here because there is no upload to scope | Same | By construction (stub logs) |

---

## 4. Consistency hazards

### H1 — LOD flip (level 0 flipped, mips not, or vice versa): **NOT PRESENT**

Every level of every chain passes through the same helper exactly
once, from caller-order data:

- Layer-generated chains (P2): `downsample()` reads the
  *caller-order* previous level (`gl_texture.c:639-656`); the flip
  is applied per level at staging, never to the downsample input.
  A flipped level is never downsampled, and an unflipped level is
  never staged when the macro is on.
- Caller chains (P3): `Upload32` uploads L0 first — which triggers
  a full P2 generated chain — then overwrites each allocated level
  with the caller's own level, also flipped (P3). Intermediate
  states are never drawn (uploads happen at registration, before
  the texture is bound for a frame), and the final state is
  uniformly flipped. Levels the layer drops (`> maxLevel`) cannot
  be sampled, so their absence cannot create an LOD seam.
- Promotion rebuilds (P5) regenerate the whole chain from the
  caller-order `cpuCopy` in one `texBuild` call — no mixed state.

Sampling therefore cannot flip with LOD in either build family
(in M4: flipped at all LODs; in harness: unflipped at all LODs).

### H2 — TexSub merge coordinates vs the flip: **CORRECT BY CONSTRUCTION**

The dangerous design would be flipping the *incoming rect* and then
merging it into an already-flipped retained copy (which would need
a `y' = H − yoffset − height` transform and would double-flip the
background). The implementation does the opposite, and it is the
correct composition:

1. `cpuCopy` is retained in **caller order** (never flipped).
2. The merge (`gl_texture.c:958-962`) copies the converted rect to
   `(yoffset + y) * t->w + xoffset` — plain caller coordinates
   against a caller-order buffer, using the padded POT stride
   `t->w`. No coordinate transform is needed *or* present, and
   none is missing.
3. The flip is applied once, afterwards, to the **whole merged
   level** by the re-upload (`gl_texture.c:966`).

Consequences, all verified in the code: a partial rect lands at the
vertically mirrored position that is consistent with the rest of
the flipped image (i.e. exactly where the same pixels would land
had they arrived via a full TexImage); repeated per-frame updates
are idempotent — each frame re-derives the staged image from the
caller-order copy, so the flip cannot accumulate or double-flip
across frames; a TexSub on a texture whose L0 arrived via TexImage
(P1) composes seamlessly, because both routes flip the same
caller-order representation exactly once.

The cinematic is the *easiest* case of this: its updates are
full-frame at offset (0,0) with size equal to the texture
(`tr_draw.cpp:109/161`), so even a hypothetical merge-coordinate
bug would have nowhere to hide — the merge degenerates to a full
overwrite.

### H3 — TexSub on a mipmapped texture leaves stale mips: **LATENT, NOT LIVE**

`jkaGLTexSubImage2D` re-uploads **level 0 only**
(`gl_texture.c:966`); generated/caller mip levels are not refreshed.
If a texture with a mipmap min-filter were TexSub-updated and then
sampled at LOD > 0, it would show the *pre-update frame* at that
LOD (stale content — same orientation, wrong frame; not an
orientation hazard). It is not live for the only TexSub caller
class: both cinematic routes force `GL_TEXTURE_MIN_FILTER =
GL_LINEAR` immediately after their TexImage (`tr_draw.cpp:84-87`
and `:154-157`), so the scratch texture is non-mipmapped whenever
TexSub runs. It would also self-heal if the filter were later
changed to a mipmap filter, because that triggers the P5 promotion
rebuild from the current `cpuCopy`. Recorded so a future TexSub
caller with a mipmap filter doesn't rediscover it.

### H4 — Flip allocation failure is a silent per-level fallback: **REAL, LOW-PROBABILITY**

In `uploadStagedLevel` (`gl_texture.c:490-499`), if the `flipped`
buffer's malloc fails, `eff` silently stays pointing at the
unflipped source and the level uploads **unflipped, with no log
line and no error**. Because the allocation is per-level and
per-upload, a memory-pressure moment could in principle flip some
levels/uploads and not others — the one place in the code where a
mixed-orientation state (including an LOD flip, H1's shape) can
actually arise. Probability is low (a ≤ 256×256×4 = 256 KiB staging
allocation in a layer that already stages every level through an
equally sized `stage` buffer whose failure *is* fatal-logged at
`:483`), but the failure is invisible when it happens. This is a
finding for a future build to fix (log + drop, or pre-allocate),
not a claim that it has occurred — no evidence in any log read for
this audit shows it occurring.

### H5 — Textures created "before the flip existed": **NOT APPLICABLE, with one nuance**

The flip is compile-time, not a runtime toggle: there is no frame
in an M4 binary in which an upload can precede the flip staging.
The splash specifically is **not** a special path — `R_Splash`
runs at `R_Init` (`tr_init.cpp:786`), after GL layer init, and its
image goes through the ordinary P1 route, which is precisely why
the M4-2 photo could prove the flip at all. Nuance worth recording:
a texture's *first* `texBuild` is decided by the min-filter value
at TexImage time; for freshly created textures that is the layer
default `GL_NEAREST_MIPMAP_LINEAR` (`gl_texture.c:118`), so even
"non-mipmapped" images (splash, fonts, lightmaps) are initially
built **with** a generated mip chain, flipped per H1, before
`Upload32` sets `GL_LINEAR`. No path dependence results — but any
future per-path flip experiment must expect `texBuild`'s
`wantMips` to be 1 for almost every first upload.

### H6 — NPOT padding edge rows swap ends under the flip: **COSMETIC, PRE-EXISTING SHAPE**

`padToPow2` (`gl_texture.c:422-443`) edge-replicates into the padded
rows/columns *before* the buffer becomes `cpuCopy`, so the flip
moves the replicated bottom-edge padding to the top of the staged
image. Texcoords in this layer address the padded image, and
callers that sample strictly inside the source rect are unaffected;
only a caller sampling into the padding band would see the other
edge's colour. The splash is unaffected (it reaches the layer
already POT at 256×256 after `Upload32`'s clamp loop). Noted for
completeness; no known caller samples the padding band.

### H7 — Double-flip: **NONE FOUND**

Exhaustively: the flip exists at exactly one site
(`gl_texture.c:487-500`); its input is always a caller-order buffer
(caller's converted pixels, the caller-order `cpuCopy`, or a
caller-order downsample of it); its output goes only to the staging
buffer and is freed. No path feeds staged/flipped data back into
any upload input. Re-uploads (TexSub, promotion, re-`texBuild`)
always start from caller-order data and flip exactly once.

---

## 5. The videologo question — verdict

**The cinematic WILL be upright when the art-absence defect is
fixed. It needs no fix of its own.** Code-only verdict (the window
has never been witnessed on screen — verdict §4/§1), resting on:

1. Both cinematic upload routes (shader `videoMap` via
   `RE_UploadCinematic`, fullscreen via `RE_StretchRaw`) use the
   same two layer calls on the same scratch texture: TexImage2D L0
   (P1, flipped) for the first/resized frame and TexSubImage2D
   full-frame (P4, flipped via the §H2 composition) for every
   subsequent frame. There is no cinematic-private upload path.
2. The first frame and all later frames therefore agree in
   orientation — the video cannot start upright and flip when
   streaming starts, or vice versa.
3. The draw side introduces no compensating inversion to unravel:
   `RE_StretchRaw`'s quad texcoords (`tr_draw.cpp:126-139`) are the
   stock half-texel-inset [0,1]² mapping, identical in form to the
   splash's `R_Splash` quad — the very draw whose upright result
   the M4-2 photo proved. The menu's `background_video` item draws
   the videoMap shader through the ordinary shader/stage path
   (`R_BindAnimatedImage` only *uploads*; binding/drawing is the
   normal stage machinery).
4. TexSub liveness is already hardware-proven
   (`texSubApplied=5040, dropped=0`), so the only missing witness
   is the window's pixels reaching the screen — which is the
   art-absence defect's territory (`WINDOW_STYLE_SHADER` items not
   drawing), not the upload path's.

Caveat, stated plainly: if the art-absence fix turns out to involve
the *draw* path for shader items (e.g. a texcoord or TEV change),
that change — not the flip — would own any resulting orientation
surprise, and the M4-4 test in §6 is designed to catch it
independently of the menu.

---

## 6. M4-4 decisive scope test — design (specification only, not implemented)

Goal: one hardware photo of the top screen that simultaneously
proves or refutes the flip for **every** upload path, readable at a
glance, independent of the menu/art defects (so it must not depend
on menu art, fonts rendering correctly, or the cinematic window).

### 6.1 The pattern

One canonical **caller-order** pattern, generated in code (no asset
files), 64×64 RGBA — call it **PAT-F**:

- White background.
- A bold black letter **F** occupying the centre (asymmetric under
  both vertical and horizontal flips; a vertical flip is instantly
  distinguishable from a horizontal one and from 180° rotation).
- **Red** 12×12 square in the **top-left** corner (caller order).
- **Blue** full-width strip, 8 px tall, along the **bottom** edge.
- **Green** 8-px-wide strip along the **right** edge.
- A single black 4×4 dot at caller coordinates (48, 8) (upper-right
  quadrant, off-centre both axes).

Reading rule for the photo: in an M4 (flip-ON) build every cell
must show PAT-F **as generated** (red top-left, blue bottom, F
upright). In a flip-OFF build every cell shows it vertically
mirrored (red bottom-left, blue top, F upside-down). Any cell that
disagrees with its row-mates convicts its path specifically.

Variants derived from PAT-F:

- **PAT-G**: PAT-F with the F replaced by **G** and the corner
  square moved to caller **bottom-right**, yellow. Used as the
  TexSub payload so a sub-updated texture is distinguishable from
  its base.
- **PAT-565**: PAT-F encoded as `GL_RGB` / `GL_UNSIGNED_SHORT_5_6_5`
  (colours quantised to 565; shapes unchanged).
- **Mip level paints**: solid colours with a painted digit-shape —
  L0 = PAT-F, L1 = red field with white "1"-bar on the caller's
  top half, L2 = green field with white "2"-bar on the caller's
  left half, L3 = blue field. (Caller-chain test: bar position, not
  just colour, betrays a per-level flip miss.)

### 6.2 The cells (one screen, 2 rows × 4 columns of 96×96 quads on the 400×240 top screen, drawn as immediate 2D quads with [0,1]² texcoords through the layer's normal submit path)

| Cell | Construction (all via direct `jkaGL*` calls in the test hook) | Path convicted if wrong |
|---|---|---|
| A1 | `TexImage2D` L0 PAT-F, min/mag `GL_LINEAR` (non-mip) | P1 — the splash/font route |
| A2 | `TexImage2D` L0 PAT-F, then `TexSubImage2D` **full-frame** PAT-G (same size, offset 0,0) — must show PAT-G | P4 full-frame — the cinematic's exact per-frame route |
| A3 | `TexImage2D` L0 PAT-F, then `TexSubImage2D` **partial**: 32×32 PAT-G centre-crop at offset (16,16) — must show PAT-F with the G-patch at the *mirrored-consistent* position: patch's red-corner equivalent (PAT-G's yellow corner, caller bottom-right of the patch) appearing at the patch rect's **bottom-right as displayed** if the whole image reads upright. Concretely: the composite must look exactly like PAT-F and PAT-G composited in caller order and then presented upright — any vertical offset error or patch-internal inversion shows immediately against the F's stem | P4 partial merge (H2) — the one cell that can convict the merge-coordinate composition |
| A4 | `TexImage2D` L0 PAT-565 (`GL_RGB`+565) | P1 × RGB565 format split (§2.1) |
| B1 | `TexImage2D` L0 PAT-F with mipmap min filter; layer generates the chain (set `GL_TEXTURE_MIN_FILTER=GL_LINEAR_MIPMAP_LINEAR` **before** TexImage). Drawn **large** (this cell, 96×96 from 64×64 ≈ LOD 0) | P2 at LOD 0 |
| B2 | **Same texture as B1**, drawn **small** (24×24 quad in the cell corner, forcing LOD ≥ 2) — the F must remain upright and legible as an F, not mirror-F | P2 at LOD > 0 — the H1 LOD-flip cell (with B1) |
| B3 | Caller chain: `TexImage2D` L0 PAT-F (mipmap filter set first), then caller `TexImage2D` levels 1–3 with the mip paints; drawn small (24×24) so L2/L3 dominate — must show the expected level's colour **and** its bar on the correct side | P3 — renderer world-texture route |
| B4 | Promotion: `TexImage2D` L0 PAT-F with `GL_LINEAR` min filter, draw once (discard), then `TexParameteri` min filter → `GL_LINEAR_MIPMAP_LINEAR` (triggers P5 rebuild), drawn small — F upright at LOD > 0 | P5 promotion rebuild |

Plus one **control cell** (top-left corner, outside the grid): a
quad with **no texture** (solid vertex-colour magenta) — proves the
photo's own orientation/geometry isn't the thing flipping (a
photo-of-screen can itself be ambiguous; the magenta control plus
the bottom-screen text in the same photo anchors it).

### 6.3 Where the hook lives (specification)

- A single function in the **M4 host's platform code**
  (`phase2/m4/platform3ds/client_boot.cpp`, alongside the existing
  MENU-REACHED probes), e.g. `M4_FlipScopeTest_Draw()`, called once
  per frame *instead of* the normal present for a bounded window
  (e.g. frames 30–300 after boot, or latched on until START) so
  Nate's single photo run captures it without menu interaction.
  It must use only public layer entry points (`jkaGLGenTextures` /
  `jkaGLBindTexture` / `jkaGLTexImage2D` / `jkaGLTexSubImage2D` /
  `jkaGLTexParameteri` + the layer's 2D quad submit path), create
  its textures **once** (first call), and log one line per cell
  with the GL texture name so the log and photo can be correlated.
- Gated by the M4-4 build tag only (same pattern as the M4-2/M4-3
  probes); the gl-layer itself is **not** modified for the test —
  that is the point: the test convicts the layer as shipped.
- Photo protocol for Nate (one run, ~10 seconds): boot M4-4, wait
  for the test grid, photograph the top screen. No menu navigation,
  no world load. Optionally a second photo of the same build with
  the macro OFF (an M4-4-control build differing *only* in
  `JKA_GL_EXTRA_CFLAGS`) — the two photos together make the verdict
  self-evident: every cell must mirror-flip between them, and any
  cell that doesn't (or flips differently) names its path.

### 6.4 What the test does *not* prove

Harness world orientation in-game (needs a world load; the grid
proves the *layer* paths the world uses, which is the scope
question — the remaining harness unknown is whether the world
*sampler/present* path inverts like the menu path, and that stays
a harness photo question); H4's malloc-failure fallback (not
forceable from a photo test); the CopyTex capture paths (P7 —
nothing to photograph until those stubs are implemented).

---

## 7. Scope verdict (summary table)

| Texture class | M4 builds | Harness builds |
|---|---|---|
| Splash / static menu art / fonts | **Flipped once — upright** (splash hardware-proven; rest by construction, same paths) | Unflipped — inverted (pre-flip state) |
| RoQ cinematic (both routes) | **Flipped once — will be upright** (§5; liveness proven, orientation by construction) | Unflipped — inverted |
| Lightmaps | Flipped once — upright (by construction; no M4 world load exists) | Unflipped — inverted (by construction; hardware orientation still the open harness question) |
| World textures (all LODs) | Flipped once at every LOD — upright (by construction) | Unflipped at every LOD |
| Framebuffer-capture textures | **Not covered — no upload exists** (CopyTex stubs drop) | Same |

Hazards: **no LOD flip, no double-flip, no TexSub merge-coordinate
bug in the code as written.** One real latent defect (H4: silent
unflipped fallback on flip-buffer malloc failure, per level, no
log) and one latent staleness note (H3: TexSub refreshes L0 only —
not live for the cinematic, whose filter is non-mipmap).
