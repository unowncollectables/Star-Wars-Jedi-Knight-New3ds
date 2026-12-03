# Research Stream 5 — 3DS-Side Ground Truth

**Scope:** New 3DS port of Jedi Academy / Jedi Outcast (OpenJK, id Tech 3,
rd-vanilla, Q3 shader scripts). This chapter verifies the *platform
assumptions* in `~/workspace/jedi-knight-full-plan.md` §2.0–2.2, §3.4,
§4.4, §6.2–6.3 and `~/workspace/jedi-knight-audit.md` §3 against primary
sources. It does not re-audit OpenJK itself.

**Labels used throughout**

- **VERIFIED** — read in primary source code / 3dbrew / devkitPro docs
  in this session.
- **CLAIMED** — a project's / vendor's own statement, not independently
  measured here.
- **UNVERIFIED** — searched for, not found in a primary source. Where a
  number is my arithmetic or extrapolation it is labelled **ESTIMATE**
  and the inputs are shown. Silence is never filled with a number.

**Corrections to the plan, up front (detail in the sections cited):**

1. **There is no “176 MB profile.”** The New 3DS APPMEMTYPE values are
   **124 MB (type 6, default)** and **178 MB (type 7)** — §5.1. Every
   “176 MB” in the plan and audit, and the §6.2 budget built on it,
   needs renumbering. The good news: the real ceiling is 2 MB *higher*
   than the plan assumed.
2. **ioQuake3DS is not a citro3d renderer.** Its 3DS GLimp
   (`code/ctr/ctr_glimp.c`, cloned and read) includes `<GL/picaGL.h>`,
   initialises `pglInitEx()`, reports **400×240, stereo disabled,
   `maxTextureSize = 256`**, and spawns its render thread on core 2.
   It is precedent for *threading, packaging and input*, and for the
   fact a GL 1.x stream can be hosted at all — it is **not** a worked
   example of hand-writing a Q3→citro3d/TEV backend, and its 256 px
   texture cap is a warning, not a detail — §1.6, §2.3.
3. **800 px wide mode and stereo are mutually exclusive**, in libctru's
   own words — §2.2. The plan §4.4's phrasing (“the 800px framebuffer
   arrangement ioQuake3DS's wide mode precedes” as the stereo path)
   conflates two different uses of the same 800×240 panel. The buffer
   *size* is identical; the image semantics and the cost model are not.
4. **NDSP exposes no reverb/delay effect through libctru.** It exposes
   two auxiliary *outputs* with CPU callbacks, per-channel IIR
   monopole + biquad filters, and surround mixing. Any OpenAL EFX-style
   reverb must be implemented on an ARM11 core by the port, or dropped
   — §3.3.
5. **No published stereo-vs-mono frame-cost measurement for any 3DS
   homebrew port was found**, and no published New 3DS SD sequential
   read figure from a primary source was found. Both plan gates that
   lean on outside numbers (§4.4 stereo, §2.1.4/§6.1 load ≤30 s) must
   be settled by Spike A/C on hardware, exactly as the plan's own
   protocol says — there is no literature shortcut — §2.4, §5.5.

---

## 0. Sources pulled locally

Downloaded 2026-12-03 (Nate's explicit permission for this stream) to
`~/workspace/research_notes/jedi-knight-deep/downloads/stream5/`,
shallow clones, read as code — not web summaries:

| Repo | URL | Used for |
|---|---|---|
| libctru | https://github.com/devkitPro/libctru | GPU enums (`gpu/enums.h`), NDSP headers, HID/IRRST, thread/APT/OS headers |
| citro3d | https://github.com/devkitPro/citro3d | TexEnv implementation, texture/framebuffer code, lighting (8 lights), geometry-shader support |
| picasso | https://github.com/devkitPro/picasso | PICA shader assembler / shader model |
| ioQuake3DS | https://github.com/masterfeizz/ioQuake3DS | `code/ctr/*` platform layer, `cia.rsf` (a real shipping RSF) |
| 3ds-examples | https://github.com/devkitPro/3ds-examples | devkitPro example patterns |

Web primary sources: 3dbrew (Memory layout, Configuration Memory,
Hardware, Multi-threading, Filesystem services), libctru Doxygen
(libctru.devkitpro.org), DMP PICA200 specifications as reproduced on
Wikipedia/GBAtemp, Q3 Shader Manual (id Software, rev. 12, 1999) and
the Q3Map2 shader manual (jkhub.org). No commercial game data was
downloaded or needed.

---

## 1. PICA200 / citro3d

### 1.1 The pipeline in one paragraph (VERIFIED)

PICA200 @ **268 MHz** (3dbrew Hardware), GLES 1.1-class, **6 MB VRAM**
inside the SoC. There is **no programmable fragment shader**. The
fragment side is: up to **3 regular texture units** (units 0–2; unit 3
is the procedural-texture unit) → a fixed-function **texture combiner
(TEV)** chain → fog / alpha test → a conventional GL-style blend unit
→ colour/depth/stencil buffers. The vertex side *is* programmable:
PICA assembly shaders assembled by **picasso** into `.shbin` (DVLB/DVLE),
operating in **float24**, with a separate **geometry-shader /
Primitive Engine** entry point using the same instruction set
(3dbrew Hardware; citro3d `GPU_GEOMETRY_SHADER`; libctru's particles
example uses it for GPU particle expansion). citro3d is a thin,
state-caching layer over GPU command buffers
(`C3D_Init(cmdBufSize)`, default command buffer 0x40000 = 256 KB):
you set state (TexEnv, framebuffer, attributes, uniforms), issue
`C3D_DrawArrays/DrawElements`, and citro3d emits register writes.
There is no GL state machine to intercept *inside* citro3d — the
plan's §2.2 “intercept rd-vanilla's GL stream at its QGL shim and
re-express as citro3d state” is the right seam, but the re-expression
is a full backend, not an adapter shim. ioQuake3DS avoided writing it
by using picaGL (§1.6).

### 1.2 TEV stages — the plan's “≤6” is right, with two asterisks

**VERIFIED (citro3d source):** citro3d holds exactly **6 TexEnv
stages** — `C3D_DirtyTexEnv()` bounds-checks `id < 6`, and
`C3Di_TexEnvBind()` remaps stages 4–5 to a second register block
(`if (id >= 4) id += 2`). Per stage, independently for RGB and alpha
(libctru `gpu/enums.h`, read in full):

- **3 sources**, each from: primary (vertex) colour, fragment primary
  colour (lighting result), fragment secondary colour (specular),
  texture 0/1/2/3, previous-buffer, per-stage constant, previous stage.
- **Operand modifiers** per source: source colour, 1−colour, source
  alpha, 1−alpha, or a single channel (R/G/B) replicated, and its
  inverse (RGB side); alpha side takes alpha or a single channel.
- **Combine functions:** `REPLACE, MODULATE, ADD, ADD_SIGNED,
  INTERPOLATE, SUBTRACT, DOT3_RGB, DOT3_RGBA, MULTIPLY_ADD,
  ADD_MULTIPLY`.
- **Output scale** ×1/×2/×4 (this is how Q3's overbright/lightmap
  range is recovered).
- **Combiner buffer:** only the **first four stages** may write the
  combiner buffer that later stages can read as `PREVIOUS_BUFFER`
  (DMP spec via Wikipedia's PICA200 article; consistent with the
  register layout). Stages 4–5 see `PREVIOUS` but cannot bank a result
  for a still-later stage in the same way.

*Asterisk 1 — stage count discrepancy in the literature:* DMP's own
feature list says **“5-Stage TEV Pipeline”** (Wikipedia, citing DMP).
citro3d, Citra/Citron register maps and 3dbrew all expose **6**
stages (0–5). The working number for a citro3d backend is 6; the
5-vs-6 disagreement is most plausibly DMP counting a pass-through/
final stage differently. Flagged, not resolved — it does not change
any decision, because of asterisk 2.

*Asterisk 2 — texture units, not stages, are the binding constraint.*
A Q3 shader *stage* is a full draw-layer with its own texture, blend
function, tcGen/tcMod and rgbGen. A TEV stage is one combine step
within **one** draw, and one draw can sample at most **3 textures**
(4 counting procedural). So:

| Q3 construct | PICA expression | Cost |
|---|---|---|
| 1-stage shader (map + rgbGen vertex/identity) | 1 draw, 1–2 TEV stages | native |
| World surface: base texture × lightmap × vertex colour (the canonical Q3 combine) | 1 draw, **2 textures, ~3 TEV stages**: tex0 × lightmap(tex1), then × primary colour | native — the plan §2.2 claim is **VERIFIED as expressible** |
| 2 Q3 stages where stage 2 is a framebuffer blend (`blendFunc add/filter/blend`) | **2 draws**; second draw's blend unit does the mix. TEV only has to produce stage 2's colour | native, but doubles geometry submission + fill for that surface |
| 2 Q3 stages both needing texture×lightmap modulation | 2 draws, each with its own TEV setup | native, same cost note |
| Detail-texture idiom `GL_DST_COLOR GL_SRC_COLOR` | framebuffer blend with those exact factors — both exist in `GPU_BLENDFACTOR` (`GPU_DST_COLOR`, `GPU_SRC_COLOR`) | native |
| A single “stage” in the TEV sense needing >3 sampled textures at once | **does not exist** | must split into draws |

**Blend unit (VERIFIED, `GPU_BLENDEQUATION` / `GPU_BLENDFACTOR`):**
equations ADD / SUBTRACT / REVERSE_SUBTRACT / MIN / MAX; factors ZERO,
ONE, SRC/DST_COLOR, ONE_MINUS_…, SRC/DST_ALPHA, ONE_MINUS_…,
CONSTANT_COLOR/ALPHA and inverses, SRC_ALPHA_SATURATE. That is the
**complete** GL 1.x blend vocabulary Q3's `blendFunc` uses, including
the destination-dependent ones (`filter` = `GL_DST_COLOR GL_ZERO`,
additive, alpha blend). **The audit/plan fear of “destination blends
PICA can't do” (§2.2 DIES bucket) is not borne out at the blend-unit
level** — PICA reads the framebuffer for blending like any GL 1.x
part. What actually lands in DIES is different (§1.3).

Also present and relevant: alpha test (all GL compare functions),
24-bit depth + optional 8-bit stencil (`GPU_RB_DEPTH24_STENCIL8`),
polygon offset, scissor, 2×2 full-scene AA (DMP spec — at a fill cost
the port will not pay), early-depth test modes, and a hardware
**lighting engine for up to 8 lights** (citro3d `C3D_LightEnv` holds
`lights[8]`, with per-light diffuse/specular0/specular1, spot LUTs,
distance-attenuation LUTs, bump and shadow selection). That lighting
engine — not the TEV — is where Q3-style dynamic lights would go if
used at all; see §1.5.

### 1.3 Q3 shader-script features, one by one

Reference: Q3 Shader Manual rev. 12 + Q3Map2 stage-directive manual
(both cited in Sources). Verdicts are about *expressibility*, not cost.

| Feature | Verdict | Mechanism / problem |
|---|---|---|
| `blendFunc` (all named + explicit GL pairs) | **MAPS** | Blend unit above. Per-Q3-stage ⇒ per-draw. |
| `rgbGen identity / vertex / entity / oneMinusEntity / const` | **MAPS** | Primary colour source / per-stage TEV constant. |
| `rgbGen wave …` (sin/triangle/square/sawtooth/noise) | **MAPS, CPU-side** | Evaluate the waveform per frame on CPU, write the TEV constant (or a uniform). Trivial cost; it was CPU/GL-driver work in 1999 too. |
| `alphaGen vertex / const / wave / portal` | Mostly **MAPS** | Vertex/const/wave as above. `portal` (distance-based alpha for portal surfaces) needs a per-vertex or fragment-distance term — approximable per-vertex in the vertex shader; expect DEGRADES on large portal polys. |
| `alphaFunc GT0/LT128/GE128` | **MAPS** | Hardware alpha test. |
| `tcGen base / lightmap` | **MAPS** | Two UV sets as vertex attributes (citro3d supports multiple attributes; BSP vertices carry both). |
| `tcGen vector (…)(…)` | **MAPS** | Two dot products — vertex shader, or precomputed at load for static BSP (cheaper: it's static geometry). |
| `tcGen environment` | **DEGRADES (bounded)** | PICA has cube maps (`GPU_TEX_CUBE_MAP`) and citro3d cube-map textures, but no GL-style sphere-map texgen. The standard port trick — compute reflection UVs in the **vertex shader** from view-space normal — works and is what “approximated” in plan §2.2 means in practice. Per-vertex, so low-poly models show faceting in the reflection. Fine for saber blades/chrome props; visible on big smooth surfaces. |
| `tcMod scale / scroll / rotate / transform` | **MAPS** | All are a 2×2 + offset UV transform. Two homes: (a) per-frame CPU update of a vertex-shader uniform matrix — exact; (b) per-vertex in the shader. Either is cheap. **This answers the brief's question directly: yes, tcMod-style transforms belong in the programmable vertex unit, as a uniform-driven matrix, and that is their natural home.** |
| `tcMod stretch` (wave-driven scale) | **MAPS** | Same matrix, CPU-evaluated waveform driving the scale terms. |
| `tcMod turb` | **DEGRADES** | Turbulence is a *per-pixel* sinusoidal UV displacement. Per-vertex approximation is exact only as tessellation → ∞; BSP surfaces are large, low-tessellation polys, so lava/water surfaces will wobble coarsely or not at all. Options: accept per-vertex (visible steppiness), tessellate the specific surfaces at load, or freeze the effect. This is a genuine named resident of DEGRADES. |
| `tcMod entityTranslate` | **MAPS** | Uniform offset. |
| `animMap` | **MAPS** | Frame selection per time slice; a texture swap between draws (or a UV atlas offset). Costs a state change per animated surface group, as on PC. |
| `clampMap` | **MAPS** | `GPU_CLAMP_TO_EDGE/BORDER` wrap modes exist per texture. |
| `deformVertexes wave / normal / bulge / move / autoSprite(2)` | **Mixed** | `wave/normal/bulge/move` are vertex displacements: expressible in the vertex shader with time/phase uniforms (per-vertex exactness caveat as for turb, usually acceptable — these effects were designed for tessellated curves). `autoSprite` (camera-facing quads) is doable in the vertex/geometry path but is fiddly; banners/flags are the usual users. None should be silently dropped — they are visible world dressing. |
| `skyParms` (cloud layers, far box) | **MAPS** | Cube/ box geometry + scrolling layers = ordinary draws. |
| `fogParms` / volumetric fog planes | **DEGRADES** | citro3d has hardware fog (`c3d/fog.h`, fog LUT) for distance fog. Q3's *fog volumes* (entering a fog brush changes fog) are a renderer-state decision per view, also portable. What does not map is per-fragment fog-plane clipping tricks; rare in JK content. |
| Saber glow / blade, Force lightning, additive sprites | **MAPS as draws, cost is the issue** | Additive blend + billboards are native. Their risk is **fill/overdraw** (§1.7), not expressibility. The plan's worry that a signature effect lands in DIES is, on this evidence, unlikely; the realistic failure is a signature effect landing in the *frame-time* budget. Spike A should log overdraw for these specifically. |
| Framebuffer-read effects (distortion copying the scene, portal rendering-to-texture beyond the engine's own portal pass) | **DIES / rework** | PICA can render to texture (citro3d render targets from textures), so engine-level portal/mirror passes are possible, but a *shader-stage* that samples the live framebuffer is not a TEV concept. Rare-to-absent in base JK shaders; must be confirmed by Spike A's census, not assumed. |
| `sort`, `polygonOffset`, `cull`, `depthFunc`, `depthWrite`, surfaceparms | **MAPS** | Direct state equivalents (cull modes, depth funcs, write masks all in citro3d/libctru enums). |

**Net for Spike A's buckets:** the MAPS bucket should be *larger*
than the plan's cautious framing, because multi-stage Q3 shaders
decompose into multiple draws + blend unit rather than needing to fit
inside 6 TEV stages at once. The price is paid in **draw calls, state
changes and fill**, which is precisely what Spike A's frame-split log
measures. DEGRADES concentrates in exactly three places: `tcGen
environment`, `tcMod turb`, `alphaGen portal` — all per-vertex-vs-
per-pixel approximations. That is a *bounded, nameable* tail, which
supports the plan's R1 mitigation (census makes the tail countable).

### 1.4 Texture formats and the JK texture set

**VERIFIED (libctru `GPU_TEXCOLOR`, citro3d `texture.c`):** the full
format list is RGBA8 (32 bpp), RGB8 (24), RGBA5551 (16), RGB565 (16),
RGBA4 (16), LA8 (16), HILO8 (16), L8 (8), A8 (8), LA4 (8), L4 (4),
A4 (4), **ETC1 (4 bpp, RGB only)**, **ETC1A4 (8 bpp, ETC1 RGB +
separate 4-bit alpha)**. Max texture dimension **1024×1024**
(citro3d validation). Textures are stored in PICA's tiled (Morton /
8×8-tile swizzled) layout; citro3d/tex3ds handle the swizzle, and
textures may live in **linear FCRAM (the default) or in VRAM**
(`C3D_TexInitVRAM`) — VRAM residency is a performance choice, not a
requirement, which matters for §1.6's budget: the 6 MB VRAM is *not*
where the texture working set has to fit.

Mapping JK's set:

| JK source | PICA target | Notes |
|---|---|---|
| JPEG base textures (opaque, photographic/world) | **ETC1** at 4 bpp (8× smaller than RGBA8) | ETC1 encode is lossy and slow-ish on CPU — a load-time cost (see §5.5) and an install-time-conversion argument. Block artefacts on smooth gradients (skies) are the known ETC1 weakness. |
| TGA with real alpha (sprites, glow, foliage cutout) | **ETC1A4** (8 bpp) or RGBA5551/RGBA4 | ETC1A4's 4-bit alpha is coarse for soft glow gradients — banding on saber-glow-class sprites is a real risk; RGBA5551 (1-bit alpha) is *worse* for glows, RGBA4 (4-bit/channel) is the fallback at 16 bpp. Per-texture policy, not a global one. |
| Lightmaps (RGB, low frequency) | ETC1 or RGB565 | Lightmaps are forgiving; ETC1 is usually fine and halves-again vs RGB565. |
| UI / fonts / HUD (crisp alpha edges) | RGBA8 or RGBA4, **not** ETC1 | ETC1 smears text. Small total footprint; keep uncompressed. |
| Normal-ish / detail greyscale | L8 / LA8 | Native single-channel formats exist — use them instead of wasting RGB. |

**Texture-size trap (VERIFIED in the precedent, §1.6):** ioQuake3DS's
GLimp sets `glConfig.maxTextureSize = 256`. Whether that is a picaGL
limit or a porter choice is **UNVERIFIED** from the repo alone
(picaGL is an external dependency, not vendored in the clone). But
JK content contains textures up to 1024², and citro3d's own limit is
1024 — so a hand-written citro3d backend has *more* texture headroom
than the precedent's GL layer advertises. Any Spike A backend must
state its max texture size explicitly in the log; silently downscaling
everything to 256 would be a fidelity decision disguised as a limit.

**Mipmaps:** citro3d supports mipmapped textures and can generate
mipmaps on CPU for RGBA8/RGB8 (`C3D_TexGenerateMipmap`); for ETC1 the
mips must be encoded per level. Q3 content ships without mips — the
engine generates them. Budget the CPU time in load, not in frame.

### 1.5 The vertex unit: what can and cannot be offloaded

**VERIFIED:** programmable vertex + geometry shaders (picasso
assembly, float24 arithmetic, uniform vectors, boolean/integer
registers in the PICA ISA), citro3d uniform upload for both stages
(`C3D_FVUnifSet(GPU_VERTEX_SHADER|GPU_GEOMETRY_SHADER, …)`), and a
geometry-shader path in hardware (Primitive Engine, variable-size
primitive output — used by libctru's GPU-particles example to expand
points into quads on the GPU).

Realistic offloads for this port:

- **Yes — UV transforms (tcMod/tcGen):** uniform matrix per draw
  (§1.3). Cheapest and most valuable offload.
- **Yes — environment UVs, deformVertexes, fog factors, sprite
  expansion:** per-vertex math and, for particles/sprites, geometry-
  shader expansion can *save* CPU and submission bandwidth.
- **Plausible but not free — Ghoul2 skinning:** bone matrices fit the
  uniform model in principle (a skinned draw split by bone palette,
  matrices as uniforms). Three hard caveats: (1) float24 precision in
  skinning matrices is a visible-artifact risk on long bones;
  (2) OpenJK needs the *CPU-side* skinned result anyway for Ghoul2's
  per-poly saber hit traces — GPU skinning would duplicate, not
  replace, the transform work unless hit detection is also reworked,
  which the plan §3.3 explicitly forbids without Nate's sign-off;
  (3) uniform count / shader length on PICA is finite and small by
  desktop standards. **Verdict: do not plan on GPU skinning to rescue
  Spike B. Spike B's CPU numbers are the numbers.**
- **No — anything needing fragment-frequency data, texture-dependent
  displacement, or readback.** No compute, no transform feedback
  usable as a general GPGPU path in citro3d, no per-pixel programmability
  at all. Per-pixel lighting beyond the fixed lighting engine (8
  lights, LUT-driven specular/attenuation) does not exist: **JK's
  dynamic lights cannot be done as PC-style per-pixel lights.**
  rd-vanilla's dynamic lights in Q3-family renderers are largely
  *lightmap/vertex-colour modulation + additive glow sprites*, which
  *do* map (extra TEV modulation or an additive draw). The plan §2.2's
  “cap dynamic lights, nearest-first” is the right policy; the
  mechanism is modulation draws, not PICA hardware lights — the
  8-light hardware engine is a poor fit for Q3's light model and
  should not be the plan of record.

**citro3d programming-model caveats that will bite a QGL-shaped port:**
global context state (one `C3D_Context`), state-change cost paid as
command-buffer writes, draw calls are not cheap by desktop standards,
and immediate-mode-style per-polygon submission (which rd-vanilla's
heritage tempts) will drown the command buffer. Batching by shader/
surface — which Q3's renderer already does — is mandatory, and is
another reason ioQuake3DS's structure (not its GL layer) is the part
worth studying.

### 1.6 VRAM and framebuffer arithmetic (VERIFIED inputs, my arithmetic)

VRAM = **6,291,456 bytes (6 MiB)** total, shared by colour buffers,
depth buffers, and any VRAM-resident textures/render targets.
citro3d framebuffer sizes from `C3D_CalcColorBufSize/CalcDepthBufSize`
(colour bytes/px: RGBA8 4, RGB8 3, 16-bit formats 2; depth: 16→2,
24→3, 24+stencil8→4). Framebuffers in practice are allocated in
VRAM; textures default to FCRAM (§1.4), so the framebuffer is the
main VRAM claimant.

Bytes per buffer:

| Target | Colour RGBA8 | Colour RGB565 | Depth16 | Depth24 | Depth24+S8 |
|---|---:|---:|---:|---:|---:|
| Top mono 400×240 | 384,000 | 192,000 | 192,000 | 288,000 | 384,000 |
| Top stereo *or* wide 800×240 | 768,000 | 384,000 | 384,000 | 576,000 | 768,000 |
| Bottom 320×240 | 307,200 | 153,600 | 153,600 | 230,400 | 307,200 |

Worked configurations (single-buffered render targets; display
transfer targets are the LCD framebuffers in FCRAM, additional):

- **Mono top, RGB565 + Depth24, + bottom RGB565 (no depth):**
  192,000 + 288,000 + 153,600 = **633,600 B ≈ 0.60 MiB**.
- **Stereo top, RGB565 + Depth24, + bottom:** 384,000 + 576,000 +
  153,600 = **1,113,600 B ≈ 1.06 MiB**.
- **Stereo top, RGBA8 + Depth24+S8, + bottom RGBA8:**
  768,000 + 768,000 + 307,200 = **1,843,200 B ≈ 1.76 MiB**.

**Conclusion:** even the fattest configuration leaves ≥4.2 MiB of
VRAM. **VRAM capacity is not a constraint on this port's stereo
decision.** The plan §6.2's note (“Framebuffer/VRAM is PICA-side
(6 MB)… the stereo arrangement's VRAM cost is a §4.4 measurement”)
can be closed by arithmetic: ≤1.76 MiB worst case. What stereo costs
is *time* (fill + geometry, §2), not space. One caveat: if the backend
chooses VRAM-resident textures for speed, it is spending from the
same 6 MiB — keep render targets + VRAM textures in one ledger.

### 1.7 Fill rate and bandwidth — what is actually published

- **CLAIMED (DMP marketing specification, via Wikipedia/GBAtemp):**
  PICA200 pixel performance **800 Mpixel/s at 200 MHz** (400 at
  100 MHz, 1600 at 400 MHz); vertex performance 15.3 Mpolygon/s at
  200 MHz in the 2006 spec, 40 Mtriangle/s at 100 MHz in the 2008
  spec — note these two vertex figures are *inconsistent with each
  other* across spec revisions, a warning against quoting any of them
  as measurement.
- **ESTIMATE (linear clock scaling of the DMP figure):** at the 3DS's
  268 MHz, peak fill ≈ 800 × 268/200 ≈ **1,072 Mpixel/s**. At
  400×240 = 96,000 px, one full-screen layer costs ~0.09 ms at peak;
  a frame with an overdraw factor of 5 costs ~0.45 ms of pure fill at
  peak, ~1–2 ms at any realistic fraction of peak. **Fill at mono
  400×240 is very unlikely to be the wall for base world geometry.**
  The risk concentrates where the audit said: stacked additive
  transparency (saber trails, Force effects, weather) over large
  screen areas, and stereo doubling all of it.
- **The plan/audit's “~6.4 GB/s shared bandwidth”: UNVERIFIED.** No
  primary source for a 3DS FCRAM/VRAM bandwidth figure was found in
  this stream (not on 3dbrew's Hardware/Memory pages, not in DMP's
  published spec). It is a plausible-order number that has circulated
  in secondary sources, but it should be treated as an *unlabelled
  estimate* in the plan, and no gate should be expressed in GB/s.
  Express the GPU gate in ms and overdraw, which Spike A measures
  directly. FCRAM *is* shared between CPU and GPU texture/buffer
  traffic — that architectural fact is VERIFIED (textures and vertex
  buffers live in FCRAM by default) — so CPU memory traffic and GPU
  sampling contend, even if the exact GB/s is unpublished.

---

## 2. Stereo: cost model and the evidence base

### 2.1 How 3DS stereo actually works (VERIFIED)

The top panel is physically 800×240; in stereo mode the left eye
gets columns for 400×240 and the right eye the interleaved other
400×240, selected by the parallax barrier. Software renders a single
800×240 framebuffer containing both eyes (citro3d: two render
targets, `GFX_LEFT`/`GFX_RIGHT`, e.g. `Mtx_PerspStereoTilt` with an
interaxial/iod parameter driven by the 3D slider value,
`osGet3DSliderState`). Slider at zero ⇒ the game should render mono
(one eye) — the plan §4.4's “same build, slider off = mono path” is
the platform's own convention, VERIFIED in citro3d examples.

### 2.2 Wide mode ≠ stereo (VERIFIED — plan wording correction)

libctru `gfx.h`: `gfxIsWide()` / the 800px mode setter carry the note
**“Wide and stereoscopic 3D modes are mutually exclusive.”** Wide
mode spends all 800 columns on *one* 800×240 image (higher horizontal
resolution, no depth). Stereo spends them on *two* 400×240 images.
ioQuake3DS v1.2.0 shipped **wide mode** (GameBrew changelog, CLAIMED
at the project) — and, decisively, its cloned GLimp hard-codes
`glConfig.vidWidth = 400; vidHeight = 240; stereoEnabled = qfalse`:
**the shipped ioQuake3DS precedent contains no stereo rendering at
all.** So for §4.4: ioQuake3DS precedes the *threaded renderer and
the data/packaging pattern*; it does **not** precede stereo, and the
plan's sentence linking its wide mode to the stereo path should be
struck. Stereo's precedent on this hardware is citro3d's own stereo
examples + Nate's Pokémon ports, not ioQuake3DS.

### 2.3 What stereo costs, as a model (ESTIMATE from VERIFIED structure)

Stereo re-renders the scene from two viewpoints. Costs that
**double**: vertex processing, draw-call submission (unless the
backend instances/clips per eye — PICA has no instancing shortcut for a second viewpoint in citro3d), and fill for opaque world geometry (each eye covers ~the same screen area). Costs that do **not** double: game logic, Ghoul2 animation/traces, texture residency, audio, and the bottom screen. Costs that grow by *less* than 2×: total frame time, because the logic share is unchanged and some submission can be shared (state setup, texture binds) if the backend is written eye-aware.

Worked ESTIMATE against the plan §6.3 mono budget (logic ≤8, renderer CPU ≤6, GPU ≤14, audio/housekeeping ≤3.5, total ≤31.5 ms): in stereo, renderer CPU → ~10–12 ms and GPU → ~22–28 ms if GPU time is purely geometry/fill-bound, putting the frame at ~43–51 ms — **a locked 30 in stereo fails on the plan's own mono numbers unless mono GPU lands far under its 14 ms allocation.** That is the single most useful prediction in this chapter: §4.4's decision point will very likely hinge on how far under 14 ms Spike A's mono GPU time actually is. If mono GPU is ~7 ms, stereo GPU ~14 ms and stereo locked-30 is genuinely alive. The plan's structure (measure mono, decide stereo mid-Phase 2) is exactly right; no change needed, just this expectation-setting.

### 2.4 Published stereo-cost data: the honest inventory

- **Measured, published, homebrew:** **none found.** No FPS table, profiling post, or commit-level before/after for stereo vs mono in ioQuake3DS (it has no stereo), ctrQuake, Quake2CTR, or any other 3DS homebrew port located in this stream. Anyone quoting a stereo percentage for 3DS homebrew is quoting folklore.
- **Anecdote (labelled as such):** forum/GBAtemp discussion of ioQuake3DS v1.2.0 praises frame rate qualitatively (“runs so much better than expected”, “frame rate was quite impressive”) with **no numbers** — and that is for threaded *mono/wide*, not stereo. Do not cite it as performance data.
- **Official-title practice (CLAIMED / general knowledge, no primary measurement):** Nintendo-era practice was to target 60 fps mono / 30 fps stereo in several first-party titles and to offer performance modes dropping stereo or effects in others; no citable per-title profiling was found in primary sources in this stream, so this is context, not evidence. The pattern is consistent with the §2.3 model (stereo ≈ a second render), nothing stronger.
- **Consequence:** Spike A should grow a stereo variant earlier than Phase 2 if the stereo decision matters to Nate — a one-route stereo flythrough in Phase 0 would replace this entire evidence vacuum with one log line, at small cost, without changing §4.4's decision point. (Recommendation, not a plan change.)

---

## 3. Audio: NDSP vs the OpenAL the plan replaces

### 3.1 NDSP facts (VERIFIED, libctru headers read in full)

- **24 channels, IDs 0–23** (`ndspChn*` all document `id 0..23`). Mixing, resampling and effects run on the **CEVA TeakLite DSP @ 134 MHz** (3dbrew Hardware), *not* on an ARM11 core. ARM cost of playback itself is wave-buffer queue management only.
- **Sample rate:** `NDSP_SAMPLE_RATE = SYSCLOCK_SOC/512 ≈ 32,728 Hz` output. All sources are resampled to it by the DSP.
- **Formats per channel:** PCM8, PCM16, DSP-ADPCM (GameCube format), mono or stereo (`NDSP_FORMAT_*`). **No MP3, no Vorbis, no AAC decode in NDSP** — compressed formats are decoded on ARM11 to PCM, then queued. (DSP firmware must be present: `ndspInit()` needs the user's dumped `sdmc:/3ds/dspfirm.cdc` — a BYO-firmware step every NDSP homebrew shares; the patch-builder/first-run flow must handle “firmware not dumped” gracefully. Recent open-source DSP firmware replacements exist in the scene (CLAIMED, Oct 2026 reports) but are not a dependency to design on.)
- **Interpolation per channel:** `NDSP_INTERP_POLYPHASE` (best, default-quality), `LINEAR`, `NONE` — set per channel, so saber/voice channels can pay polyphase while ambient loops use linear.
- **Per-channel mix:** `ndspChnSetMix(id, float mix[12])` — front L/R, back L/R, and the same four for aux output 0 and aux output 1. There is **no 3D positional API**: no position, velocity, cone, or distance-model call exists. Positional audio = the port computes pan/volume (and, for surround mode, back volumes) per source per update from listener geometry, exactly as a software OpenAL implementation would feed it.
- **Per-channel filters (VERIFIED, and better than base OpenAL):** an IIR **monopole** (low/high-pass, “lower-quality”) **and** an IIR **biquad** (low-pass, high-pass, band-pass, notch, peaking EQ, or custom coefficients) per channel, both enable-gated. OpenAL *base* has no per-source filter at all (that's the EFX extension); NDSP gives JK a low-pass for muffled/occluded/underwater-ish sounds *for free on the DSP*.
- **Global:** master volume, output mode mono/stereo/**surround** (with surround depth/position/rear-ratio controls), soft/normal clipping, output count, dropped-frame and frame counters (`ndspGetDroppedFrames/GetFrameCount` — use these in the house log; audio drops become a measured number, not a vibe).
- **Wave buffers:** queued `ndspWaveBuf` chains per channel with looping flag and sequence IDs; streaming = refill completed buffers from an ARM thread (the standard ctrmus pattern, §3.4).

### 3.2 What JK's OpenAL usage actually needs (mapping)

OpenJK's OpenAL layer uses, in substance: many concurrent positional one-shots, looping positional emitters (saber hum), streaming music with crossfade logic in engine code, streamed voiceover, master/music/effects volume groups, and distance attenuation. Mapping:

| OpenAL feature | NDSP equivalent | Gap? |
|---|---|---|
| Source gain / pitch | mix volumes / `ndspChnSetRate` | none |
| Source position → pan+attenuation | CPU-computed `mix[12]` per update | CPU math trivial; **update-rate decision**: recompute mixes at logic rate, not per DSP frame |
| Looping | wave-buf looping flag | none |
| Distance attenuation / rolloff | CPU gain curve into mix | none (model is the port's choice) |
| Doppler | — | **no hardware support**; compute as rate offset if wanted. JK's audible Doppler use is marginal; name it as dropped-or-faked, don't discover it |
| Per-source low-pass (EFX) | per-channel biquad/monopole | **better than expected** — available |
| **Reverb / environment (EFX)** | **nothing in the libctru NDSP API** | **the real gap — §3.3** |
| Streaming (music/VO) | wave-buf refill thread + decoder | standard, §3.4 |
| Voice count | 24 hardware | §3.5 budget check |

### 3.3 The aux outputs are not a reverb (VERIFIED API, inference labelled)

NDSP has **2 auxiliary outputs**. Channels route mix volumes to them; `ndspAuxSetCallback(id, cb, data)` hands the aux mix *to the application on the ARM11* as sample blocks, and the app returns processed audio into the output. That is an insert point for a **CPU-written** effect (a feedback-delay/reverb in C on an ARM core), not a DSP effect: libctru exposes **no** `ndspAuxSetReverb`, no delay-time/decay parameters, no effect presets anywhere in `ndsp.h`. (Azahar's HLE DSP implements aux/delay plumbing internally, which is emulator internals, not a libctru API a port can call.)

**Consequence for the plan:** §3.4 does not currently promise reverb, so nothing in the plan is *wrong* — but if anyone later assumes “NDSP will do the cantina/temple reverb like OpenAL EFX did,” the answer is: only by spending ARM11 time on an aux callback, in direct competition with the §6.3 audio line (≤1.5 ms main-core equivalent). Default recommendation: ship without DSP/CPU reverb (retail JK's reverb use is environmental dressing), list it in the fidelity ledger, and revisit only if a specific level sounds empty on hardware.

### 3.4 MP3 decode cost — no published 3DS number; feasibility is proven, the budget is an estimate

- **No published mpg123-on-ARM11 benchmark (MHz, %CPU, or ms/frame) was found** — not in ctrmus, not in devkitPro portlibs, not in 3DS media-player writeups. Any precise figure quoted elsewhere is UNVERIFIED.
- **Feasibility, VERIFIED by existence:** **ctrmus** (deltabeard) ships mpg123 (1.32.x in its 2025 builds) on 3DS and plays MP3 — alongside FLAC/Opus/Vorbis — as a *foreground* app on Old 3DS hardware too; a Jellyfin-3DS client design (2026) likewise puts mpg123 decode + network on a secondary thread with NDSP consuming PCM via DMA, budgeting its NDSP buffers at 128 KB. One MP3 stream coexisting with a UI is therefore not in doubt. **Two** streams (the plan's explore/combat crossfade pair) plus a game is the actual question, and it is unmeasured in public.
- **ESTIMATE (labelled, from mpg123's well-known desktop/ARM efficiency, not from 3DS data):** a 128–192 kbps stereo MP3 decode is on the order of **2–5% of one 804 MHz ARM11 core** with mpg123's ARM code paths; two streams ≈ 4–10%, i.e. ~0.7–1.7 ms/frame-equivalent if (wrongly) charged to a single core's frame — but decode is *not* frame work, it's a thread filling ring buffers ahead of consumption, so what matters is sustained throughput + jitter headroom, not a per-frame slice. The plan §6.3's “audio ≤1.5 ms main-core equivalent, decode on second core” is **plausible and probably conservative**; Phase 1 must replace this estimate with `ndspGetDroppedFrames` + thread-time logging from the duel rig (the plan's R9 test case — music transition during combat — is exactly the right test).
- **Caveat — ARM11 has no NEON** (VFPv2 only; audit VERIFIED). mpg123's fastest paths on modern ARM are NEON paths; the ARMv6/VFP build is the relevant one and is slower per MHz than phone-class numbers suggest. This is inside the estimate's error bars, and another reason to measure rather than trust them.
- **Alternative the plan should note:** JK's WAV-class *effects* decoded at load into PCM (plan §3.4) can instead be converted **at install time to DSP-ADPCM** (4-bit/sample, DSP-decoded for free, ~3.5× smaller than PCM16) with per-channel ADPCM coefficients — the format NDSP was designed around. That shrinks the sound cache (§3.5) and removes any effect-decode cost. Quality on noisy effects (blasters, impacts) is generally acceptable; on clean tonal sounds (saber hum) ADPCM artefacts are more audible — per-class policy again.

### 3.5 Checking the plan's §3.4/§6.2 audio numbers

| Plan number | Verdict |
|---|---|
| 24 voices total; ≤20 gameplay + 4 reserved | **Sound.** 24 is the hardware count (VERIFIED). Reserving 4 is policy, not necessity — NDSP has no system-reserved channels. Stealing policy in §3.4 is implementable exactly as written (channel state + sample position are queryable). |
| 2 concurrent music decode streams | **Feasible, unmeasured** (§3.4). Keep, with the R9 measurement. Note both streams only truly overlap during crossfades — steady state is 1 stream + occasional VO stream. A cheaper design (single decoder, crossfade by mixing two *decoded* ring buffers where the incoming track is pre-decoded a few seconds ahead) exists if decode ever measures hot. |
| Sound cache ≤24 MB decoded PCM | **Generous, arguably too generous.** At PCM16 mono 32,728 Hz ≈ 64 KB/s of audio, 24 MB ≈ **6 minutes** of unique effect audio resident — far beyond a level's effect set if effects are short. With DSP-ADPCM (§3.4) the same set is ~7 MB. Recommend Phase 1 measure the real per-level effect footprint and return the difference to the texture line in §6.2, where memory is actually contested. Not a feasibility problem — an allocation gift waiting to be reclaimed. |
| Voiceover streamed, top steal priority | **Sound.** One more decode stream during dialogue; total concurrent decoders peak at 3 (music ×2 crossfade + VO) — still inside the §3.4 estimate, and VO + crossfade rarely coincide. Log it in Phase 1. |

---

## 4. Input realities

### 4.1 C-Stick: a separate service, an analog nub, and the precedent's own numbers (VERIFIED)

- The C-Stick is **not** in HID proper: it comes from **IRRST** (`irrst.h`: `irrstInit()`, `irrstScanInput()`, `irrstCstickRead()` — aliased `hidCstickRead`), returning the same `circlePosition { s16 dx, dy }` struct as the Circle Pad. Buttons appear in HID as `KEY_CSTICK_*` direction bits; the *analog* value only comes via IRRST. A port that only polls HID gets a digital C-Stick — a real and easy bug to ship.
- **No published calibration data** (travel, resolution, noise floor, deadzone %) for the C-Stick nub was found in primary sources. It is a small resistive nub with short travel; every port treats it as a low-precision look device. **Deadzone practice, from the one precedent that matters (VERIFIED in cloned source):** ioQuake3DS's `ctr_input.c` reads both sticks, negates Y, and passes them through `RescaleAnalog(&x,&y, 25.0f)` — a radial rescale with a ~25-unit threshold on the s16 pad scale — then multiplies asymmetrically: Circle Pad look ×100 (or ×3 as joystick axes), **C-Stick look ×120**. Two transferable facts: (1) the precedent found the C-Stick needed *more* gain than the pad for look; (2) GBAtemp user feedback on ioQuake3DS specifically asked for **separate vertical/horizontal sensitivity** because “the analogue nub isn't as easy to use as a mouse” and players “end up looking at the floor” (anecdote, but from the exact use case — camera look in an FPS on this nub).
- **Design consequences for plan §3.2 (which maps Look to C-Stick):** ship (a) independent X/Y sensitivity, (b) a response-curve (expo) option, (c) a configurable deadzone, all in the settings store from the first playable build — retrofitting feel controls after Nate's first duel verdict costs a build cycle. Third-person saber camera is far more forgiving than first-person aim; the blaster sections (§5.3 of the plan) are where the nub will be judged, which is why the plan's gyro-in-aim-mode proposal matters.

### 4.2 Circle Pad and Circle Pad Pro

- Circle Pad: analog `circlePosition` via `hidCircleRead`, polled after `hidScanInput()` per frame; directional bits are also folded into `KEY_CPAD_*`. Full analog magnitude is available — plan §3.2's “walk/run by tilt” is supported by the API (VERIFIED).
- **Circle Pad Pro (the Old 3DS IR peripheral) is irrelevant to this port**: New 3DS has ZL/ZR + C-Stick built in, the port is New-3DS-only, and CPP support would arrive via the same IRRST path for no audience. Do not spend a line item on it. (On New 3DS, IRRST *is* the built-in-extra-inputs service, which is why the C-Stick lives there.)

### 4.3 Gyro / accelerometer (VERIFIED API; usage evidence thin)

- libctru: `HIDUSER_EnableGyroscope()/EnableAccelerometer()` (must be explicitly enabled), then `hidGyroRead(angularRate {x=roll, z=yaw, y=pitch})` / `hidAccelRead(accelVector)`, plus `HIDUSER_GetGyroscopeRawToDpsCoefficient()` to convert raw gyro to degrees/sec — i.e. the API gives calibrated angular rate, suitable for aim integration. HID shared-memory updates arrive via `HIDEVENT_Gyro/Accel`.
- **Known wart (VERIFIED as a filed libctru issue, #491):** a reporter found accel/gyro values apparently swapped on New 3DS via the convenience readers. Unresolved-in-thread; the safe practice is to verify axis mapping on hardware in the first gyro build (a 30-second test: log all six values while tilting) rather than trusting struct field names. Cheap insurance for §3.2's gyro aim.
- **Precedent:** the Android OpenJK ports ship gyro aim (audit §1.4, VERIFIED there); on 3DS itself, gyro aiming in homebrew FPS ports is *not* a documented feature of ioQuake3DS/ctrQuake (their cloned/documented input is sticks + touch) — so 3DS gyro aim has **no local precedent to copy**, only the Android scheme to adapt. Official 3DS software used gyro aiming optionally in several shooters (general knowledge, CLAIMED-level here). Plan D3 (gyro default: aim-mode only) remains a taste decision; the platform imposes no obstacle.
- Gyro drift/integration is the app's problem: integrate yaw/pitch rate, recenter on aim entry, blend with C-Stick rather than replacing it (stick = coarse, gyro = fine) — the Android-port pattern.

### 4.4 Touchscreen for the palette (VERIFIED)

Resistive single-touch, 320×240, `hidTouchRead(touchPosition {px,py})` + `KEY_TOUCH`. No multi-touch, no pressure. That is entirely sufficient for the plan §3.5 palette (tap = assign, long-press = assign-to-ZL — both are timing patterns on a single contact). Two practical notes: resistive touch wants **big targets** (≥ ~32 px) and stylus-or-thumb tolerance; and touch polling is free (same HID scan). The bottom screen has no depth buffer need in palette mode — a citro2d/framebuffer UI at 320×240 RGB565 costs 153,600 B (§1.6).

---

## 5. Platform mechanics

### 5.1 APPMEMTYPE: the 124 / 178 reality (VERIFIED, 3dbrew Memory layout)

FCRAM on New 3DS = 256 MB total, partitioned by APPMEMTYPE into APPLICATION / SYSTEM / BASE regions:

| APPMEMTYPE | APPLICATION | SYSTEM | BASE | Notes |
|---|---:|---:|---:|---|
| 6 (New 3DS default) | **124 MB** (0x07C00000) | 100 MB | 32 MB | used when value ≠ 7 |
| 7 (“178 MB mode”) | **178 MB** (0x0B200000) | **46 MB** | 32 MB | New-3DS-kernel only, since system 8.0.0-18 |

- **The plan's “176 MB” matches neither value.** Correct figure: **178 MB gross APPLICATION region**. Usable-by-the-app is less: the app's own code, stacks, the libctru heap bookkeeping, GSP/DSP shared memory and the linear-memory pool all live in/against this region. Spike C's “peak ≤150 MB PASS” line (§2.1 of the plan) is therefore a demand for ≤150 of 178 — a *more* comfortable margin than the plan thought it had (28 MB slack, not 26-from-176 — trivial difference, but the §6.2 table's arithmetic must be redone on 178: its 170 MB subtotal leaves **8 MB**, not “6 MB + whatever”, against the real ceiling; against Spike C's 150 MB PASS line it leaves 20 MB unallocated, which is where the §3.5 sound-cache gift should go).
- **How it's set:** in the **RSF / exheader**, not at runtime: makerom RSF fields (VERIFIED in ioQuake3DS's shipping `cia.rsf`): `SystemModeExt: 178MB`, alongside `SystemMode: 80MB` (the Old-3DS field, ignored-but-required), `CpuSpeed: 804MHz`, `EnableL2Cache: true`, `CanAccessCore2: true`. A .3dsx homebrew-menu build does **not** get this profile — the 178 MB decision is also a “CIA is the test vehicle” decision. (Nate's numbered-build flow is CIA-based already.)
- **What it costs (VERIFIED mechanism + CLAIMED consequences):** the extra 54 MB comes out of the **SYSTEM region (100 → 46 MB)**. BASE (32 MB, HOME Menu's home) is untouched, so **HOME itself still works** — but the system applets/services that live in SYSTEM memory are squeezed: the standing community/3dbrew-documented consequence for extended-memory titles is that **the Internet Browser and other large applets cannot run alongside / require closing the game**, and suspend-to-another-app multitasking is curtailed. This is the same trade retail extended-memory games (e.g. Smash for 3DS on Old 3DS, where it forced a reboot into the mode) already made; on New 3DS type 7 there is **no reboot** (the kernel supports 6/7 natively), the cost is purely the shrunken SYSTEM region. Plan D1's framing (“accept the profile and its HOME-menu behaviour”) survives, with the behaviour now specified: HOME works; browser-class applets alongside the game do not; sleep/suspend of the game itself is normal APT behaviour.
- **Services:** the RSF `ServiceAccessControl` list (max ~34) is where fs:USER, hid:USER, ir:rst, dsp::DSP, gsp::Gpu, apt:u, soc:U etc. are granted — ioQuake3DS's list (cloned, §0) is a complete worked example for exactly this kind of title, including `qtm:u` (face-tracking service — note its presence relates to §5.2's core 3) and `ir:rst` (needed for the C-Stick, §4.1). Nothing JK needs is outside the standard grantable set. CIA constraints beyond this are routine: title ID uniqueness, ≤ the usual NCCH sizes (a small code CIA + SD data is nowhere near limits), `StackSize` in SystemControlInfo (ioQuake3DS: 0x4000 default — the *engine* threads need explicit stacks, §5.2, the main-thread stack in RSF deserves a deliberate bump for a 2001-era recursive-descent-heavy codebase; see §5.4).

### 5.2 CPU cores: what a game can actually claim (VERIFIED, libctru thread.h + 3dbrew)

New 3DS MPCore = 4 cores, but a normal APPLICATION process does **not** get 4 general-purpose cores:

| Core | Who gets it |
|---|---|
| **0 — appcore** | Always. The game's main core. |
| **1 — syscore** | System services. An app may create **a single thread** here **only after** `APT_SetAppCpuTimeLimit(percent)` donates it a percentage of the core — i.e. a *timeshare*, not a core. (And the share is reset to 0 across suspend/HOME — a 2026 homebrew writeup documents having to re-request it after every HOME round-trip; treat any core-1 thread as best-effort and restartable.) |
| **2** | New-3DS extra core. Available to normal apps **only if the exheader kernel-flags bit 0x2000 is set** — in RSF terms `CanAccessCore2: true` (ioQuake3DS sets it). This is the one true second full core. |
| **3** | **Not available** to normal applications (BASE-region processes only). It is associated with QTM face-tracking duties. Effectively: reserved. |

- Thread priorities: userland **0x18 (highest) – 0x3F**; main thread typically 0x30; lower number wins; scheduling within a core is priority-driven and *cooperative among equals* (3dbrew Multi-threading) — a spinning equal-priority thread starves its core-mates. NDSP's own internal thread runs at 0x18 in libctru's accounting (2026 writeup, CLAIMED-level corroboration).
- **The precedent's split (VERIFIED in cloned source):** ioQuake3DS `GLimp_SpawnRenderThread()` — New 3DS only — creates the render thread with **priority 0x18, core 2, 2 MB stack (3 MB for OpenArena)**, synchronised with the front end by two one-shot LightEvents (`GLimp_WakeRenderer` / `GLimp_RendererSleep`). Old 3DS fallback was core 1 (the APT-timeshare path). This is the exact pattern plan §2.2.1/§3.1.1 assumes, now confirmed down to the priority value and stack size.
- **Realistic threaded shape for JK (assessment):** core 0 = game logic + renderer front-end (submission); core 2 = renderer back-end (command-buffer execution/GPU feeding) *or* the heavy decode+submission split; core 1 (APT timeshare, if requested) = music/VO decode + SD streaming refill — work that tolerates preemption and timeshare jitter. **The plan §3.4's phrase “decoded on the second core alongside the render thread” puts decode and render on the same core (core 2) — R9 already flags their contention; the cleaner allocation is decode → core 1 timeshare, render → core 2.** Either way, there is exactly **one** full extra core, not two: any budget that silently assumes “quad-core” headroom is wrong by 2 cores. 804 MHz + L2 are RSF flags (above), VERIFIED in the precedent's RSF.

### 5.3 What “threaded rendering” can claim here (synthesis)

Q3-family threaded rendering splits front-end (culling, sorting, command generation) from back-end (state + draws). On this platform the back-end's citro3d command-buffer building is CPU work that parallelises cleanly behind a LightEvent handoff (precedent above). What it cannot do: split *front-end* culling across cores without reworking rd-vanilla's single-pass design, or overlap GPU execution with anything the GPU is already saturated by. Expected gain is bounded by the back-end share of renderer CPU — Spike A's frame-split (CPU submit vs GPU) measures exactly the quantity that decides whether the split is worth its synchronisation cost on JK's heavier scenes. The plan treats threaded rendering as an assumption (§2.0/§6.3); on this evidence it is a *precedented, low-risk* assumption, with ioQuake3DS's implementation as a reference — while noting again that its GL layer (picaGL) differs from a citro3d back-end in where the CPU time sits.

### 5.4 devkitARM vs a ~1M-line 2001-era C/C++ codebase

No toolchain experiment was run in this stream (that is Spike C/2.0.2's job); what follows is VERIFIED toolchain fact + precedent evidence, with the risk patterns labelled.

- **Toolchain (VERIFIED):** devkitARM = GCC cross-compiler for `arm-none-eabi`, target flags for 3DS typically `-march=armv6k -mtune=mpcore -mfloat-abi=hard -mfpu=vfpv2` (libctru makefiles), C and C++ both supported; current devkitPro examples build with modern GCC (a 2026 homebrew port records devkitARM r68 / GCC 16.1 + libctru 2.7 as its working fetch). C++ standard: whatever that GCC supports (up to C++23-era) *as a language* — the constraints are the **runtime/environment**, not the language version: Newlib, no POSIX process model, no `dlopen` (OpenJK's module loading must be compiled-in/static — the plan §1.3's native-link decision already forces exactly this), threads via libctru (§5.2), filesystem via FSUSER/SDMC paths.
- **Precedent (VERIFIED):** ioQuake3DS *is* a ~Q3-scale C codebase compiled by this toolchain and shipped; ctrQuake/Quake2CTR likewise; OpenJK's own codebase is the same era/idiom (C89-ish engine C + C++ game code) and has living ARM builds (audit §1.4). “Will it compile” is not the risk. The risks are the known pattern list:
  1. **x86 assumptions:** unaligned access tolerance, `char` signedness (ARM default differs — a classic Q3-era bug source), inline asm / intrinsics in math and codec code, `long double` and varargs promotions, packed-struct reads of file formats (`.glm/.gla`, BSP lumps — must use explicit reads/memcpy on ARM).
  2. **Float behaviour:** VFPv2, no NEON — any SSE/NEON path needs its scalar/VFP fallback selected; float24 on the GPU side (§1.5) vs float32 CPU side can produce visible seams at matrix boundaries if uniforms are carelessly converted.
  3. **C++ costs:** exceptions/RTTI across a large binary (size + unwind tables in a 178 MB world are affordable, but exception-heavy hot paths are not), static-initialisation order in a single static binary, and template/code bloat in the CIA (EnableCompress in RSF mitigates storage, not RAM).
  4. **Stack:** deep recursion (ICARUS, BSP traversal, Ghoul2) on threads with explicit small stacks — ioQuake3DS gave its render thread 2–3 MB; JK's logic/render threads deserve the same deliberateness, and the RSF main `StackSize` (default 0x4000 = 16 KB in the precedent's RSF!) must not be inherited blindly.
  5. **64-bit assumptions in “modernised” OpenJK code:** upstream has lived on 64-bit hosts for a decade; pointer-truncation and `size_t`-in-file-format bugs are the standard tax when bringing such a tree back to a 32-bit target. Budget triage time in 2.0.2; the null-renderer boot exists precisely to surface these before renderer work.
- **Build/CI:** GitHub Actions + devkitPro container is the established pattern for 3DS homebrew (and Nate's other ports); nothing about this codebase changes that. CIA packaging via makerom + RSF per §5.1; banner/icon/sound are Nate's existing FBI/patch-builder pattern.

### 5.5 SD loading vs the plan's ≤30 s gate

- **Published numbers: none from a primary source.** 3dbrew documents the FSUSER interface (archive handles, `FSUSER_GetSdmcSpeedInfo` exists as a *card-info* query, not a throughput benchmark) but publishes no MB/s figure; community discussion is anecdote-tier (“Class 4-ish”, “~2 MB/s for encrypted installed content”, “no measurable tool exists” — GBAtemp/GameFAQs threads, explicitly labelled **anecdote**). The often-repeated “3DS reads SD at Class 4 speeds” is **UNVERIFIED folklore**; do not put it in the plan.
- **What actually dominates a JK level load (assessment from VERIFIED structure):** (1) reading + **decompressing `.pk3` (zip)** entries on ARM11; (2) **texture conversion** — JPEG/TGA decode, downscale (Spike C policy), **ETC1 encode** if done at load (ETC1 encoding is the expensive step; a fast encoder at reduced quality is a deliberate choice), mipmap generation, swizzle to tiled layout; (3) BSP/model parsing. Raw SD sequential throughput is very unlikely to be the binding term for a level whose total resident footprint is tens of MB — even at a pessimistic few MB/s, raw reads are seconds, while conversion of a full texture set can be tens of seconds if done naively. **The ≤30 s gate will be won or lost in the conversion pipeline, not the card.** This strengthens the plan §6.1's first-load-cache idea (convert once, cache to SD keyed by checksum) from “optimisation” to “probably load-bearing for the gate”, and argues for Spike C logging load time *split* (read / decompress / convert / parse), not just total — a one-line addition to §2.1.4's protocol with high diagnostic value.
- New 3DS vs Old: no primary evidence of a faster SD path on New 3DS was found; plan as if identical.

---

## 6. Verdicts on the plan's platform assumptions (§6.2/§6.3 cross-check)

| Plan assumption | Ground-truth verdict |
|---|---|
| 176 MB profile required | **Correct in spirit, wrong number: 178 MB (type 7).** Fix everywhere; §6.2 subtotal 170 MB leaves 8 MB to the real ceiling. |
| HOME-menu behaviour is a cost of the profile | **Confirmed and specified:** HOME works (BASE untouched); SYSTEM shrinks 100→46 MB, so browser-class applets alongside the game are the casualty; no reboot needed on New 3DS. |
| Q3 shaders: 1–3 stages typical, ≤6 TEV available | **Confirmed with a better model:** TEV = 6 stages/draw, 3 textures/draw; multi-stage Q3 shaders = multiple draws + the (complete) GL blend unit. DEGRADES concentrates in `tcGen environment`, `tcMod turb`, `alphaGen portal`. |
| Lightmaps = texture × lightmap × vertex colour in TEV | **VERIFIED expressible in one draw.** |
| Dynamic lights capped, nearest-first | **Right policy; mechanism is modulation draws, not PICA's 8-light engine.** |
| ETC1/ETC1A4 texture policy | **Formats VERIFIED;** add per-class exceptions (UI/glow alpha) and count ETC1 *encode* time in load, not just bytes in RAM. |
| Framebuffer/VRAM a §4.4 measurement | **Closed by arithmetic:** stereo worst case ≈1.76 MiB of 6 MiB. Not a constraint. |
| ~6.4 GB/s bandwidth (audit) | **UNVERIFIED — remove or label as estimate; gate in ms/overdraw instead.** |
| Stereo ≈ doubles render share; §4.4 decision point | **Model confirmed;** on plan's own mono budget, stereo locked-30 needs mono GPU ≲7 ms. ioQuake3DS is *not* a stereo precedent (wide mode only, stereo disabled in code). |
| Threaded renderer per ioQuake3DS precedent | **VERIFIED in source:** render thread core 2, prio 0x18, 2–3 MB stack, LightEvent handoff. But its GL layer is picaGL, not citro3d — structure transfers, code largely doesn't. |
| NDSP 24 voices, allocator as designed | **VERIFIED.** Plus free per-channel biquad filtering; minus any reverb; positional audio is CPU-computed mixes. |
| 2 music decode streams; ≤1.5 ms audio line | **Plausible ESTIMATE, publicly unmeasured.** Measure via dropped-frame counter + thread time in Phase 1 (R9 test). |
| Sound cache ≤24 MB | **Safe but oversized;** ~6 min of PCM16 effects. DSP-ADPCM or measurement likely frees 10+ MB for textures. |
| Loads ≤30 s from SD | **Gate is about zip + texture conversion CPU, not SD MB/s** (for which no primary figure exists). Split the load timing in Spike C. |
| C-Stick look, gyro in aim mode, touch palette | **All API-supported (VERIFIED).** C-Stick needs IRRST init + its own sensitivity/deadzone settings; gyro axis mapping needs a hardware check (libctru issue #491); touch is single-point resistive — big targets. |
| Quad-core headroom (implicit anywhere) | **Correct the mental model:** 1 full app core (0) + 1 full extra core (2, RSF-gated) + a timeshare of the syscore (1) + core 3 reserved. |

### Open items this stream could not close (for the record)

1. No published stereo-vs-mono measurement, SD throughput figure, or MP3-decode cost for this hardware exists in primary sources — all three are Spike/Phase-1 measurements by design.
2. DMP's “5-stage TEV” vs citro3d's 6 stages — unresolved in the literature; immaterial because texture units (3/draw) bind first.
3. ioQuake3DS's `maxTextureSize = 256` — picaGL limit or porter choice, UNVERIFIED from the repo (picaGL not vendored).
4. Exact SYSTEM-region casualties under APPMEMTYPE 7 beyond “large applets” — documented qualitatively, not as an exhaustive service list on 3dbrew.

---

## Sources

**Local clones (read as code)** — `downloads/stream5/` (see §0 table):
libctru `libctru/include/3ds/gpu/enums.h`, `ndsp/ndsp.h`,
`ndsp/channel.h`, `services/hid.h`, `services/irrst.h`,
`services/apt.h`, `thread.h`, `gfx.h`; citro3d `source/texenv.c`,
`source/texture.c`, `source/framebuffer.c`, `include/c3d/light.h`,
`include/c3d/texenv.h`; ioQuake3DS `code/ctr/ctr_glimp.c`,
`code/ctr/ctr_input.c`, `cia.rsf`.

**Web primary sources**

- 3dbrew, Memory layout (APPMEMTYPE table; VRAM/FCRAM regions) — https://www.3dbrew.org/wiki/Memory_layout
- 3dbrew, Configuration Memory (APPMEMTYPE/APPMEMALLOC) — https://www.3dbrew.org/wiki/Configuration_Memory
- 3dbrew, Hardware (PICA200 @268 MHz, 6 MB VRAM, DSP, New 3DS cores/L2) — https://www.3dbrew.org/wiki/Hardware
- 3dbrew, Multi-threading (CreateThread, processor IDs, priorities, APT CPU time limit) — https://www.3dbrew.org/wiki/Multi-threading
- 3dbrew, Filesystem services (FSUSER command set) — https://www.3dbrew.org/wiki/Filesystem_services
- libctru Doxygen: NDSP channel header — https://libctru.devkitpro.org/channel_8h.html ; HID header — https://libctru.devkitpro.org/hid_8h.html ; FS header — https://libctru.devkitpro.org/fs_8h.html
- PICA200 specification summary (DMP figures: 800 Mpixel/s @200 MHz, TEV, combiner buffer) — https://en.wikipedia.org/wiki/PICA200
- citro3d texture system / TexEnv (6 stages) — https://deepwiki.com/devkitPro/citro3d/5.1-texture-system ; https://deepwiki.com/rust3ds/citro3d-rs/2.4-texture-environment-and-textures
- ioQuake3DS (GameBrew: v1.2.0 threaded rendering + 800px wide mode, New 3DS only) — https://www.gamebrew.org/wiki/IoQuake3DS ; releases — https://github.com/masterfeizz/ioQuake3DS/releases
- Q3 Shader Manual rev. 12 (id Software, 1999) and Q3Map2 stage directives — https://jkhub.org/mapping/q3map2/stage-directives.html
- ctrmus (mpg123 on 3DS) — https://www.gamebrew.org/wiki/Ctrmus_3DS ; https://github.com/deltabeard/ctrmus
- libctru issue #491 (gyro/accel axis report) — https://github.com/devkitPro/libctru/issues/491
