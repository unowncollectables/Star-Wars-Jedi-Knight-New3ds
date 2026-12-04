# Night shift F1 — the academy5 floor shader, exactly

Question: which shader (explicit `.shader` script or implicit) do the
academy5 floor faces (`textures/rift/floor1b`, GL tex 2097) use, what
are its stages as rd-vanilla's shader parser builds them, and how do
they differ from the shader on the corridor walls that render clean?

**Verdict up front: there is no shader-script difference to find.
Neither the floor nor the wall has an explicit shader block — both
take the identical implicit two-pass lightmap path in
`R_FindShader`, producing stage-for-stage identical shaders. Every
stage property (map, tcGen, tcMod, rgbGen, alphaGen, blend) is the
same for floor and wall. The shader layer is exonerated as the
floor-noise discriminator; the only differences are the diffuse
image identity, per-face lightmap index, shader creation order, and
surface orientation — none of which is a stage property.**

---

## 1. No explicit block for floor1b — verified exhaustively (goes deeper than Lane A §5)

Lane A checked `shaders/rift.shader`. This lane extracted **every**
`.shader` file from **all four** paks and searched all of them:

- Shader scripts live under `shaders/*.shader` (not `scripts/`).
  Only `assets1.pk3` contains any: 68 files. `assets0/2/3.pk3`
  contain zero `.shader` files (full namelist scan).
- Extracted to `/tmp/f1/shaders/` (68 files). A block-name parse of
  all 68 files yielded 5,868 shader blocks.
- `textures/rift/floor1b`: **0 blocks, 0 mentions anywhere** (not
  even a `qer_editorimage` or a `map` reference).
- `rift.shader` itself defines 30+ `textures/rift/*` blocks
  (env_crystal, carvedwall, symbol1–12, newcolumn, stone_rim, …)
  but nothing for floor1b/floor1/floor2 — the plain rift floor
  textures were simply never given scripts by Raven.

So the BSP name `textures/rift/floor1b` resolves directly to the
image file, exactly as Lane A concluded — now proven against the
complete shader corpus, not just rift.shader.

## 2. The wall shader — also implicit (this is the new part)

BSP shader lump (`maps/academy5.bsp`, assets0.pk3; re-parsed this
lane, dshader_t = 72 B, 10 entries):

| idx | BSP shader name | surfaceFlags |
|---|---|---|
| 0 | `textures/yavin/temple_basicwall3` | 0 |
| 2 | `textures/rift/floor1b` | 0 |

The corridor walls that render clean are shader 0,
`textures/yavin/temple_basicwall3` (316 faces). Searched against the
same 5,868-block corpus: **`textures/yavin/temple_basicwall3` also
has no explicit block anywhere.** The control shader and the suspect
shader take the *same* code path. (BSP surfaceFlags are also
identical: 0 for both.)

## 3. The implicit shader, stage by stage

Path: `R_FindShader` (tr_shader.cpp, OpenJK rd-vanilla).
`FindShaderInShaderText` returns NULL for both names → falls to
`R_FindImageFile(name, mipRawImage=qtrue, …, GL_REPEAT)` (called
from tr_bsp.cpp:349 with the surface's lightmapNum/styles) → image
found for both → the branch taken is the final `else` ("two pass
lightmap"), because world surfaces have
`lightmapIndex[0] >= 0` (not LIGHTMAP_NONE / BY_VERTEX / 2D /
WHITEIMAGE).

Defaults come from `ClearGlobalShader` (tr_shader.cpp:99):
`memset(&stages,0,…)` → rgbGen field unset by the branch is
CGEN_IDENTITY where set below, alphaGen = 0 = **AGEN_IDENTITY**,
tcGen = 0 = **TCGEN_BAD** (resolved in FinishShader), numTexMods = 0.

### 3a. As constructed in R_FindShader (pre-FinishShader)

**Stage 0 — LIGHTMAP stage**
- map: `tr.lightmaps[lightmapIndex[0]]` (the face's lightmap page);
  `bundle[0].isLightmap = true`
- tcGen: TCGEN_BAD → FinishShader sets **TCGEN_LIGHTMAP**
- tcMod: none (numTexMods = 0)
- rgbGen: **CGEN_IDENTITY** ("lightmaps are scaled on creation")
- alphaGen: AGEN_IDENTITY (memset default, never overridden)
- blend: `stateBits = GLS_DEFAULT` = GLS_DEPTHMASK_TRUE only,
  **no blend bits** (opaque write)
- lightmap stage: **YES — this is the lightmap stage**

**Stage 1 — diffuse stage**
- map: the image itself (`textures/rift/floor1b` → floor1b.jpg)
- tcGen: TCGEN_BAD → FinishShader sets **TCGEN_TEXTURE**
  (the BSP drawVert st coords)
- tcMod: none
- rgbGen: **CGEN_IDENTITY**
- alphaGen: AGEN_IDENTITY
- blend: `stateBits |= GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO`
  i.e. **blendFunc GL_DST_COLOR GL_ZERO** (modulate framebuffer by
  diffuse — the classic lightmap×texture multiply)
- lightmap stage: no

Shader-level defaults for both: sort = SS_OPAQUE, no polygonOffset,
no deform, no sky, cull default, `lightmapStyle[0] = LS_NORMAL`.
Lightmap **styles**: every floor AND wall face in academy5 carries
`lightmapStyles = [0, 255, 255, 255]` (re-parsed this lane; 255 ≥
LS_UNUSED 0xfe), so FinishShader's style-duplication block computes
numStyles = 0 and adds **no** extra style stages for either shader.

### 3b. After FinishShader: CollapseMultitexture (what the backend actually draws)

`FinishShader` calls `CollapseMultitexture()` when stage count > 1.
For this exact stage pair it **succeeds**: stage 0 blend bits = 0,
stage 1 blend bits = SRC_DST_COLOR/DST_ZERO matches `collapse[1]`
{ blendA=0, blendB=GLS_DSTBLEND_ZERO|GLS_SRCBLEND_DST_COLOR,
env=GL_MODULATE }; rgbGen and alphaGen are identical across stages
(both CGEN_IDENTITY / AGEN_IDENTITY), satisfying the collapse
preconditions. The collapse swaps the lightmap into bundle 1
("make sure that lightmaps are in bundle 1") and clears the blend
bits. Final form, for **both** floor and wall:

**Single stage, numUnfoggedPasses = 1, shader.multitextureEnv = GL_MODULATE**
- bundle[0]: diffuse image, tcGen = **TCGEN_TEXTURE**, no tcMods
- bundle[1]: lightmap image, tcGen = **TCGEN_LIGHTMAP**, no tcMods
- rgbGen CGEN_IDENTITY, alphaGen AGEN_IDENTITY
- stateBits: GLS_DEPTHMASK_TRUE, no blend (single-pass modulate in
  the texture environment)

This matches the hardware logs Lane A already cited: the floor
batch submits with unit0 boundTex=2097 (diffuse) and unit1 =
lightmap (2080 = lightmap 5) in one submit — the collapsed
multitexture form, not two passes.

(If `qglActiveTextureARB` were false the collapse would fail and
both shaders would stay two-pass — equally for floor and wall, so
it cannot discriminate either way.)

## 4. Floor vs wall — every difference found

### Stage properties: **NONE. Zero.**

Map kind, tcGen, tcMod, rgbGen, alphaGen, blend funcs, lightmap
stage position, style handling, sort, cull — identical, because the
same ~15 lines of `R_FindShader` built both, parameterised only by
(a) the diffuse image pointer and (b) the lightmap index.

### Non-stage differences (complete list)

1. **Diffuse image identity/file**: floor =
   `textures/rift/floor1b.jpg` (assets1.pk3, 512×512 JPEG,
   126,822 B); wall = `textures/yavin/temple_basicwall3.jpg`
   (1024×1024 JPEG, 519,282 B). After r_picmip and the layer's
   256 cap both land as 256×256 RGBA8 (tex 2097 / 2098) — even the
   uploaded size converges (Lane A / Build 15 log).
2. **Lightmap index set**: floor faces (26) use lightmaps
   {1, 3, 5, 14, 17, 20, 21}; wall faces (316) use all 22
   {0…21}. Per-face variation exists on both sides; each distinct
   (name, lightmapIndex, styles) triple is a separate shader
   *instance* of the identical stage template.
3. **Creation order**: floor1b's first instance (face 0, lightmap 5)
   is the first world shader/diffuse created in R_LoadSurfaces —
   hence tex 2097, immediately before temple's 2098. (Lane A §1.4.)
4. **Geometry, not shader**: all 26 floor faces have vertex normal
   (0,0,+1) — horizontal, viewed at grazing angle. Wall faces are
   overwhelmingly vertical (±X/±Y normals; only 52/316 horizontal,
   mostly ceilings at (0,0,−1)).
5. **Texcoord ranges — wall is worse, and clean**: floor st spans
   max width 10.0 (s, faces 21–25) / 7.5 (t). Wall faces reach
   s width 29.6 and t width 9.6, and 296/316 wall faces have
   out-of-[0,1] st (Build 15 doc). Out-of-range tc + REPEAT wrap is
   therefore **not** a floor discriminator (consistent with Build
   15's exoneration of the tc fetch path).

## 5. Suspects, ranked

1. **DEAD — shader script / stage configuration.** There is no
   floor-specific stage, tcMod, rgbGen/alphaGen, blend, or tcGen
   anywhere in the pipeline. Any fix or theory that keys off "the
   floor's shader" has nothing to key off. This closes the
   shader-script lane.
2. **DEAD — tcGen/tcMod anomaly.** Both bundles use the plainest
   possible generation (TCGEN_TEXTURE / TCGEN_LIGHTMAP, zero
   texMods). No scroll/scale/turb/rotate/vector/environment
   generation exists in either shader to mis-implement.
3. **DEAD — blend/lightmap-stage ordering.** The collapse swap
   (diffuse→bundle0, lightmap→bundle1, GL_MODULATE) is shared;
   a bundle-order bug would corrupt the walls identically.
4. **What actually remains different is outside the shader**:
   (a) the diffuse *texture object* 2097 itself (already proven
   byte/struct/memory-perfect at draw by Builds 14–15), (b) its
   position as the first-created world diffuse, and (c) grazing
   horizontal geometry — i.e. the surviving suspects stay where
   Lane A and the Build 15 hunt already put them: GPU-side
   sampling/TEV state for that batch, below the shader layer.
   The Build 15 FLOORDIAG result (forcing 2097 non-mipmapped
   changed nothing) already cuts against the LOD branch of (c).

## Evidence index

- pk3 shader corpus: `/tmp/f1/shaders/` (68 `.shader` files from
  assets1.pk3; assets0/2/3 contain none) — block-name parse:
  5,868 blocks, 0 hits for either name.
- BSP re-parse: `/tmp/f1/bsp_trace.py`, `/tmp/f1/bsp_agg.py`
  (shader lump, per-face lmNum/lmStyles/st ranges/normals for
  shaders 0 and 2).
- Code: OpenJK `code/rd-vanilla/tr_shader.cpp` — R_FindShader
  header comment (3428–3439) and implicit branches (3527–3565),
  ClearGlobalShader (99–110), FinishShader tcGen defaults
  (3117–3129) and style block (3024–3072), CollapseMultitexture
  (2554–2667) + collapse table (2511–2540); `tr_local.h` enums
  (AGEN_IDENTITY=0, TCGEN_BAD=0) and GLS_DEFAULT (1303);
  `tr_bsp.cpp:349` (R_FindShader call with mipRawImage=qtrue).
- Prior lanes: `phase2/m3-noise2-lane-a.md` §1 (tex 2097 identity),
  `phase2/m3-floorhunt-build15.md` (STATELOG tc match, FLOORDIAG
  LOD exoneration, wall out-of-range st statistic).
