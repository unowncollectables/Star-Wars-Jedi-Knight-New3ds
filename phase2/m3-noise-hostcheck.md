# M3 Noise Hostcheck — Lane A: is the uploaded texture content wrong?

Host-side, independent verification of the GL layer's texture upload
path (`phase2/gl-layer/src/gl_texture.c`), against real academy5 world
textures. Harness + sampler + raw data live in
`phase2/scratch/noise-hostcheck/` (`noise_hostcheck.c`, `sampler.py`,
`sampler-out.txt`). No layer/renderer/build files were modified.

## Bottom line

**Upload content path: CULPRIT PROVEN — but only in one specific way.**

- The **spatial layout is PROVEN GOOD**: Morton swizzle, 8×8 tile order,
  and the level-0/level-1 content are bit-exact. There is no spatial
  scrambling, no block permutation, no lost/duplicated texels.
- The **per-texel byte order is PROVEN WRONG for the GPU**: the layer
  hands `C3D_TexLoadImage` texels as bytes `[R, G, B, A]`, but PICA200
  `GPU_RGBA8` texels are bytes `[A, B, G, R]` (Azahar/Citra
  `Color::DecodeRGBA8`: `{bytes[3], bytes[2], bytes[1], bytes[0]}`).
  Under the spec decode, **0.0% of texels match on every texture
  tested**, and the GPU-visible image is exactly the source with every
  texel byte-reversed: **R_out = 255 (the stored alpha), G_out = B_in,
  B_out = G_in, A_out = R_in** — proven at 100.0% (see table).
- So "the uploaded bytes are wrong" is **not killed — it is confirmed,
  in byte order only**. This directly overturns `m3-redsmear-audit.md`
  §1's "RGBA channel order exonerated" (that exoneration assumed GL
  byte order = PICA byte order and rested on Build 9's eyes; see
  caveat below).

## Textures tested (why these)

Parsed `maps/academy5.bsp` (assets0.pk3, RBSP v1): its shader lump
names only 9 textures; the three non-system world diffuses are
`textures/yavin/temple_basicwall3`, `textures/yavin/metalstockworn`,
`textures/yavin/door_met02`. None has a shader-script block in
assets1.pk3, so each shader name resolves to the same-named image
file — these are the actual diffuse files the BSP surfaces sample.
All live in assets1.pk3, all JPEG (RGB, no alpha → A = 255 after
conversion):

| texture | pk3 path | dims | format |
|---|---|---|---|
| temple_basicwall3 | textures/yavin/temple_basicwall3.jpg | 1024×1024 | JPEG RGB |
| metalstockworn | textures/yavin/metalstockworn.jpg | 512×512 | JPEG RGB |
| door_met02 | textures/yavin/door_met02.jpg | 512×512 | JPEG RGB |
| brock1 | textures/yavin/brock1.jpg | 256×256 | JPEG RGB |

brock1 (also Yavin, assets1.pk3) was added solely because §5 of the
assignment needs a 256×256 texture; the three BSP textures are
1024/512/512.

Method: PIL (Pillow 10.2.0) decoded each JPEG to RGBA. A C harness
containing `convertPixels` + `mortonIndex` + `swizzleLevel` +
`downsample` copied **verbatim** from gl_texture.c (machine-extracted;
verified byte-identical to the source functions) produced the staged
level-0 buffer exactly as `texBuild` hands it to `C3D_TexLoadImage`,
fed with GL_RGBA/GL_UNSIGNED_BYTE as rd-vanilla's `Upload32` does.

## Independent sampler (no shared code with the layer)

`sampler.py` implements the PICA200 layout from spec, from sources
fetched 2026-12-04:

- **Morton within tile**: Azahar/Citra `video_core/utils.h`
  `MortonInterleave` bit trick, cross-checked against the 8×8 tile
  table printed in that same file. Azahar's formula, the layer's
  `mortonIndex` formula, and the printed table **agree on all 64
  texels** — the layer's Morton is spec-correct.
- **Tiles**: 8×8, row-major (tile (tx,ty) at texel index
  `(ty·tilesPerRow + tx)·64`) — 3dbrew GPU/Textures layout.
- **Texel decode**: Azahar/Citra `common/color.h` `DecodeRGBA8` —
  memory bytes are `[A, B, G, R]`.
- **Flip variant**: tex3ds is known to flip images vertically while
  tiling (tiled row 0 is sampled at v = 1); tested as variant D/B.

Four reconstructions of the staged buffer were compared texel-by-texel
against the PIL-decoded source:

| variant | temple 1024 | metal 512 | door 512 | brock1 256 |
|---|---|---|---|---|
| A — as-written layout, bytes as R,G,B,A | **100.0%** | **100.0%** | **100.0%** | **100.0%** |
| B — flipped layout, bytes as R,G,B,A | 0.12% | 0.14% | 0.40% | 0.44% |
| C — as-written layout, spec decode [A,B,G,R] | **0.0%** | **0.0%** | **0.0%** | **0.0%** |
| D — flipped layout, spec decode [A,B,G,R] | 0.0% | 0.0% | 0.0% | 0.0% |
| spec decode output == byte-reversed source | **100.0%** | **100.0%** | **100.0%** | **100.0%** |

Supporting checks, all textures: `convertPixels` output vs PIL decode
= 100.0%; staged buffer is a **pure permutation** of the linear texels
(texel multiset identical — nothing lost, duplicated, or invented).

### Mismatch characterisation (metalstockworn, spec decode C)

Per-8×8-tile mismatch count: **min = max = mean = 64/64, all 4096
tiles fully mismatched** — a perfectly uniform field, not a block
permutation, not per-tile scrambling. Per-channel agreement under the
spec decode: R 0.0% (R_out is the constant 255 from stored alpha),
A 0.0% (A_out = R_in), G and B agree only where G_in ≈ B_in
(0.12–13.44% across textures — the G/B swap signature). The defect is
a **per-texel byte reversal and nothing else**: position of every
texel is exactly right; the four bytes inside every texel are in the
wrong order for `GPU_RGBA8`.

Consequences worth noting: lightmaps go through the same
`convertPixels` GL_RGBA branch, so on GPU a lightmap texel reads
(255, B_lm, G_lm) — red pinned at full — which fits Build 11's
red-dominant smear; and A_out = R_in injects the diffuse's red
channel as per-texel alpha wherever a TEV stage or blend touches
alpha, a plausible speckle/static contributor. Byte reversal alone
predicts *false colour*, not spatial static — if Nate's photos show
true positional static beyond false colour, a second defect coexists
(see remaining suspects).

### The vertical-flip question

Neither flip variant matches, and with byte order already wrong, exact
match cannot isolate orientation (both byte-corrected orientations
were checked: the layer's buffer is the *unflipped* one, by
construction — variant A = 100%). Whether the GPU/UV convention in
this layer additionally needs the tex3ds flip is **not decided by
this check**; a flip error is orientation-only (upside-down image)
and cannot produce noise or colour corruption, so it is ranked last
below.

## Mip check (brock1, 256×256 → 128×128)

- Layer's generated level-1 (`downsample` of L0) vs an independent
  box filter of the decoded source: **100.0% exact, max channel
  delta 0**. The layer's mip generation is correct.
- Renderer comparison (`rd-vanilla/tr_image.cpp` `R_MipMap`):
  with the default `r_simpleMipMaps = 1` (tr_init.cpp:1595), the
  renderer's own chain uses its simple 2×2 box filter
  `(a+b+c+d)>>2` — **identical to the layer's level-1, 100.0% exact**.
  Only if `r_simpleMipMaps` were 0 would `R_MipMap2`'s 4×4 tent
  filter (weights 1,2,2,1/…/36) apply; against that, the layer's
  level-1 is 7.45% exact with max channel delta 37. **That mismatch
  is expected, is not the default path, and is NOT a bug** — it is
  two legitimate filters differing, and in any case the renderer's
  in-chain caller levels overwrite the layer's generated ones at
  upload (Build 12 state).

## Caveat: Build 9

Build 9's synthetic single-texture scenes were reported correct
through this same layer, which is hard to square with R_out = 255 on
every texel — a saturated-colour RGBA8 test texture should have shown
it. Possibilities: Build 9's textures were grey/white or RGB565-path,
or "correct" was judged on geometry/layout rather than colour. This
host result is spec-anchored and reproducible (`sampler.py`), but the
Build 9 discrepancy should be understood before the fix ships.
One escape hatch is closed: the project's own toolchain source
(`~/workspace/toolchain/src/citro3d/source/texture.c:112`) shows
`C3D_TexLoadImage` is a verbatim `memcpy` / `C3D_SyncTextureCopy` —
no byte conversion on upload — and the tex3ds importer
(`tex3ds.c`) likewise copies pre-converted .t3x data unchanged. So
if Build 9 genuinely displayed correct colours from an RGBA8 texture
with R ≠ 255 content, the difference must be in what Build 9 actually
uploaded/displayed, not in the transfer path; a hardware A/B (same
texture, bytes as-is vs reversed) would settle it definitively.

## Verdict and remaining suspects

**"Uploaded bytes are wrong" — PROVEN, narrowed to texel byte order.**
The fix direction (coordinator's call, not applied here): reverse
each 4-byte texel to [A, B, G, R] in the RGBA8 conversion path
(lightmaps included; the RGB565 path is unaffected — PICA RGB565 bit
layout matches GL 565, per the layer's comment and Azahar's
DecodeRGB565). Every mip level, layer-generated and caller-uploaded
alike, passes through `convertPixels`, so one fix covers the chain.

If false colour persists after that fix, remaining GPU-side suspects,
ranked by what this evidence says:

1. **TEV texcoord selection (tc0/tc1 exchange at the GPU attribute
   fetch)** — m3-redsmear-audit Suspect 2. Untested by this lane
   (host content check cannot see it); it is the best remaining
   explanation for any *spatial* smear/static, since content
   positions are now proven right.
2. **TEV stage config / inherited unit-0 texenv mode** — audit
   Suspect 3; would wash/shift colour, not scramble positions.
3. **Wrap/filter config** — no evidence implicates it: dims, POT,
   levels and filter mapping were all consistent in the Build 12
   log, and host content at L0/L1 is exact. Ranked last.
4. **Vertical flip (tex3ds convention)** — undecided here,
   orientation-only if wrong; cannot explain noise.
