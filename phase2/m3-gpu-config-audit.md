# M3 GPU-Config Audit — Lane D: texel byte order, TEV texcoord selection, wrap/filter

Build 12 on hardware: world geometry correct, large surfaces sampling as
multicolour static noise; Build 9's small synthetic single-texture scenes
looked correct. This lane settles the two GPU-config questions source
alone hadn't, from sibling projects that display textures correctly on
Nate's hardware, the installed citro3d headers/binary, the citro3d
source tree in `~/workspace/toolchain/src/citro3d/`, and 3dbrew's
register documentation. Read-only audit; no code changed.

**Headline: Q1 is a conviction — JK's RGBA8 byte order is wrong, and it
is wrong in exactly the way that produces this symptom. Q2 is settled
in the layer's favour — the texcoord pairing is correct by hardware
construction. Q3 produces no garbage-sampling culprit, only quality
ceilings and one latent (not world-path) emission gap.**

---

## Q1 — Texel byte order: **CONVICTED. PICA200 `GPU_RGBA8` memory order is A,B,G,R; JK feeds R,G,B,A.**

### What JK does

`convertPixels` (`phase2/gl-layer/src/gl_texture.c`, the
`GL_RGB`/`GL_RGBA` + `GL_UNSIGNED_BYTE` branch) copies straight through:

```c
dst[i*4+0] = src[i*srcBpp+0];   // R
dst[i*4+1] = src[i*srcBpp+1];   // G
dst[i*4+2] = src[i*srcBpp+2];   // B
dst[i*4+3] = (srcBpp == 4) ? src[i*4+3] : 255;  // A
```

The staged buffer is Morton-swizzled (per-texel byte order unchanged by
the swizzle — it permutes texels, not bytes within a texel) and handed
to `C3D_TexLoadImage`. **No conversion happens on upload**: the
project's own toolchain source
(`~/workspace/toolchain/src/citro3d/source/texture.c`, `C3D_TexLoadImage`)
is a verbatim `memcpy` for linear textures and `C3D_SyncTextureCopy`
for VRAM ones. Whatever byte order `convertPixels` emits is the byte
order the GPU samples.

### What the two working siblings do — the identical full reversal

**Serious Sam** (`~/workspace/sam-3ds-port/repo/fgs-psvita/Sources/Engine/Graphics/Gfx_wrapper_CTR.cpp`,
`UploadTexture_CTR`, the per-texel conversion loop; design note in
`phase2/renderer-design.md` §5):

```cpp
// Source pixels are ULONGs whose memory bytes are R,G,B,A; PICA
// GPU_RGBA8 texels are A,B,G,R in memory (3dbrew)
pubDst[0] = pubPx[3];   // A
pubDst[1] = pubPx[2];   // B
pubDst[2] = pubPx[1];   // G
pubDst[3] = pubPx[0];   // R
```

Hardware status: this transform has been in Sam's upload path since
Build 3; Build 11's hardware verdict
(`phase2/hardware-verdict-build11.md`) records the menu fully legible
and correct and the Hatshepsut intro parchment photographed on screen.

**Jak** (`~/workspace/jak-3ds-port/phase1/textures/fr3_to_tex.cpp:507–515`,
the offline J3DT converter; spec restated in
`phase1/textures/TEXTURE-SPEC.md:140`):

```cpp
} else {  // RGBA8: PICA stores A,B,G,R byte order per pixel (as in main.c)
  px32[i*4+0] = px[i*4+3];
  px32[i*4+1] = px[i*4+2];
  px32[i*4+2] = px[i*4+1];
  px32[i*4+3] = px[i*4+0];
}
```

Jak's runtime loader (`phase1/streaming/texcache.c`) uploads the
pre-converted payload verbatim (`memcpy` into `tex->data` /
`C3D_TexGetImagePtr`), and its procedural checker
(`phase1/spike2-b*/source/main.c`, every build) is written directly as
u32s in "RGBA8 in PICA memory order (A,B,G,R byte order as u32)".
Real converted textures have displayed on hardware since Jak Build 5
(the checkerboard stand-in gone, real village textures loaded).

**Both siblings apply the full 4-byte reversal
`[R,G,B,A] → [A,B,G,R]`. JK applies the identity. That is the whole
difference, and it is byte-for-byte.**

### What the installed headers do and don't say

`/opt/devkitpro/libctru/include/c3d/texture.h` states **nothing** about
byte order — it defines the `C3D_Tex` struct and the filter/wrap/LOD
inline setters only. `/opt/devkitpro/libctru/include/3ds/gpu/enums.h:65`
comments `GPU_RGBA8 = 0x0, ///< 8-bit Red + 8-bit Green + 8-bit Blue +
8-bit Alpha` — a channel list, **not** a memory-order statement, and
reading it as "R first in memory" is precisely the trap JK fell into.
No tex3ds binary or docs are installed under `/opt/devkitpro` (the
tex3ds tool lives only in the toolchain tree,
`~/workspace/toolchain/devkitpro/tools/bin/tex3ds`); citro3d's tex3ds
*importer* (`tex3ds.c`) copies pre-converted `.t3x` data unchanged, so
it offers no contrary evidence either. The authoritative layout
statements are the ones both siblings cite: 3dbrew, and Azahar/Citra's
`DecodeRGBA8` as exercised by Lane A's host check.

### Corroboration already on file

Lane A's `phase2/m3-noise-hostcheck.md` proved the same verdict from
the other direction: under the spec decode `[A,B,G,R]`, **0.0%** of
texels match on all four academy5 diffuse textures tested, and the
GPU-visible image is exactly the source byte-reversed at **100.0%** —
R_out = 255 (stored alpha), G_out = B_in, B_out = G_in, A_out = R_in.
Spatial layout (Morton, tile order, mip content) is bit-exact; the
defect is per-texel byte order and nothing else. Lightmaps pass through
the same `convertPixels` branch, so a lightmap texel also reads with
red pinned at 255 — the red dominance of Build 11's report — and
A_out = R_in injects the diffuse's red channel as per-texel alpha,
a speckle/static contributor wherever a TEV stage or blend touches
alpha. On large, mostly-opaque world surfaces (A_in = 255 everywhere)
the visible result is a wrong-hue, red-saturated version of the right
image with per-texel alpha noise — consistent with "multicolour static"
on big surfaces, especially multiplied by a likewise-corrupted
lightmap.

### The Build 9 caveat is resolved — its exoneration is void

`m3-redsmear-audit.md` §1 exonerated channel order because "an RGB→BGR
swap would have reddened Build 9 too." Build 9's only RGBA8 texture
(`phase2/smoke9/source/main.c`, `scene_init`) is **white:
p[0]=p[1]=p[2]=240, with only alpha ramping** 0→255 across x. Under
the A,B,G,R decode its RGB comes out (240, 240, 240) regardless of
byte order — the texture is permutation-invariant in every channel
Build 9's scenes judged by colour. (Its alpha ramp maps to constant
alpha A_out = 240, so even the alpha-sensitive scenes could not have
detected the reversal as a *colour* error.) Build 9 never had an
RGBA8 texture with R ≠ G ≠ B content; it proves nothing about byte
order, in either direction.

### Fix direction (coordinator's call, not applied here)

Reverse each 4-byte texel to `[A,B,G,R]` in `convertPixels`' RGBA8
output (the `GL_RGB`/`GL_RGBA` + `GL_UNSIGNED_BYTE` branch, and the
5_5_5_1 / 4_4_4_4 expansion branch, which writes the same RGBA8
layout). One point of fix covers everything: layer-generated mips are
downsampled from the converted buffer, caller mip levels pass through
`convertPixels` again, and lightmaps share the branch. The RGB565
path is unaffected — Sam and Jak both treat PICA RGB565 bit layout as
matching, and Lane A concurs. Note the framebuffer/clear path is a
separate convention (`packRGBA8` in `gl_core.c` packs a u32 for
`C3D_RenderTargetClear`, not texture memory) — do not "fix" it by
analogy without its own check.

---

## Q2 — TEV texcoord selection: **SETTLED. Texture-unit-derived and hardwired: unit i samples with texcoord i. The layer's pairing is correct.**

### The question, precisely

Sampling is done by the **texture units**, not by TEV stages: a TEV
stage's `GPU_TEXTURE0`/`GPU_TEXTURE1` source is the *already-sampled*
result of texture unit 0 / 1. So the real question is which texcoord
set each texture unit samples with. The candidates were: stage-index,
texture-unit-derived, or an unconfigured global defaulting to
texcoord0 for everything.

### Evidence 1 — the hardware register has no such field for units 0/1

3dbrew, GPU/Internal Registers, `GPUREG_TEXUNIT_CONFIG` (0x0080,
official name PICA_REG_TEXTURE_FUNC) — the *only* texcoord-selection
register on the chip:

| Bits | Meaning |
|---|---|
| 0–2 | Texture 0 / 1 / 2 enabled |
| 8–9 | **Texture 3 coordinates** (0=texcoord0, 1=texcoord1, 2=texcoord2) |
| 10 | Texture 3 enabled |
| 12 | constant 1 |
| 13 | **Texture 2 coordinates** (0=texcoord2, 1=texcoord1) |
| 16 | Clear texture cache |

There is **no coordinate field for Texture 0 or Texture 1 at all**.
Unit 0 always samples with texcoord0 and unit 1 always with
texcoord1 — hardwired, unit-index-derived. The only selectable units
are the two JK doesn't use: unit 2 (1 bit, default 0 = its own
texcoord2) and the procedural unit 3 (2 bits). The "global register
defaulting to texcoord0 for all stages" hypothesis is ruled out:
no such register exists, and unit 1 could not be fed texcoord0 by
any configuration, default or otherwise.

### Evidence 2 — citro3d's binary emits nothing else

Disassembly of the installed `/opt/devkitpro/libctru/lib/libcitro3d.a`
(arm-none-eabi-objdump, objects extracted from the archive):

- **`C3Di_TexEnvBind`** (texenv.o) — the entire function is address
  arithmetic plus one command-buffer write: `cmp r0,#3; addgt r0,r0,#2`
  (stages ≥4 skip the two non-TEV register slots), `add r0,r0,#24;
  lsl r0,r0,#3; and r0,r0,#0x3f8; orr r0,r0,#0x80000000;
  orr r0,r0,#0xf0000; mov r2,#5; b GPUCMD_Add` — i.e. an incremental
  write of the 5-word `C3D_TexEnv` struct to
  `GPUREG_TEXENV0_SOURCE + id*8`. The struct (installed
  `c3d/texenv.h`) is sources/operands/funcs/colour/scales — **no
  texcoord field exists to emit**, confirming the task's premise at
  the binary level, not just the header level.
- **`C3Di_SetTex`** (texture.o) — per unit it emits only the unit's
  border-colour block, DIM, PARAM, LOD, ADDR and TYPE registers
  (literal command words `0x800f0081` = TEXUNIT0_BORDER_COLOR block,
  `0x000f008e` = TEXUNIT0_TYPE, and the +0x10-strided equivalents for
  units 1/2). No coordinate data.
- **`C3Di_UpdateContext`** (base.o) — writes `GPUREG_TEXUNIT_CONFIG`
  (literal `0x000b0080`: register 0x0080, byte-mask 0xB) from
  `ctx->texConfig`, whose only writes anywhere in citro3d are the
  unit-enable bits, the cache-clear bit, the constant bit 12, and —
  in `C3D_ProcTexBind` (proctex.c) — bits 8–10 for the procedural
  unit. citro3d never sets bit 13, so even unit 2 stays on its own
  texcoord2. JK never calls `C3D_ProcTexBind`.

### Verdict for JK's programming

`tevStage` (`gl_core.c`) programs stage 0 ← `GPU_TEXTURE0` and
stage 1 ← `GPU_TEXTURE1`, and `emitState` binds the GL unit-i
texture to hardware unit i via `C3D_TexBind(u, tex)`. By the
hardwired unit↔texcoord pairing, unit 0 samples with the shader's
`texcoord0` output and unit 1 with `texcoord1` — exactly the GL
multitexture semantics, with **nothing left for the layer to
configure and nothing it failed to configure**. The pairing is
texture-source-derived, not stage-index-derived; they coincide here
only because the layer maps stage i ← unit i.

This does **not** clear redsmear Suspect 2 (the BufInfo/loader
permutation exchanging v2/v3 before the shader, or the shader's own
output mapping) — that suspect lives upstream of the texcoord sets
themselves, in how `tc[0]`/`tc[1]` reach `texcoord0`/`texcoord1`
(`vshader.pica` declares `.out outtc0 texcoord0 / outtc1 texcoord1`
and passes v2→outtc0, v3→outtc1 as written). What this verdict kills
is only the GPU-config variant of the suspicion: given correct
texcoord0/texcoord1 varyings, the hardware **cannot** cross-feed
them. The Build 12 P-D tc-swap discriminator remains the right test
for the upstream variant.

No on-device test is needed for this question; the register map plus
the binary emission settle it. (If one were ever wanted anyway: bind
two solid, differently-coloured textures to units 0/1 with tc0 and
tc1 covering disjoint halves of a quad — any cross-feed shows as
swapped halves. Build 9-style single-unit scenes cannot test this.)

---

## Q3 — Wrap/filter audit of the world path (`texApplyParams`): **no garbage-sampling culprit; trilinear is correctly and completely programmed. Three flags, none of them the noise.**

The world path end-to-end: rd-vanilla `Upload32`
(`rd-vanilla/tr_image.cpp`) uploads L0, then its own mip levels, then
at `done:` sets `GL_TEXTURE_MIN_FILTER = gl_filter_min` and
`GL_TEXTURE_MAG_FILTER = gl_filter_max`; `R_CreateImage` then sets
WRAP_S/T = `glWrapClampMode` (GL_REPEAT for tiling world textures,
GL_CLAMP for the clamped family). `r_textureMode` defaults to
`"GL_LINEAR_MIPMAP_LINEAR"` (`tr_init.cpp:1570`), so
`gl_filter_min = GL_LINEAR_MIPMAP_LINEAR`, `gl_filter_max = GL_LINEAR`.

### Wrap mapping — correct

`texApplyParams`: GL_REPEAT → `GPU_REPEAT`, GL_MIRRORED_REPEAT →
`GPU_MIRRORED_REPEAT`, GL_CLAMP → `GPU_CLAMP_TO_BORDER`, everything
else (incl. GL_CLAMP_TO_EDGE) → `GPU_CLAMP_TO_EDGE`. These are the
four values of the hardware PARAM register's wrap fields (3dbrew:
0=edge, 1=border, 2=repeat, 3=mirrored) — the mapping is exact.
Because params are stored per-texture in the layer and
`C3D_TexSetWrap` mutates `tex->param`, which `C3Di_SetTex` emits at
bind time, the renderer's post-upload parameter order is harmless.

- *Minor flag:* GL_CLAMP → BORDER with `tex->border = 0`
  (transparent black). Classic GL_CLAMP with the default border
  colour behaves the same way, so this is faithful; but any surface
  whose coords stray slightly outside [0,1] and was authored
  expecting edge-stretch will darken at its rim instead. Edge
  darkening only — cannot produce noise.

### Filter mapping — correct, and `C3D_TexSetFilterMipmap` *is* the whole trilinear story on this hardware

`texApplyParams` switch for `GL_LINEAR_MIPMAP_LINEAR` lands in the
`default:` arm: `min = GPU_LINEAR, mip = GPU_LINEAR`
(mag = GPU_LINEAR from GL_LINEAR). It then calls
`C3D_TexSetFilter(tex, mag, min)` and
`C3D_TexSetFilterMipmap(tex, mip)`.

On PICA200, filtering is exactly three 1-bit fields in the unit's
PARAM register (3dbrew GPUREG_TEXUNIT*i*_PARAM: bit 1 magnification,
bit 2 minification, bit 24 mipmap) — and the two citro3d calls set
precisely those three bits (installed `c3d/texture.h` inline bodies:
`TexSetFilter` masks/sets the mag+min fields, `TexSetFilterMipmap`
the mip field). min=LINEAR (bilinear within a level) +
mip=LINEAR (linear between levels) **is** trilinear; there is no
fourth field, no separate enable, and no anisotropic filtering
exists on this hardware at all. Sam's working backend corroborates
the sufficiency: `MimicTexParams_CTR` programs world textures with
the same pair of calls and nothing more. The other arms of the
switch are also right (e.g. GL_LINEAR_MIPMAP_NEAREST → min LINEAR /
mip NEAREST; the layer's creation default GL_NEAREST_MIPMAP_LINEAR →
NEAREST / LINEAR).

- *Flag (quality ceiling, not garbage):* the mip chain itself is
  truncated by hardware convention — `C3D_TexCalcMaxLevel` stops at
  the 8×8 level (installed `c3d/texture.h`), and the layer never
  sets a LOD bias (`C3D_TexSetLodBias` is never called; Sam sets one
  at bind, JK's bias stays the init default 0). At grazing angles a
  floor therefore bottoms out sampling an 8×8 average texel grid:
  the predicted artifact is **blur/wash and aliasing shimmer at the
  steepest angles**, not multicolour static. If post-byte-order-fix
  photos still show floor shimmer, this ceiling (plus the absence of
  anisotropy, which no code can remedy on PICA200) is the address —
  not the filter programming, which is already at the hardware max.
- *Flag (latent, not live on the world path):* `C3D_TexSetFilter`/
  `SetWrap` are inline struct writes — they do not dirty citro3d's
  per-unit emission flag; only `C3D_TexBind` does, and JK re-binds
  only inside `emitState`, which runs only when its GL shadow state
  changed. A texture-parameter change to an already-bound texture
  with no accompanying GL state change would not be re-emitted until
  the next state-changing draw. World textures get all their
  parameters at load time, before their first draw, so this cannot
  bite the world path as written; it is recorded so a future
  mid-frame parameter tweak doesn't rediscover it.
- *Not a flag:* `GL_TEXTURE_MAX_ANISOTROPY_EXT` — `Upload32` only
  sends it if the reported max anisotropy is > 0 (the layer reports
  none, and the hardware has none); if it ever arrived,
  `texParamCommon` would reject it as an unsupported pname with a
  one-time log. Correct behaviour for this GPU.

**Q3 conclusion:** wrap and filter programming for the world path is
correct and complete. Nothing in `texApplyParams` can turn correct
texels into static; combined with Q1 (texel *content* wrong in every
texel) and Q2 (texcoord pairing provably right), the multicolour
noise on large surfaces has its convicted cause in Q1 alone, with
the beyond-chain mip writes of redsmear Suspect 1 (already fixed in
the Build 12 line) as the only other proven content corruptor.

---

## Summary for the coordinator

| # | Question | Verdict |
|---|---|---|
| 1 | RGBA8 byte order | **JK WRONG.** GPU wants `[A,B,G,R]`; JK feeds `[R,G,B,A]`. Sam (`UploadTexture_CTR`) and Jak (`fr3_to_tex.cpp`) both apply the full reversal and display correctly on hardware. Fix in `convertPixels`' RGBA8 branches. Build 9's exoneration void (white/alpha-ramp texture only). |
| 2 | TEV texcoord selection | **Layer CORRECT, settled from the binary + register map.** No texcoord field exists for units 0/1: unit i is hardwired to texcoord i (TEXUNIT_CONFIG has selectors only for units 2 and 3, and citro3d never touches them). Stage i ← unit i therefore samples with tc i. Upstream BufInfo/shader permutation (Suspect 2) remains a separate, still-open question. |
| 3 | Wrap/filter (world path) | **Correct.** REPEAT mapping exact; GL_LINEAR_MIPMAP_LINEAR → min LINEAR + mip LINEAR via `TexSetFilter` + `TexSetFilterMipmap` is complete trilinear on PICA200 (3 filter bits total, no aniso exists). Flags: 8×8 mip floor + zero LOD bias = grazing-angle blur ceiling; GL_CLAMP→BORDER(0) rim darkening; latent param-re-emission gap (load-time params unaffected). None produces static. |
