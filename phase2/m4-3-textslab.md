# JK M4-3 TEXT-SLAB lane — static analysis (Dec 4, 2026)

**Scope:** analysis only. No code was edited, nothing was built, no
Azahar run was made. Sources read in full: `gl-layer/src/gl_core.c`,
`gl_texture.c`, `gl_draw.c`, `gl_state.c`, `gl_stubs.c`,
`jka_gl_internal.h`, `gl-layer/shader/vshader.pica`; the installed
citro3d headers (`/opt/devkitpro/libctru/include/c3d/*.h`,
`3ds/gpu/enums.h`) **and the citro3d source tree the toolchain was
built from** (`~/workspace/toolchain/src/citro3d/source/{base,
texenv,effect,texture,fog}.c`); rd-vanilla `tr_image.cpp`,
`tr_shader.cpp`, `tr_shade.cpp`, `tr_backend.cpp` and rd-common
`tr_font.cpp` in `phase2/m4/`; the M4-3 census log
(`scratch/azahar-m4/evidence-20261204-163259/m4boot.log`); and the
prior audits cited inline.

**Question:** census submit #14 (168 verts, tex 2083 = 256×128 font
page, retained-CPU-copy mean (1,1,1,0.124), col0 ≈ (0.80,0.80,0.80,
0.80), texEnv MODULATE, blend SRC_ALPHA / ONE_MINUS_SRC_ALPHA,
aTest 0, depthTest 0) is textbook-correct at submit time, yet on
hardware the glyphs render as solid text-colour slabs with faint
glyph ghosts. Where does the alpha die?

---

## 0. Verdict in one paragraph

**No binary alpha-kill exists in the layer's TEV, blend, vertex, or
shader paths — each is exonerated at source level below (§1–§4),
including against the citro3d source the calls land in.** One
defect **is convicted, file/line and log-proven (§5): the font
texture is built as a 5-level mipmapped texture even though the
renderer explicitly registered it NoMip, because the layer decides
`wantMips` from the texture slot's *default* min filter at
TexImage time, and the renderer's later `GL_LINEAR` set has no
demotion path — and `jkaTexReassert` re-pins `maxLevel=4` on every
bind.** On PICA200 the param word carries only three filter bits
(mag / min-within-level / mip-interpolation — `m3-gpu-config-audit.md`
§"Filter mapping", `3ds/gpu/enums.h:8-12`); *level selection is
governed by `lodParam.maxLevel`*, so a NoMip-intended texture with
maxLevel 4 is mip-sampled at menu scale whether or not its GL min
filter says LINEAR. That puts box-averaged, coverage-diluted alpha
in the glyph path — the only mechanism found that is (a) specific
to the font's texture class, (b) *attenuating* rather than binary,
matching the photo's faint glyph ghosts, and (c) provably present.
Whether mip attenuation **alone** accounts for the slab's full
solidity is *not* proven by static analysis (the honest LOD
arithmetic in §5.3 lands at LOD ≈ 2, which predicts badly degraded
text, not a perfect slab); §6 ranks the two remaining blind spots
that could supply the rest, each with the exact discriminator, and
§7 gives the fix for the convicted defect plus the one-run probe
that settles the remainder. The fix in §7.1 is worth landing on its
own merits regardless: it makes the layer honour NoMip, which is
currently violated for **every** texture the renderer uploads
exactly once under a non-mipmap filter (fonts, lightmaps, 2D art) —
the same class as every other texture in the census frame.

---

## 1. TEV / combiner — EXONERATED (source level)

`tevStage()` (`gl_core.c:541-592`), MODULATE arm
(`gl_core.c:584-588`):

```c
C3D_TexEnvSrc(&env, C3D_Both, prevSrc, texSrc, GPU_PRIMARY_COLOR);
C3D_TexEnvFunc(&env, C3D_Both, GPU_MODULATE);
```

with `prevSrc = GPU_PRIMARY_COLOR` for stage 0
(`gl_core.c:545-546`). `C3D_Both` writes the same source triple into
both `srcRgb` and `srcAlpha` (citro3d `c3d/texenv.h:49-65`), and —
the step that decides whether "MODULATE" multiplies *texture alpha*
or something else — the operands come from `C3D_TexEnvInit`
(`c3d/texenv.h:31-41`), which the layer calls first
(`gl_core.c:548`): `opAll = 0`. Operand 0 is
`GPU_TEVOP_RGB_SRC_COLOR` for RGB and `GPU_TEVOP_A_SRC_ALPHA` for
alpha (`3ds/gpu/enums.h:331,352`). So the emitted stage 0 is, in
full:

- RGB = PRIMARY.rgb × TEXTURE0.rgb
- Alpha = PRIMARY.a × TEXTURE0.a

That is exactly GL MODULATE. No constant source, no
`GPU_CONSTANT`, no operand mix-up, no place where texture alpha is
replaced by 1.0 in this arm. (The arms that *do* touch alpha
specially — DECAL alpha = REPLACE(previous), GL_ADD alpha =
MODULATE — are not the census state; texEnv is 0x2100 MODULATE.)

Downstream stages cannot rescue or kill it:

- Stage 1 (`tevStage(1,1)`, `gl_core.c:662`): for the glyph submit
  the renderer takes the single-bundle path
  (`tr_shade.cpp` `RB_IterateStagesGeneric`: `bundle[1].image == 0`
  → non-multitexture branch), and unit 1's `tex2d` was disabled at
  renderer init (`tr_init.cpp:1202-1206`: select unit 1, Disable
  TEXTURE_2D, back to unit 0) and is never re-enabled in a menu
  frame. `usable` is therefore false and stage 1 is emitted as
  REPLACE(`GPU_PREVIOUS`) passthrough (`gl_core.c:549-556`).
  **Caveat — blind spot, not exoneration:** the census logs unit 0
  only. Stage 1's actual state at submit #14 has never been logged;
  it is suspect S2 in §6 with its discriminator.
- Stages 2–5 are forced to REPLACE(`GPU_PREVIOUS`) on every emit
  (`gl_core.c:664-675`).
- Fog: `fogEmit()` runs on every emit; with `jkaState.fog` false it
  programs `GPU_NO_FOG` (and citro3d's `C3D_FogGasMode`,
  `toolchain/.../fog.c:37-47`, writes fog/gas bits only — it does
  not touch the TEV previous-buffer masks, which stay at their
  `C3D_Init` value 0, `base.c:116`). No stage sources
  `GPU_PREVIOUS_BUFFER`, so the update-buffer word is inert here.
- citro3d emission itself is faithful: `C3D_SetTexEnv` memcpys the
  struct into `ctx->texEnv[id]` and sets the dirty flag
  (`texenv.c:15-27`); `C3Di_TexEnvBind` writes the struct words
  verbatim (`texenv.c:41-45`); `C3Di_UpdateContext` emits every
  flagged stage at draw time (`base.c:269-277`). There is no
  citro3d-side rewrite of sources/operands/funcs.

The layer's own vertex shader is a pure passthrough for colour
(`vshader.pica`: `mov outclr, incol`), so no layer shader forces
fragment alpha either.

**Residual honesty note:** all of the above proves what the code
*programs*, i.e. what the emitted words must be *if* `emitState`
ran for submit #14 and citro3d's dirty flags survived to the draw.
The emitted TEV words for a glyph submit have never been captured
(the floor lane's row-3 spec, `advance/floor-row3/row3-spec.md`
R4, makes the same point for the harness). That gap is suspect S1
in §6 — it is a *verification* gap, not a code defect found.

## 2. Blend-factor translation — EXONERATED

`emitState` (`gl_core.c:637-642`):

```c
C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
               mapBlendFactor(jkaState.blendSrc, 0), mapBlendFactor(jkaState.blendDst, 0),
               mapBlendFactor(jkaState.blendSrc, 1), mapBlendFactor(jkaState.blendDst, 1));
```

`mapBlendFactor` (`gl_core.c:412-428`) maps GL_SRC_ALPHA →
GPU_SRC_ALPHA and GL_ONE_MINUS_SRC_ALPHA →
GPU_ONE_MINUS_SRC_ALPHA identically for the colour and alpha
factor slots; its only alpha-specific case is
GL_SRC_ALPHA_SATURATE → GPU_ONE on the alpha side (per GL spec),
and its default arm (GPU_ONE) is unreachable for #14's factors
(both are in the switch). This matches GL semantics: plain
`glBlendFunc` applies one factor pair to both equations unless
BlendFuncSeparate is used, and rd-vanilla's `GL_State`
(`tr_backend.cpp:211ff`) issues exactly one `qglBlendFunc` for the
font stage's GLS bits (SRC_ALPHA / ONE_MINUS_SRC_ALPHA, from the
generated 2D shader at `tr_shader.cpp:3517-3521`).

citro3d side: `C3D_AlphaBlend` packs the four factors verbatim
into `e->alphaBlend` and sets the blend-enable byte (0x0100) in
`fragOpMode` (`effect.c:71-77`); `C3D_FragOpMode
(GPU_FRAGOPMODE_GL)` — called once in `jkaBackend_Init`
(`gl_core.c:298`) — writes different bytes of the same word
(`effect.c:85-90`), so the two calls compose rather than clobber.
`C3Di_EffectBind` emits `GPUREG_BLEND_FUNC ← e->alphaBlend` and
`GPUREG_COLOR_OPERATION` masked from `fragOpMode` (`effect.c:
99-114`). `C3D_ColorLogicOp` is never called by the layer, and in
GL frag-op mode the logic-op word is not the active path. No
ONE/ZERO-class substitution exists anywhere in this chain: with
blend on and these factors, a fragment whose TEV alpha is the
texture coverage *must* blend by that coverage.

## 3. Per-vertex colour / texcoords — EXONERATED

Renderer side (stock, and the census col0 agrees): the font shader
is the generated LIGHTMAP_2D shader (`RE_RegisterShaderNoMip` →
`R_FindShader(..., lightmaps2d, ..., qfalse)`,
`tr_shader.cpp:3604-3618, 3513-3521`): rgbGen CGEN_VERTEX,
alphaGen AGEN_VERTEX, stateBits SRC_ALPHA/ONE_MINUS_SRC_ALPHA +
DEPTHTEST_DISABLE — matching the census line for #14 field for
field. `ComputeColors` (`tr_shade.cpp:1462-1465, 1573-1576`) copies
`tess.vertexColors` into `svars.colors` *including* component 3
(the CGEN_VERTEX memcpy carries alpha; the AGEN_VERTEX arm is
explicitly a no-op when rgbGen already copied it). The vertex
colours themselves are per-glyph uniform: `RB_StretchPic`
(`tr_backend.cpp:1113ff`) stamps `backEnd.color2D` (set by
`RB_SetColor` from the UI's SetColor) onto all four corners of
every glyph quad. So "only vertex 0 is logged" is not hiding
per-glyph alpha variation: within the batch, alpha varies only
*between* quads (per label colour), never within one, and never
carries glyph coverage — coverage was never supposed to come from
the vertices.

Layer side: both fetch paths preserve component 3 —
generic `fetchVertex` (`gl_draw.c:178`: `col[3]` from the colour
array, normalised, defaulting to 1.0 only when the array has
< 4 components; the renderer's pointer is size 4) and fast
`fetchVertexFast`/`fetchVertexFast1U` (`gl_draw.c:289,317`:
`col[3] = jkaUbyteNorm[c[3]]`). The glyph batch satisfies the fast
layout (the same layout the harness world batches use, which draw
textured on hardware), so it takes the fast path — the identical
code that delivers world vertex colours correctly. Texcoords take
the same memcpy (`gl_draw.c:296-303`); `tcMaybeSwap` is off by
default (`gl_draw.c:74-85`). A tc/fetch corruption here would hit
the proven world path identically; nothing font-specific exists in
this leg. (The batch's tc *ranges* have never been logged for the
menu frame — STATELOG exists but was never armed there. Cheap to
add to the probe, §7.2, but prior is low for the reason just
given.)

## 4. GPU-side texture copy — EXONERATED as far as static analysis reaches

The upload route for tex 2083: `RE_RegisterShaderNoMip` →
`R_FindShader` → `R_FindImageFile(name, mipmap=qfalse,
allowPicmip=qfalse, GL_CLAMP)` (`tr_shader.cpp:3502`) →
`R_CreateImage` → `Upload32` non-mipmap arm
(`tr_image.cpp:696-700`): a **single** `qglTexImage2D(level 0,
GL_RGBA, GL_UNSIGNED_BYTE)` followed by
`TexParameterf(MIN_FILTER, GL_LINEAR)` + `(MAG_FILTER, GL_LINEAR)`
(`tr_image.cpp:745-746`). In the layer, that TexImage2D goes
through `convertPixels` (RGBA8 branch — already exonerated, and
the census mean (1,1,1,0.124) is read *from the retained copy it
produced*, so the copy demonstrably holds white RGB + coverage
alpha) → `texBuild` → `uploadStagedLevel` per level
(`gl_texture.c:639`) → `C3D_TexLoadImage`, which for linear-memory
textures is a plain memcpy of exactly the level's byte count
(`toolchain/.../texture.c:139-150`), and `C3D_TexFlush` flushes the
full total size (`texture.c:230-234`). `C3Di_SetTex` emits the
struct's `dim/param/lodParam/data` verbatim (`texture.c:242-272`).

Format: `texBuild` allocates `GPU_RGBA8` (`gl_texture.c:610-618`)
— a real alpha format; nothing in the font's path selects RGB565
(that choice is made inside `convertPixels` from the caller's
format/type pair, and the caller passes RGBA/UBYTE). A 565 GPU
copy would also have destroyed RGB, which the photo contradicts
(the slab *is* the text colour, modulated by white texture RGB).

Byte-order/channel-rotation theories are dead on the same
evidence that killed them in Build 13: any rotation that put a
non-alpha channel into the sampler's alpha slot puts alpha (255
for every opaque JPEG) into a colour slot — the splash (alpha 255
throughout) drew with correct colours on hardware in M4-2, and
world textures draw with correct colours in the harness. The font
page is the *only* menu texture whose RGB is uniform, which is
precisely why an alpha-only fault is visible on it and invisible
on everything else — that cuts both ways: it also means **no
other hardware witness in the menu frame can exonerate the GPU
copy's alpha**, because every other texture either has alpha ≈ 1
(opaque art, splash) or alpha that merely modulates an already
dark texture. The one comparison that does exist: at census time
the splash's texture (2056) sits in **VRAM with levels=1**
(m4boot.log line 948) while the font sits in **linear-mipmap with
levels=5** (line 289) — see §5.

What static analysis *cannot* do is read GPU memory back. The
floor lane's TEXLIVE proved CPU-readable texture memory matches
the upload record for a linear-mipmap RGBA8 texture (2097) on
hardware — same storage class as 2083 — which is why a
content-corruption theory for the font's GPU copy ranks low. The
font's own levels have never been checksummed on device; the probe
in §7.2 closes that too.

## 5. CONVICTED — the NoMip font is built (and permanently kept) as a mipmapped texture

### 5.1 The chain, file/line

1. rd-vanilla's intent is unambiguous: fonts register through
   `RE_RegisterShaderNoMip` (`tr_font.cpp:1072`), and the image is
   created with `mipmap=qfalse`; `Upload32`'s non-mipmap arm sets
   MIN_FILTER = GL_LINEAR *after* the upload
   (`tr_image.cpp:745-746`).
2. The layer creates every texture slot with the GL default min
   filter: `t->minFilter = GL_NEAREST_MIPMAP_LINEAR`
   (`gl_texture.c:105`, in `texFind`).
3. `jkaGLTexImage2D` level 0 decides the build from the filter
   value **at that instant**: `texBuild(t,
   filterIsMipmap(t->minFilter))` (`gl_texture.c:825`). At font
   upload time the renderer's GL_LINEAR set has not happened yet
   (it is issued by `Upload32` *after* `qglTexImage2D` returns), so
   `wantMips = 1`: the font is allocated with
   `C3D_TexInitMipmap` and a full box-downsampled chain is
   generated and uploaded (`gl_texture.c:605-660`; `downsample`
   at :517 averages all four channels straight — correct for
   coverage, which is why the *content* of the mips is not the
   problem; their *existence in the sample path* is).
4. The renderer's subsequent `TexParameterf(MIN_FILTER,
   GL_LINEAR)` reaches `texParamCommon` (`gl_texture.c:858-867`),
   which only ever *promotes* (non-mip → mip rebuild when the new
   filter is a mipmap filter). A demotion — mipmapped allocation,
   new filter non-mipmap — falls to `texApplyParams(t)`, which
   rewrites only the param word (wrap/filter bits + border,
   `gl_texture.c:571-599`). The allocation, `t->mipmapped`,
   `t->allocLevels`, and the C3D_Tex `maxLevel` are never revised.
5. Worse, `jkaTexReassert` runs before **every** bind
   (`gl_core.c:650-659`) and re-pins
   `tex->maxLevel = allocLevels - 1` (= 4 for the font) from the
   layer's records (`gl_texture.c:232-247`). Even a hypothetical
   later correction of the struct would be overwritten at the
   next submit.

Log proof (Azahar census run, m4boot.log): line 288-295 —
`texture 2083: 256x128 fmt=RGBA8 storage=linear-mipmap …
levels=5`, with all five levels uploaded. The same line pattern
holds for every other once-uploaded texture in the frame
(2080–2096). This is not font-specific coding; it is a
layer-sequencing defect that the font is the most damaging victim
of, because the font is the one texture whose *entire information
content* is alpha coverage at small sampling scales. (The same
observation was already recorded for the flip audit —
`m4-3-flipscope.md` H5 notes "even 'non-mipmapped' images
(splash, fonts, lightmaps) are initially built with a generated
mip chain" — but it was filed there as orientation-neutral and
never connected to the slab.)

### 5.2 Why maxLevel, not the filter bits, decides

The PICA200 texture param word has exactly three filter bits —
mag (bit 1), min-within-level (bit 2), mip-interpolation (bit 24)
(`3ds/gpu/enums.h:8-12`; `m3-gpu-config-audit.md` §"Filter
mapping": "min=LINEAR (bilinear within a level) + mip=LINEAR
(linear between levels) is trilinear; there is no [fourth bit]").
Level *selection* is a function of the fragment's texel footprint
clamped to `[minLevel, maxLevel]` in `lodParam` — the field
citro3d sets from the allocation (`C3D_TexInit` → maxLevel 0 vs
`C3D_TexInitMipmap` → `C3D_TexCalcMaxLevel`, `c3d/texture.h:
109-122`) and the field `jkaTexReassert` rewrites. There is no
GL-style "MIN_FILTER=LINEAR disables mip sampling" switch in the
param word. A texture the layer built with maxLevel 4 **will** be
sampled from its mip chain at any minification, whatever
`texApplyParams` later wrote into the filter bits.

**Consequence for a prior conclusion:** Build 14's FLOORDIAG —
described in `work-log.md` (Build 14 entry) and
`m3-floorhunt-build15.md` as forcing tex 2097 "to the layer's
non-mipmap configuration" *in `texApplyParams`* — changed only
the param word, never `maxLevel`/allocation. By the mechanics
above it cannot have disabled mip sampling, so its "floor
unchanged ⇒ LOD/mip path exonerated" inference is **not
supported by that experiment** (whatever else the floor hunt
proved stands; this lane only re-opens the inference, for the
font and in principle for 2097). Any future "force non-mipmap"
experiment must force the *allocation* (maxLevel), not the
filter.

### 5.3 What this mechanism predicts — and its honest limit

Menu geometry: vid 400×240 (`m4/platform3ds/sys_3ds_window.cpp:
30-31`), UI ortho 640×480 (`RB_SetGL2D`, `tr_backend.cpp`) →
panel scale ×0.625 (x) / ×0.5 (y). A glyph quad samples its cell
of the 256×128 page: t-span ≈ glyph height in texels (anewhope
cells are tens of texels) over ≈ 8–12 panel px → footprint ≈
2.5–4 texels/px in t, ≈ 2–3 in s (the tilted framebuffer swaps
which panel axis carries which, not the magnitudes). LOD ≈
log2(max footprint) ≈ 1.3–2.0; the font's mip filter is
GPU_NEAREST (`texApplyParams` GL_LINEAR arm: `mip = GPU_NEAREST`,
`gl_texture.c:580`), so the sampler takes level 1–2 wholesale.

At level 2 the page is 64×32: a glyph cell is a handful of texels,
its strokes sub-texel, and each screen pixel's alpha is a
box-average of ~16 level-0 texels — coverage contrast collapses
toward the cell mean. Per-glyph quads then paint as
nearly-uniform, coverage-*tinted* rectangles: adjacent glyphs
merge into a slab (uniform within a quad, because the quad samples
so few level-2 texels with LINEAR within-level filtering), and the
per-letter differences in cell-mean coverage (E vs I vs T) show
through as faint glyph ghosts. This is the only mechanism in the
whole trace that produces *attenuated-but-present* coverage, and
attenuation is what the photo shows (verdict §5: "only vestigial
seams" / faint ghosts — coverage is not 100% absent).

**Limit, stated plainly:** LOD ≈ 2 arithmetic predicts *badly
degraded, blotchy* text with alpha varying roughly 0–0.6 across a
glyph — it does not by itself predict the near-total uniformity
the photo's EXIT crop suggests. Either the effective LOD on
hardware is deeper than the Azahar-side geometry arithmetic
suggests (e.g. the actual glyph scale the UI uses is smaller than
assumed here — the UI's font scale for menu items was not traced
to a number in this lane), or a second mechanism from §6
compounds it. The §7.2 probe is designed to measure the effective
LOD directly rather than argue it. **The §5.1 defect is convicted
regardless** — it is a proven violation of the renderer's NoMip
contract, in the exact texture class at issue — but this lane
does not claim it is proven to be the *whole* slab.

## 6. Ranked suspects (what remains, and what settles each)

### S1 — Emitted-words divergence at the glyph submit (verification gap; prior: low)

Everything in §1–§2 is what the code *must* emit if `emitState`
ran for #14 with the census state and citro3d's dirty flags
(`C3DiF_TexEnv(id)`, `C3DiF_Effect`, `C3DiF_Tex(i)`) survived to
`C3Di_UpdateContext`. `jkaSubmitInternal` skips `emitState` when
its memcmp says nothing changed (`gl_core.c` `jkaSubmitInternal`),
and no build has ever dumped the GPU command words for a menu
submit (the floor lane hit the identical gap: `advance/floor-
row3/row3-spec.md` R1/R4/R6).
**Discriminator:** the row-3 spec's Tier-1 CMDDUMP, armed on the
menu frame instead of the floor batch — snapshot the command
buffer around submit #14's draw and decode `GPUREG_TEXENV0_*
`(source/operand/combiner/color/scale), `GPUREG_BLEND_FUNC`,
`GPUREG_COLOR_OPERATION`, `GPUREG_TEXUNIT0_*` (incl. lodParam).
Expected-correct values are fully specified by §1/§2/§5 (stage 0:
srcs PRIMARY,TEXTURE0,PRIMARY for both halves; operands 0;
funcs MODULATE/MODULATE; blend ADD/ADD with SRC_ALPHA,
ONE_MINUS_SRC_ALPHA in both factor pairs; texunit0 lodParam
maxLevel — see §5 — currently 4). Any word that differs convicts
its leg directly; all-correct words close the last verification
gap and push the fault below the command buffer (GPU texture
cache / sampling), which no current instrument reads.

### S2 — TEV stage 1 not passthrough at submit #14 (blind spot in the census; prior: low)

§1 argues stage 1 *should* be passthrough (unit-1 tex2d disabled
at init, single-bundle stage). But the census never logged
`tex2d[1]`, `jkaTexDebugBoundName(1)`, or `texEnvMode[1]`, and
`tevStage(1,1)` will emit a real MODULATE against TEXTURE1 if
`jkaState.tex2d[1] && jkaTexBoundHasImage(1)` ever holds at that
submit (e.g. a stale enable + stale bound image from an earlier
multitexture consumer in the same session). A stage-1 MODULATE
against a texture with near-constant alpha ≈ 1 and dark RGB would
not slab the text by itself, but one against a texture whose
alpha is small/odd would compound §5.
**Discriminator:** extend the census line with unit-1 fields
(bound name, tex2d[1], texEnvMode[1], and that texture's mean via
the existing `jkaTexDebugMean`). One line settles it; no new
machinery.

### S3 — GPU texture-cache staleness for the font's address (prior: very low)

`C3Di_UpdateContext` clears the texture cache (TEXUNIT_CONFIG
bit 16) only when a Tex dirty flag was processed (`base.c:
227-245`). The font is bound on effectively every menu frame, so
its flag is processed constantly; and TEXLIVE-class evidence says
linear texture memory is correct. Listed for completeness
because it is the one sampling-stage fault no instrument in the
project can currently see (row-3 spec R2).
**Discriminator:** the same CMDDUMP as S1 — if the emitted
TEXUNIT_CONFIG for #14 lacks the bit-16 cache-clear write on the
frame's first font bind, this stays alive; if present (expected),
drop it.

### Exonerated and not re-listed

convertPixels / RGBA8 byte order (§4); blend translation (§2);
TEV MODULATE construction (§1); vertex alpha + tc fetch (§3);
vertex shader (passthrough); 565 selection (§4); caller mip
levels (the font's `Upload32` non-mipmap arm uploads level 0
only — the chain on tex 2083 is entirely layer-generated, which
is §5, not a caller-chain fault); `downsample` content (straight
4-channel box average, `gl_texture.c:517-560` — the mips' *alpha
content* is correct; only their use is wrong); row flip
(per-level consistent, `m4-3-flipscope.md` H1 — and a flip fault
mirrors glyphs, it does not fill them).

## 7. Fix design (for §5) + probe design (for §6)

### 7.1 Fix — make the layer honour a non-mipmap min filter, whenever it is set

The root error is deciding `wantMips` from a *provisional*
filter. Two-layer fix, both in `gl_texture.c`, no rd-vanilla
changes, no behaviour change for textures whose final filter is a
mipmap filter:

1. **Demote on filter change (the direct fix).** In
   `texParamCommon`'s GL_TEXTURE_MIN_FILTER arm
   (`gl_texture.c:858-867`), mirror the existing promote branch:
   if the texture `hasImage && t->mipmapped &&
   !filterIsMipmap(newFilter)`, rebuild with `texBuild(t, 0)`
   from the retained CPU copy (which is exactly what the promote
   branch already trusts). The rebuild allocates VRAM-first,
   levels=1, maxLevel=0 — the splash's proven-good configuration
   (m4boot.log line 948) — and re-uploads level 0 through the
   same staged path (flip included, so orientation is unchanged).
   Cost: one rebuild per texture at load time (the renderer's
   pattern is TexImage → set filters, exactly once), zero
   per-frame cost. This alone fixes fonts, lightmaps, and every
   2D art texture, and also fixes the *latent* half of the same
   bug for any texture whose first upload happens under the
   default filter but whose final filter is non-mipmap.
2. **Stop re-pinning the wrong maxLevel.** With (1) in place,
   `jkaTexReassert`'s `maxLevel = allocLevels - 1` becomes
   correct by construction (allocLevels is 1 for demoted
   textures). No change needed there — but the fix's test must
   assert the reasserted value, because reassert is the last
   writer before bind.
3. **(Optional, defence in depth) default-filter change:** do
   *not* change the slot default (`GL_NEAREST_MIPMAP_LINEAR` is
   the GL default and world textures rely on the current
   promote-at-upload behaviour for their caller chains — cf. tex
   2087's caller levels in the census log). The demote branch is
   the surgical fix; changing the default would re-litigate the
   world path for no benefit.

Expected result if §5 is the whole story: menu text renders with
level-0 coverage — glyphs legible, blend by true coverage, ghosts
gone. If §5 is only a contributor, text improves measurably
(sharper, higher-contrast glyphs) but a residual slab remains —
which is itself the verdict on §6, obtained from the same run.

### 7.2 Probe — one M4 run that settles §5's sufficiency and §6

Build on the §7.1 fix, census-armed as in M4-3, with three
additions, all in the existing instrumentation style:

1. **Census extension (settles S2, prices §5):** for the glyph
   submit only (bound name == the font's, or simply for every
   census line): append `tex1=<name> tex2d1=<0/1>
   texEnv1=0x<mode> mean1=(…)` and the unit-0 texture's
   `allocLevels` + current `minFilter`. Pre-fix vs post-fix logs
   must show the font's allocLevels go 5 → 1.
2. **LOD witness (settles §5.3's open arithmetic):** before the
   fix is applied, one diagnostic run with the font's chain
   *painted by level* — the flipscope spec's B3 pattern
   (`m4-3-flipscope.md` §6.1 "Mip level paints") applied to a
   test texture drawn at glyph size through the same 2D path, or
   simpler: a one-off build in which `downsample` is replaced for
   the font's texture only by solid per-level colours (L1 red,
   L2 green, L3 blue, L4 white) via the existing TEXSUM-style
   name gate. The colour Nate's photo shows the label area in
   *is* the effective LOD, read directly, no arithmetic. (This is
   a diagnostic build only; the colour hack never ships.)
3. **CMDDUMP-lite (settles S1/S3):** if (1)+(2) leave any doubt
   — i.e. post-fix text still slabs, or the level-paint run shows
   LOD 0–1 while slabs persist — implement the row-3 spec's
   Tier-1 capture for the menu frame and diff the emitted words
   against the expected values listed in §6/S1.

**Decision table for the run:**

| Observation | Conclusion |
|---|---|
| Post-fix (allocLevels=1) text legible | §5 was the whole slab. Close the lane; keep the demote fix. |
| Level-paint run shows labels in L2+ colours pre-fix | Effective LOD confirmed deep; §5 mechanism confirmed as operative (fix still required). |
| Level-paint shows L0/L1 colours but slabs persist pre-fix | §5 is *not* the operative mechanism despite being a real defect; go straight to CMDDUMP (S1) with S2's census fields already in hand. |
| Post-fix text improved but still slabbed | Compounding mechanism exists; CMDDUMP (S1) is the next and only step — TEV/blend words vs §6's expected values. |

---

## Appendix — key evidence index

- Census submit #14: m4boot.log line 974 (and repeats).
- Font built mipmapped: m4boot.log lines 288–295
  (`storage=linear-mipmap … levels=5`); contrast splash tex 2056
  at line 948 (`storage=VRAM … levels=1`).
- Slot default filter: `gl_texture.c:105`. wantMips decision:
  `gl_texture.c:825`. No demote path: `gl_texture.c:858-867`.
  Reassert pins maxLevel: `gl_texture.c:232-247`, called from
  `gl_core.c:650-659`.
- Renderer NoMip intent: `tr_font.cpp:1072`,
  `tr_shader.cpp:3502, 3604-3618`, `tr_image.cpp:696-700,
  745-746`.
- TEV MODULATE: `gl_core.c:541-592` + citro3d `c3d/texenv.h:
  31-65`, `3ds/gpu/enums.h:331,352`, toolchain `texenv.c:15-45`,
  `base.c:269-277`.
- Blend: `gl_core.c:412-428, 637-642`; toolchain `effect.c:
  71-114`.
- Vertex path: `tr_backend.cpp:1113ff` (StretchPic),
  `tr_shade.cpp:1462-1465, 1573-1576`, `gl_draw.c:178, 289,
  317`, `vshader.pica` (passthrough).
- Filter-bit budget / LOD governance: `m3-gpu-config-audit.md`
  §"Filter mapping"; `3ds/gpu/enums.h:8-12`; `c3d/texture.h:
  109-122`.
- FLOORDIAG's param-only force: `work-log.md` Build 14 entry;
  `m3-floorhunt-build15.md` (FLOORDIAG paragraphs).
- Emitted-words gap (shared with floor lane):
  `advance/floor-row3/row3-spec.md` R1/R4/R6 and its Tier-1
  CMDDUMP design.
