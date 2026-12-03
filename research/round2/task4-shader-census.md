# Round 2 · Task 4 — Shader census: the language classification, completed; the tool, built and tested

## What was delivered

1. **The complete keyword-by-keyword PICA mapping table** (§1) — every directive the engine's parser accepts, classified MAPS / DEGRADES / DIES with the TEV-stage reasoning. The inventory is parser-complete: it is derived from `tr_shader.cpp`'s accepted-keyword set (read in full in Round 1, ch.01 §3.1), so *no stock shader can contain a directive this table doesn't cover*.
2. **The census tool itself**: `shader_census.py` (this folder, stdlib-only Python) — point it at a folder of `.shader` files and/or `.pk3` archives and it emits the classified inventory (counts, per-shader buckets, attention list, optional JSON). When Nate's own .pk3s are on the bench, the census is now a single command: `python3 shader_census.py /path/to/base --json census.json`.
3. **A test run on legal data** (§3): five shaders authored for this test from the documented Q3 shader syntax (not game data), exercised loose and packed in a .pk3 — the tool classified all of them correctly, including the one DIES case.

**What remains data-dependent (unchanged from Round 1, now mechanical):** the *percentages* — how many of JKA/JK2's actual shaders land in each bucket, the post-collapse stage counts on real levels, and dynamic-glow usage (an engine feature, not a shader keyword — it still escapes any script census by construction and must be inventoried in code/config, Round 1 ch.01 §3.3). The language question is closed; the corpus question awaits Nate's data, by design.

## 1. The mapping table

Pipeline assumed (Round 1's model): ≤6 PICA TEV stages per draw, the engine's own 2-unit multitexture collapse first (`CollapseMultitexture` in `tr_shader.cpp` — even the desktop renderer multipasses beyond 2 units), multipass re-draws as the general fallback, destination blending available in the PICA blend unit. **Route note (new in Round 2):** under the picaGL route (task2), the MAPS rows are largely *picaGL's* problem (it implements the GL texenv/blend/alpha-test state directly on TEVs); under a from-scratch citro3d backend they are the backend author's. The DEGRADES/DIES rows are route-independent — they describe what the *effect* costs on this GPU, whoever implements it. One picaGL-specific interaction: picaGL has **no GL_COMBINE texenv** (task2) — Q3's GL renderer gets some stage combinations from texenv alone; rd-vanilla's collapse logic mostly avoids COMBINE, but the census's multipass flags (>2 effective units) are the places to grep-audit when the route is chosen.

### Global (per-shader) directives

| Directive | Bucket | Reasoning |
|---|---|---|
| `cull` (none/twosided/disable/back/…) | MAPS | Face-culling state exists natively |
| `sort` (portal/sky/opaque/decal/additive/nearest/… or numeric) | MAPS | Draw ordering only; free |
| `fogParms` | MAPS | PICA has a dedicated fog unit |
| `polygonOffset` | MAPS | Polygon-offset state |
| `nomipmaps`, `nopicmip`, `noTC`, `noglfog`, `entityMergable` | MAPS | Upload/batching policy flags |
| `skyParms` | DEGRADES | Skybox renders; the cloud-height parallax layering is approximated |
| `portal` | DEGRADES | Portal surfaces imply a second scene pass / render-target substitute; the engine's portal path must be carried and priced per level |
| `deformVertexes`/`deform` — wave, normal, bulge, move | DEGRADES | CPU tessellation deforms — already CPU in the stock engine (`tr_shade_calc`); cost scales with tessellation density |
| `deformVertexes` — autosprite, autosprite2 | DEGRADES | Billboarding: per-quad vertex work each frame |
| `deformVertexes` — projectionShadow | DEGRADES | Not dead: PICA has stencil; the projected-texture form is approximated |
| `deformVertexes` — text0–text7 | **DIES** | Glyph-string deformation has no fixed-function expression; substitute flat material + log (UI-edge-case rarity) |
| `surfaceParm` (all 38 values), `material`/`q3map_material`, `sun`/`q3map_sun*`, `surfacelight`/`q3map_surfacelight`, `light`, `lightColor`, `tessSize`, `clampTime`, `hitLocation`, `hitMaterial`, all `qer_*`, all other `q3map_*` | IGNORED | Compile-time/editor/gameplay semantics or parsed-and-skipped; no runtime renderer cost |

### Stage directives

| Directive | Bucket | Reasoning |
|---|---|---|
| `map`, `clampmap` (incl. `$whiteimage`, `$lightmap`) | MAPS | Texture bind |
| `animMap`, `clampanimMap`, `oneshotanimMap` (≤32 frames) | MAPS | Frame-index select by time |
| `blendFunc` (add/filter/blend or explicit GL factor pairs) | MAPS | Every factor in the parser's tables exists in PICA blending |
| `alphaFunc` (GT0/LT128/GE128/GE192) | MAPS | Alpha test |
| `depthFunc`, `depthWrite`, `detail` | MAPS | Depth state; detail stages can additionally be culled by policy |
| `rgbGen` identity, identityLighting, entity, oneMinusEntity, vertex, exactVertex, oneMinusVertex, const | MAPS | Constant/vertex colour paths |
| `rgbGen` wave | DEGRADES | Per-frame TEV-constant recomputation (cheap, but a constant update per stage per frame) |
| `rgbGen` lightingDiffuse, lightingDiffuseEntity | DEGRADES | CPU per-vertex lighting — the engine already computes it; it stays CPU |
| `alphaGen` identity, entity, oneMinusEntity, vertex, oneMinusVertex, const | MAPS | Constant/vertex alpha paths |
| `alphaGen` wave | DEGRADES | As rgbGen wave |
| `alphaGen` lightingSpecular | DEGRADES | No native Q3-style specular term in PICA200 fixed function; additive-stage approximation or drop |
| `alphaGen` dot, oneMinusDot | DEGRADES | View-dependent (fresnel-ish) alpha approximated per-vertex |
| `alphaGen` portal | DEGRADES | Distance alpha bound to portal rendering |
| `tcGen`/`texgen` base, lightmap, vector | MAPS | Standard UV sources |
| `tcGen` environment | DEGRADES | Sphere mapping: PICA can generate env UVs but Q3's exact mapping differs — subtle wrongness on chrome/Force effects |
| `tcMod` scale, scroll, rotate, transform, entityTranslate | MAPS | Texture-matrix / shader-time UV transforms |
| `tcMod` stretch | DEGRADES | Time-varying warp via tex-matrix updates |
| `tcMod` turb | DEGRADES | The original is per-vertex sine displacement = CPU tessellation work |
| `glow` (JK-specific stage flag) | DEGRADES | Extra additive pass — bandwidth, and the script-visible cousin of the dynamic-glow problem |
| `videoMap` | DEGRADES | RoQ-as-texture: per-frame texture upload |
| `surfaceSprites` + `ss*` family (ssFademax, ssWind, ssFX*, …) | DEGRADES | Raven's VERTIGON foliage-sprite geometry-generation subsystem (`tr_surfacesprites.cpp`) — a subsystem to port, not a TEV mapping; wind/weather variants add CPU |
| Waveform functions (sin, square, triangle, sawtooth, inverseSawtooth, noise, random) | (rides its directive) | Evaluated per frame on CPU in the stock engine; no GPU implication beyond the directive's own bucket |
| **>2 effective texture units after collapse** | DEGRADES (cost) | Multipass re-draw: geometrically correct, priced in fill/bandwidth — this is a *shader-shape* flag the census reports via stage counts, not a keyword |
| Destination-alpha reads beyond blend factors; framebuffer-feedback effects | DIES (empty set) | **No such directive exists in the parser inventory** — recorded so the empty set is a finding, not an oversight |

**Headline (unchanged from Round 1, now tooling-backed):** the parser inventory contains **no keyword that is architecturally impossible on PICA200** except `deformVertexes text0–7`. The risk lives in DEGRADES *cost* (multipass bandwidth, CPU deforms, surfaceSprites, glow) — which is why Spike A's kill criteria should be measured cost on real levels, not a DIES percentage.

## 2. The tool

`shader_census.py` (this folder): tokenises Q3 shader syntax (brace blocks, `//` comments), walks global + stage scopes, classifies every keyword occurrence through the tables above (including sub-type dispatch for `rgbGen`/`alphaGen`/`tcGen`/`tcMod`/`deformVertexes` forms), assigns each shader its worst bucket, and prints: shader/stage totals, per-bucket shader counts, a keyword histogram, and an attention list (every DEGRADES/DIES/UNKNOWN shader with its reasons). `--json` writes the full per-shader inventory; `--verbose` dumps per-keyword hits with notes. Inputs: `.shader` files, directories (recursive), and `.pk3`/`.zip` archives (read in-memory via `zipfile` — nothing is extracted to disk).

**Known limitations, stated plainly:** (a) the argument-grouping heuristic assumes one directive per line-ish token run and recognises directive starts from the classification tables — a hypothetical directive missing from the tables would be reported UNKNOWN (by design: the census never silently drops anything), (b) the histogram summary shows one bucket per keyword (its most recent classification) — per-shader results use per-occurrence hits and are authoritative, (c) post-collapse stage counts are reported as raw stage counts; the engine's exact `CollapseMultitexture` pairing is not re-implemented, so the multipass flag is "stages > 2 ⇒ multipass likely", (d) `surfaceparm` argument values are not sub-classified (they're all IGNORED for rendering).

## 3. Test evidence (legal data only)

Five shaders authored for this test from the documented Q3 shader-manual syntax (in `test_shaders/sample.shader`; **not game data** — written for this run), plus the same file packed as `scripts/sample.shader` inside `test_shaders/test.pk3`. Run: `python3 shader_census.py test_shaders/ --json=census-test-output.json` (full output preserved in the round-2 working notes; JSON at `census-test-output.json`).

Results — 10 shaders found (5 loose + 5 in the .pk3), 16 stages:

| Shader | Expected | Tool said |
|---|---|---|
| `textures/test/simple_wall` (lightmap + modulate blend) | MAPS | **MAPS** ✓ |
| `textures/test/glowing_sign` (rgbGen wave, `glow`, animMap, alphaFunc) | DEGRADES | **DEGRADES** ✓ (glow, rgbGen wave) |
| `textures/test/chrome_orb` (tcGen environment, lightingDiffuse, lightingSpecular, tcMod turb) | DEGRADES | **DEGRADES** ✓ (all four flagged) |
| `textures/test/sky_haze` (skyParms, fogParms, deformVertexes wave, tcMod scroll/scale) | DEGRADES | **DEGRADES** ✓ |
| `textures/test/holo_text` (deformVertexes text0, alphaGen portal, videoMap, surfaceSprites) | DIES | **DIES** ✓ (text0) |

5/5 correct on the designed cases, from both loose files and inside a .pk3. The tool is ready for Nate's data; the census run itself is a Step-0 bench item (minutes) the moment his `assets*.pk3` are available.
