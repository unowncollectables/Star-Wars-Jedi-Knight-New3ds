# JK M5 rung 3 — ETC1 texture compression (candidate, gate-passed, NOT shipped)

Status: implemented in the candidate tree `phase2/m5r3/`, Azahar
gate PASS (below). No test CIA was packaged for Nate; the gate
CIA (`m5r3/builds/jka3ds-M5B3G.cia`, BUILD_TAG M5B3G, version
8.0.0) exists only because the gate installs through Azahar's
CIA route. Push paths staged at `~/workspace/repo-push/jk-m5-rung3.paths`,
not pushed. The morning report decides what ships.

## 1. Why: the rung-2 arithmetic

Rung 2's COMMIT probe closed every other door: the declared
heaps already commit 185,266,176 B (176.7 of the 178 MiB grant,
1.3 MiB headroom), the heap re-split is proven impossible, and
the demand-side purge was tried, measured (127 failures) and
reverted. The ~100 `C3D_TexInitMipmap` failures on the academy5
load could only close by shrinking texture demand itself.

## 2. Census (measured, M5B2 gate log — scratch/m5b2/gate1a-final-log.txt)

- 384 successful builds, all RGBA8; cumulative chain bytes
  62,214,912 B = **59.33 MiB**. 100 failures = 15,250,744 B =
  **14.54 MiB** of would-be RGBA8 chains. Total cumulative
  demand **73.88 MiB**.
- Failures all land inside LoadWorld (first tex 2215, last tex
  2328): 6× 512×512, 63× 128×128, 2× 256×256, 11× 64×64,
  8× 32×32, and ten assorted rectangles.
- Of the successful builds, 368 were mipmapped (59.33 MiB of
  chains); only 16 were single-level. Simultaneous LoadWorld
  demand ≈ 59.4 MiB against a usable linear span of ≈ 44.87 MiB
  (48 MiB heap − 3.13 MiB of command/vertex/index buffers),
  with the 26.95 MiB menu set resident through the load.
- Alpha census over Nate's pk3s (all 5,875 images, weighted by
  level-0 RGBA bytes): no-alpha 86.0%, alpha-channel-but-opaque
  0.5%, binary-alpha 1.3%, graded-alpha 12.1%. Real-alpha
  fraction ≈ 13.5% → the modelled ETC total for the mipmapped
  set was ≈ 8.4 MiB (ETC1 ÷8, ETC1A4 ÷4), against 59.33 MiB.

## 3. What shipped in the candidate

Two changes, both confined to the GL layer
(`m5r3/gl-layer/src/gl_texture.c`, `src/etc1_codec.{c,h}`,
`Makefile`), both on upload paths only.

### 3a. Deferred build

`texBuild` used to run at the level-0 `TexImage2D` call, where
the layer cannot know intent: rd-vanilla's `Upload32` uploads
the image and its chain FIRST and states the min filter
AFTERWARDS, so every NoMip image (fonts, lightmaps, 2D art) was
built as a full mip chain and merely clamped at bind (M4-7).
The build now waits for the first disambiguating event and
builds exactly once:

1. a level>0 `TexImage2D` arrives → mipmapped intent;
2. a `MIN_FILTER` TexParameter arrives → the stated intent
   (this is Upload32's own post-upload statement);
3. the pending texture is bound → intent from its recorded
   min filter;
4. a `TexSubImage2D` arrives → dynamic texture: build
   single-level uncompressed.

This is **not** the convicted M4-4 demote pattern: nothing is
uploaded before the decision, no built texture is ever
destroyed or re-uploaded in response to a filter parameter,
and post-build filter changes remain pure sampler state (the
M4-7 clamp is untouched and still governs them — the gate log
shows its line for tex 2083 now reading `allocLevels=1`,
because the font is built single-level by intent instead of
6-level-and-clamped).

Side effect, measured at the gate: of the 468 mip-chain builds
the old code attempted, only 217 carried mipmapped intent. The
other ~251 chains were pure waste the deferral recovers before
ETC even enters the picture.

### 3b. ETC1 storage for mipmapped RGBA8 textures

- New shared codec `src/etc1_codec.c`: encoder + spec decoder,
  compiled into the layer and into the host verification tool
  unchanged, so the bytes the host measures are the bytes the
  device uploads. Layout conventions are the Jak programme's
  hardware-proven ones (TEXTURE-SPEC.md): 8×8-pixel tiles of
  2×2 blocks, Morton order within a tile, standard Khronos
  8-byte blocks; ETC1A4 = 8 B alpha plane (column-major
  sequence, low nibble first, nibble×17 decode) + 8 B colour.
- Encoder design mirrors the Jak converter's (both flips ×
  {differential 5-5-5, individual 4-4-4} × all 8 modifier
  tables, per-pixel best modifier), reimplemented in integer
  math with span-guided table order and early-out evaluation.
- **Alpha policy** (decided per texture at build, from the
  retained level-0 copy): every texel alpha = 255 → `GPU_ETC1`
  (chain ÷8); any real alpha → `GPU_ETC1A4` (chain ÷4). No
  texture falls back to RGBA8 for alpha reasons.
- **Quality escape**: level 0's round-trip RMSE (encoder SSE —
  proven equal to decode SSE by the host cross-check) above
  **10.0** deletes the ETC object and runs the uncompressed
  RGBA8 build instead. Gate: 5 escapes of 217 mip-intent
  textures (2.3%), all small/borderline (RMSE 10.04–15.89).
- Caller-supplied mip levels (the renderer's authored
  `R_MipMap` chain) are encoded on arrival and overwrite the
  layer-generated levels, exactly as the uncompressed path has
  always behaved — 678 encoded caller-level uploads at the
  gate, zero dropped.
- `jkaTexReassert` is now format-aware: it writes the build
  record's `gpuFmt`/`gpuSize0` instead of recomputing from
  `bpp` (the old formula overstated an ETC1 level 0 8×, and
  citro3d's level addressing walks `tex->size`).
- Sampler state is untouched: wrap/filter application, the
  M4-7 maxLevel clamp, and the row-flip discipline (applied to
  the linear level before encoding) are exactly as before.
- RGB565 textures and all single-level builds stay
  uncompressed. `JKA_GL_ETC1=0` compiles the whole path out.

### Font / UI exemption decision

**NoMip/UI-class textures are exempt by construction** — the
deferred build knows their intent and builds them single-level
uncompressed, so the exemption costs nothing extra to state:
it is the 271 single-level builds (36.51 MiB of level-0 bytes,
which are the images themselves and were always resident).
The fragile case was measured anyway, in case a font ever
arrives with mipmapped intent: the actual JA font atlases
round-trip through ETC1A4 at **RMSE 0.64 (arialnb, PSNR
52.1 dB)** and **0.57 (ocr_a, 53.0 dB)** — near-lossless,
because the atlases are flat-field + strokes. The splash
(1024×1024) reads RMSE 3.27 / 37.9 dB; the console background
2.91 / 38.9 dB; a graded-alpha world texture (yavin tree1)
3.04 / 38.5 dB; a diffuse wall 4.36 / 35.3 dB. All far under
the 10.0 escape. Host method: the shared codec encoded the
pk3-extracted images; an independent Python spec decoder
(phase2/scratch/m5etc1/etc1_decode_check.py) reproduced every
RMSE to 3 decimals — encoder packing, tiling, Morton order
and alpha packing are cross-verified.

## 4. Gate (isolated azahar-m5, cwd launch, `azahar --install`, boot installed .app)

Candidate: BUILD_TAG M5B3G, otherwise byte-for-byte the M5B2
gate-twin configuration. Evidence:
`phase2/scratch/azahar-m5/evidence-20261205-080029-m5b3gate/`.

| Measure | M5B2 gate | M5B3G gate |
|---|---|---|
| TexInit failures | **100** | **0** |
| MAP REACHED | yes (state=7) | yes (state=7) |
| Unique textures built | 384 OK + 100 failed | 483 OK |
| Cumulative chain demand | 73.88 MiB | **40.16 MiB** |
| — of which ETC1 | — | 164 tex, 2.46 MiB |
| — of which ETC1A4 | — | 48 tex, 1.20 MiB |
| — of which RGBA8 | 73.88 MiB | 271 tex, 36.51 MiB |
| Zone peak | 34,239,151 B | 34,239,151 B (identical) |
| COMMIT current | 176.8 MiB | 176.8 MiB (identical) |
| Z_Malloc failures / panics | 0 | 0 |
| Exit | clean, voluntary | clean, voluntary, after 13,645 in-game frames |
| Time to MAP (guest elapsed) | 75.5 s | 134.1 s |

The mipmapped set's storage fell from 59.33 MiB of RGBA8
chains to 3.66 MiB of ETC chains for the 212 textures that
took ETC (their RGBA8 chains would have cost ≈ 24.5 MiB at
the gate's actual size mix), and the deferral removed the
~251 unintended chains outright. Peak simultaneous demand now
fits the span with the failures at zero — the headline the
rung was scoped for.

**Encode cost**: +58.6 s of guest-elapsed time to MAP REACHED
in Azahar (menu phase +37.4 s, world load +21.2 s), the only
new CPU work being the encoder (~930k blocks per load; host
measurement 4.3–11.1 µs/block). Azahar's JIT inflates
CPU-bound guest work relative to native ARM11, so this is an
upper-bound signal, not a hardware prediction — the hardware
run's load wall-clock is a required read (see §5). Encode at
load time is what shipped; a build-time pre-encode cache on
SD (keyed by texture checksum) is specced as the fallback if
the hardware load time regresses unacceptably: the layer
already retains everything needed (level-0 copy + checksum),
and the cache would live beside `sdmc:/jka/base/` — not
built, because the gate does not prove it necessary.

ETC round-trip at the gate: median level-0 RMSE 3.21 across
212 ETC builds, max 9.75 — under the escape threshold, in line
with the host samples.

## 5. What's left for hardware

1. **The picture.** The gate proves function, demand and
   stability (13,645 frames, 22,762 submits); it cannot prove
   ETC sampling looks right. The first hardware run's in-world
   photo is the ETC correctness verdict — same division of
   labour as every prior rung. If the world renders with
   correct textures where M5B1's photo showed black
   architecture, class 42's JK branch moves.
2. **Load wall-clock on the real ARM11** (the encode-cost
   question above), plus the M5B2 card's existing reads
   (in-game minutes past the old frame-1,905 death point,
   START exit, `sdmc:/jka/m4boot.log`).
3. Ship mechanics when the morning report approves: fold
   `m5r3/gl-layer` onto `phase2/gl-layer`, stamp ≥ 8.0.0 per
   the MAJOR-field rule, TMD parse-back, test card.
4. Known pre-existing issue, untouched: `make hostcheck` in
   the GL layer fails on `uintptr_t` in the base tree too
   (host-only; the ARM build is clean).

## 6. Files

- `phase2/m5r3/gl-layer/src/etc1_codec.{c,h}` — new codec.
- `phase2/m5r3/gl-layer/src/gl_texture.c` — deferred build,
  ETC build path, encoded-upload dispatch, format-aware
  reassert.
- `phase2/m5r3/gl-layer/Makefile` — codec in SRCS + hostcheck.
- `phase2/m5r3/build-m5-3.sh` — gate build script.
- `phase2/scratch/m5etc1/` — censuses, host verify tool +
  independent decoder, gate census, build/gate logs.
