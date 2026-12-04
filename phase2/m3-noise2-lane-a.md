# M3 Noise-2 — Lane A: texture forensics on the surviving floor noise

Build 13 fixed the RGBA8 byte order; walls/floors' upper surfaces went
clean, but the lower floor still renders as multicolour per-pixel
static. This lane traced the noisy surface to its texture and audited
every texture-layer mechanism that could corrupt it.

## (i) Floor texture identification — PROVEN

**The noisy floor is `textures/rift/floor1b` = GL tex 2097.**

Evidence chain:

1. **BSP parse** (`maps/academy5.bsp`, assets0.pk3; structs verified
   against `phase2/m2/qcommon/qfiles.h`: dsurface_t = 148 B → 436
   faces, matching the log's "loaded 436 faces"; drawVert_t = 80 B).
   Shader lump order: 0 temple_basicwall3, 1 caulk, **2
   textures/rift/floor1b**, 3 noshader, 4 skies/yavin, 5 door_met02,
   6 metalstockworn, 7 clip, 8 dark_dust, 9 nodraw.
2. **The big horizontal faces are all shader 2 (floor1b)**: faces
   0, 1, 12, 21–25 — planar, vertex normals +Z, z = 648/704/720,
   xy-areas up to 1.23 M units², the largest floor area of any shader
   (3.85 M total vs temple's 3.04 M, mostly walls). temple_basicwall3
   faces are the walls/upper surfaces that now render clean.
3. **STATELOG match**: face 0's st range is s=[−1.02, 2.91],
   t=[−1.00, 2.50]; face 1 adds s down to −1.50. The Build 13 log's
   first-submit batch (every ladder phase) reports tc0
   s=[−1.5000, 2.9141], t=[−1.0000, 2.5000] — the union of the
   floor1b faces — with **unit0 boundTex=2097**, unit1 boundTex=2080
   (= lightmap 5, matching floor faces 0/1/12's lmIndex=5; the other
   floor batch, lmIndex=3, binds 2078). So the floor batch's diffuse
   is tex 2097.
4. **Creation order seals the name→image mapping**: renderer texnums
   are `1024 + giTextureBindNum++` with the counter starting at 1024
   (tr_image.cpp:766, 1015), so the first image created is 2048.
   `R_LoadShaders` loads no images; shaders finish lazily in face
   order during `R_LoadSurfaces`, after `R_LoadLightmaps` created
   lightmaps 2075–2096 (22 × 128², matching LIGHTMAPDUMP count=22).
   Face 0 is floor1b, so **floor1b is the first world diffuse created
   after the lightmaps = tex 2097** (256×256 in the log ✓).
5. **Image file**: `textures/rift/floor1b.jpg` in assets1.pk3,
   512×512 JPEG RGB. No shader-script block for floor1b exists in
   `shaders/rift.shader` (checked) or any other .shader in the four
   paks, so the shader name resolves directly to the image.
   Upload path: JPEG → RGBA (A=255) → r_picmip=1 box mip → 256×256
   (also under the layer's MAX_TEXTURE_SIZE=256 cap) →
   `Upload32` GL_RGBA / GL_UNSIGNED_BYTE — **the exact branch Build
   13 fixed**. Renderer chain: 9 levels requested (256→1), layer
   allocates 6 (256→8, citro3d maxLevel 5), caller levels 1–5
   overwrite the layer-generated chain, levels 6–8 dropped (Build 12
   fix, logged).

## (ii) Mechanism verdicts

### Content / conversion / mip chain for tex 2097 — EXONERATED (host-proven)

Extended the noise-hostcheck method to floor1b specifically:
PIL-decoded the JPEG, applied the renderer's picmip box filter
(r_simpleMipMaps path, `(a+b+c+d)>>2`), then the layer's CURRENT
Build-13 `convertPixels` ([A,B,G,R] emit) + Morton swizzle per level,
and recovered every level with an independent from-spec PICA sampler
(Azahar Morton table + DecodeRGBA8, no shared code):

| level | dims | spec recovery |
|---|---|---|
| L0 | 256×256 | **100.00%** |
| L1 | 128×128 | **100.00%** |
| L2 | 64×64 | **100.00%** |
| L3 | 32×32 | **100.00%** |
| L4 | 16×16 | **100.00%** |
| L5 | 8×8 | **100.00%** |

Every texel of every level the GPU can sample is exactly right.
Suspects (b) format branch and (c) mip content are **dead** for this
texture: floor1b takes the same fixed GL_RGBA/UBYTE branch as the
now-clean temple texture (tex 2098), and its deep levels — the ones a
grazing-angle floor actually samples — are bit-exact. (The RGB565
branch was not exercised by any academy5 world texture: every log
line is fmt=RGBA8, so the "565 matches GL" comment remains untested
but also irrelevant to this noise.)

### (a) 2108 == 2048 pointer aliasing — REAL, but NOT the floor

Verified from the log: 0x14489c00 is the only duplicated data pointer
among all 83 textures; tex 2048's block is exactly 0x55500 bytes
(349,440 = full 256² RGBA8 mip chain) ending where 2049 begins, and
2108 (created after LoadWorld, during registration) reuses it
exactly. That is the citro3d linear allocator's first-fit reuse of a
freed block: tex 2048's C3D_Tex must have been deleted (DeleteTextures
or a texBuild rebuild) before 2108 was allocated. **Tex 2048 is
`*default`** (first R_CreateImage, DEFAULT_SIZE 256×256 — the only
builtin matching its log line). The victim, if any, is the default
fallback image — **not** 2097, whose block (0x146ca900) is unique and
packed contiguously against 2098 with no overlap. Aliasing cannot
explain floor noise while STATELOG binds 2097. It is still worth the
coordinator's attention as a live hazard (anything sampling *default
after that delete+reuse samples tex 2108's content), but it is a
separate bug from this one. Label: mechanism of the *reuse* is
inferred from allocator behaviour, not host-reproduced.

### (d) Never-created 2052–2054 / mid-frame 2133 — DEAD

2052–2054 are exactly the three GL_TEXTURE_RECTANGLE_ARB images
(`tr.screenGlow`, `tr.sceneImage`, `tr.blurImage`,
tr_image.cpp:1334/1345/1362): the renderer consumes the texnums, the
layer rejects the RECTANGLE target (log: "BindTexture unsupported
target 0x84f5" ×3), and nothing ever binds them as GL_TEXTURE_2D.
Tex 2133 (128×128, created at ladder P-A start) is a late model/G2
texture; it is never bound by the floor batch in any STATELOG.

### (e) Beyond-chain level dropping — DEAD for 2097

Levels 6–8 (4×4, 2×2, 1×1) are dropped, but citro3d's chain ends at
the 8×8 tile floor (maxLevel 5) by construction, and the host check
above shows levels 0–5 — the entire allocated chain — are correct.
No index misalignment: caller levels 1–5 land on the same indices
texBuild generated (log shows the paired upload sequences).

### What survives — HYPOTHESIS (not proven, outside texture content)

With 2097's bytes, layout, allocation and parameters all verified,
the corruption must be introduced **at sampling time on the GPU
side**, which a host content check cannot see. The photo supports
this: the static is per-screen-pixel, full-spectrum, uniform across
the whole floor polygon including its near edge — no texture content
error produces that (a wrong level would be smooth; wrong content
would show *some* image). Ranked for the GPU/TEV lane:

1. **LOD selection beyond the allocated chain on the grazing floor**
   — the floor's anisotropic footprint wants levels 6–8 that don't
   exist; if the PICA unit (as configured by the layer/citro3d)
   doesn't clamp LOD to maxLevel, it samples past 2097's allocation
   into 2098's data at floor texcoords = coloured garbage. Does not
   by itself explain near-edge noise, so at most a co-factor.
2. **TEV / texcoord-set selection for this batch** (the m3-redsmear
   Suspect 2 family): the floor batch is the first submit and the
   only one with tc0 ranges far outside [0,1] on both axes with
   REPEAT wrap; a tc fetch/wrap misconfiguration would hit it
   hardest while near-[0,1] surfaces stay clean.
3. Wrap/filter parameters for 2097 were audited in gl_texture.c and
   match every other world texture (REPEAT, LINEAR_MIPMAP_LINEAR →
   GPU_LINEAR/GPU_LINEAR) — no per-texture difference found.

**Lane A conclusion: the texture layer is exonerated for the floor
noise.** No gl_texture.c content fix is warranted; the one change
made is diagnostic (below).

## (iii) Fix status

No content fix implemented — none is proven, and per lane rules an
unproven mechanism gets a patch description, not a patch. The
surviving hypotheses (1) and (2) live in the submit/TEV layer
(other lanes' files). If the coordinator wants a cheap decisive
experiment for hypothesis 1 from the texture side: in
`texBuild`, after `C3D_TexInitMipmap`, the layer never sets a LOD
clamp — citro3d exposes the texture's LOD bias/clamp only via
`C3D_TexSetFilterMipmap` (already called in texApplyParams); a
one-line diagnostic build that forces tex 2097's min filter to
GL_LINEAR (non-mipmap) would separate "mip/LOD addressing" from
"tc fetch" in a single hardware run: noise gone or changed ⇒ LOD
path; noise identical ⇒ tc/TEV path.

## (iv) TEXSUM retargeting — IMPLEMENTED in gl_texture.c

The Build 13 gate (first 20 textures ≥128²) was exhausted by tex
2048 + lightmaps 2075–2093 — even lightmaps 2094–2096 missed it, and
no diffuse was ever covered. Changes (minimal, diagnostics only):

- Gate cap 20 → **64**: covers defaults + all 22 lightmaps + the
  first ~40 world diffuses, including 2097 (floor1b) and 2098
  (temple_basicwall3).
- Caller-level TEXSUM extended from level 1 only to **every caller
  level** (`caller1`…`caller5`) — the deep levels are what a grazing
  floor samples, so Build 14's log will checksum them on device.

Both `make -C phase2/gl-layer` (ARM) and
`make -C phase2/gl-layer hostcheck` are clean after the change.

**Host-expected TEXSUM values for tex 2097 (floor1b)** — computed
with the layer's FNV-1a over the layer-converted linear buffers
(renderer chain: PIL JPEG decode → picmip box → convertPixels).
Caveats: the engine's JPEG decoder and `R_LightScaleTexture`
(gamma/intensity tables; r_intensity=1, "GAMMA: software") may shift
`conv` slightly vs these PIL-based values; `staged0` is the swizzle
of the same buffer, so a device conv/staged0 pair that is internally
consistent but differs from these numbers points at decode/gamma,
not at the layer. A device pair matching these confirms the on-device
chain end-to-end.

| level | dims | conv (FNV-1a) |
|---|---|---|
| L0 | 256×256 | `74e640da` (staged0 `68edf9ce`) |
| L1 | 128×128 | `3bf3c987` (caller1) |
| L2 | 64×64 | `1f666df5` (caller2) |
| L3 | 32×32 | `f71548b6` (caller3) |
| L4 | 16×16 | `1c3d69e3` (caller4) |
| L5 | 8×8 | `fe27d94e` (caller5) |

Scripts: `/tmp/laneA/bsp2.py` (BSP face→shader trace),
`/tmp/laneA/floor_check.py` (full-chain host verification + checksums).
