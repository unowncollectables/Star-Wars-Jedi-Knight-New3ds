# Lane B — Engine-path audit: what OpenJK's real Ghoul2 path does per visible NPC per frame

OpenJK SP tree at HEAD `e0d2d8e`, local clone
`~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK` (paths below are
relative to its `code/`). Asset counts are **measured** from Nate's own retail pk3s
(`~/workspace/user-data/jka/base/assets1.pk3`, workspace-only, nothing copied) with the
parser in `audit-lane-b-onsurface.py` alongside this report. This verifies/deepens
Round 2 `task6-ghoul2-cost.md` §2–§3; two Round-2 claims are **corrected** (§3.3, §5.1).

**Bench being reconciled:** ~6.5 ms/NPC/frame skinning *all* LOD-0 verts of *all*
surfaces of Kyle (2,920 verts, 82 surfaces) plus a full collision re-transform of
every NPC every frame.

---

## 1. Surface set — only flags==0 surfaces are ever transformed

### 1.1 The mechanism

A GLM's surfaces fall into three classes by `mdxmSurfHierarchy_t.flags`
(`rd-common/mdx_format.h:62-63,226`):

| flags | Name pattern | Meaning |
|---|---|---|
| `0` | plain (`hips`, `torso`, `head_face`, …) | real visible geometry |
| `1` = `G2SURFACEFLAG_ISBOLT` | `*`-prefixed (`*r_hand`, `*head_eyes`, `*hips_l_knee`) | bolt/tag placeholder triangles — exactly 3 verts each, never drawn |
| `2` = `G2SURFACEFLAG_OFF` | `*_off` (`torso_cap_head_off`, …) | dismemberment caps — OFF until the matching limb is severed |

Both transform paths test the same condition, `if (!offFlags)`, where `offFlags` is
the hierarchy flags unless a game-side surface override replaces them:

- Renderer: `RenderSurfaces`, `rd-vanilla/tr_ghoul2.cpp:2239`, flag test at
  `:2269` — only then is a draw surface (and any shadow surface) allocated.
- Collision: `G2_TransformSurfaces`, `rd-vanilla/G2_misc.cpp:526-551` — only then
  `R_TransformEachSurface` runs.

So bolt tags and caps cost **zero** vertex work in both paths (they still cost a
hierarchy-recursion visit per surface, §5.2). A surface can be forced on/off at
runtime via `G2API_SetSurfaceOnOff` / overrides in `CGhoul2Info::mSlist`
(`rd-vanilla/G2_surfaces.cpp`; lookup `G2_FindOverrideSurface`), which is how
dismemberment swaps a limb for its cap — the steady-state set is flags==0.

### 1.2 What the .skin file does (and doesn't do)

`models/players/kyle/model_default.skin` (35 lines) and
`models/players/reborn/model_default.skin` (34 lines) in `assets1.pk3` map surface
names → textures. In `RenderSurfaces` (`tr_ghoul2.cpp:2285-2300`) the skin is only
consulted to pick the **shader** for a surface already deemed ON; it does not gate
transformation. Two skin subtleties:

- The `*_off` caps **are** listed in the .skin (they need a texture for when
  dismemberment turns them on) — presence in the .skin does **not** mean ON.
- `G2API_SetSurfaceOnOffFromSkin` (`tr_ghoul2.cpp:2196-2237`) turns a surface OFF
  only if its skin shader is literally named `*off`; neither default skin does this.

NPC configs pick model + skin: `ext_data/npcs/kyle.npc` — `Kyle { playerModel kyle }`
(no `customSkin` → `model_default.skin`); `ext_data/npcs/reborn.npc` — `Reborn {
playerModel reborn }` (default skin, `scale 94`); `ext_data/npcs/rebornboss.npc` —
`customSkin boss` → `model_boss.skin`, whose ON set is identical to default
(same flags==0 surfaces; only textures and one extra `head_eyes_mouth_off` line
differ — measured, parser output).

### 1.3 Measured ON-surface counts (the headline correction to the bench)

| Model | Surfaces total / ON / bolt / cap | LOD 0 | LOD 1 | LOD 2 | LOD 3 |
|---|---|---|---|---|---|
| **Kyle** ON verts | 82 / **19** / 46 / 17 | **2,599** | **1,863** | **1,037** | **686** |
| Kyle ALL verts (bench basis) | | 2,920 | 2,146 | 1,264 | 895 |
| **Reborn** ON verts | 81 / **18** / 46 / 17 | **2,003** | **1,542** | **823** | **521** |
| Reborn ALL verts (bench basis) | | 2,318 | 1,831 | 1,064 | 740 |

ON tris LOD 0: Kyle 2,761, Reborn 2,689. The bench overstates the vertex count by
the 46 bolt tags (46×3 = 138 verts) + 17 caps (Kyle 183, Reborn 177 verts):
**−11% Kyle / −14% Reborn at LOD 0**. Mean weights/vertex over ON LOD-0 verts
(measured): **Kyle 1.65, Reborn 1.85** (vs Round 2's estimated 1.3–2.0 — confirmed).
ON surface names are listed in the parser output (appendix).

---

## 2. Render path — `RB_SurfaceGhoul` (`rd-vanilla/tr_ghoul2.cpp:2771`)

### 2.1 Per-vertex work — cheaper than the bench's shape for normals

The live (non-`JK2_MODE`) loop at `tr_ghoul2.cpp:2963-3080`:

- **Normal: 3 dot3 from bone 0 only, regardless of weight count**
  (`:2971-2973`). The normal is *not* blended across weights. A bench that does
  pos+normal per weight (6 dot3 × W̄) overstates the normal cost by ~W̄×.
- **Position:** 1 weight → 3 dot3 (`:2977-2981`); 2 weights → 6 dot3 via the
  lerp trick `w*(t1−t2)+t2` (`:2996-3010`); ≥3 weights → 3 dot3 per weight,
  last weight = `1 − Σ` (`:3013-3068`).
- Per vertex also: weight decode (`G2_GetVertWeights`/`G2_GetVertBoneWeightNotSlow`),
  one `CBoneCache::EvalRender` per weight (touch-check, usually a hit — §5.3),
  texcoord copy (2 floats, `:3071-3072`), writes into `tess.xyz`/`tess.normal`
  (4-float strides).
- **Index submission happens first, per surface**: all `numTriangles×3` indices
  are unrolled into `tess.indexes` before any vertex is touched (`:2906-2925`),
  plus `RB_CheckOverflow` (`:2906`).

Effective dot3/vertex ≈ 3 (normal) + ~3·W̄ (position) ≈ **8.0 for Kyle** vs a
naïve 6·W̄ ≈ 9.9 — i.e. the engine's per-vertex math is ~20% lighter than a
uniform 6-dot3-per-weight loop at Kyle's W̄, before the §1.3 count cut.

**No per-vertex lighting in `RB_SurfaceGhoul`.** Entity lighting is computed once
per entity in `R_AddGhoulSurfaces` via `R_SetupEntityLighting`
(`tr_ghoul2.cpp:2607-2609`) and applied later by the shader stage
(`tr_shade.cpp`) over the tess arrays — a real per-vertex cost the flat bench
omits, but it belongs to the generic Q3 shade stage, not the skinning loop.
Fog is per-entity (`R_GComputeFogNum`, `:2612`), not per-vertex, in the frontend.

### 2.2 Per-surface overhead a flat vertex loop omits

Per ON surface per frame, `RenderSurfaces` (`tr_ghoul2.cpp:2239-2440`) does:
`G2_FindSurface` (LOD pointer walk), hierarchy + override lookup, a linear
**skin-name strcmp scan** over the skin's surfaces to find the shader
(`:2290-2300`, up to 35 comparisons), `AllocRS()` + `R_AddDrawSurf` list
insertion, then recursion over *all* children — including the 46 bolt and 17 cap
surfaces, which are visited and rejected every frame. That's 82 hierarchy nodes
visited to emit 19 draw surfaces for Kyle. Small vs vertex math, but nonzero
and per-surface, not per-vertex.

Surfaces are skipped iff: flags/override OFF (§1.1), or the whole model is
culled (§6), or `personalModel` (third-person player model is not draw-surfaced
in the main pass, `:2334`). There is **no shader-less skip**: a surface with no
skin match falls back to `surfInfo->shaderIndex` (`:2287,2303`).

### 2.3 Shadow pass — re-skins only in stencil/projection modes, NOT by default

`RenderSurfaces` allocates a *second* `CRenderableSurface` pointing at the same
surface data — which means a second full `RB_SurfaceGhoul` skinning pass — only
when (`tr_ghoul2.cpp:2299-2318` stencil, `:2321-2332` projection):

- `r_shadows->integer == 2` (stencil) or `== 3` (projection), **and**
- `renderfx & RF_SHADOW_PLANE`, and not `RF_NOSHADOW|RF_DEPTHHACK`, and
- `shader->sort == SS_OPAQUE`.

Default is `cg_shadows 1` (`cgame/cg_main.cpp:357`; renderer reads it as
`r_shadows`, `tr_init.cpp:1634`) = blob shadow, which does **not** re-skin.
Additionally `R_AddGhoulSurfaces` (`:2691-2694`) sets `RF_NOSHADOW` when the
entity is beyond `r_shadowRange` (default 1000 units, `tr_init.cpp:1635`;
`bInShadowRange`, `:2544-2551`). Stencil mode has one more quirk: surfaces with
`numVerts ≥ SHADER_MAX_VERTEXES/2` are shadow-skinned at the *lowest* LOD
instead (`:2307-2315`). **Verdict: at defaults the shadow term in the bench
reconciliation is 0; at `cg_shadows 2/3` it is +1× the render skin per NPC
within 1000 units.**

---

## 3. Collide path — `G2API_CollisionDetect`: rarer, cheaper, but NOT deduped

### 3.1 Who actually calls it

There is exactly **one** engine entry point: `SV_ClipToEntity`-style traces in
`server/sv_world.cpp:776,784`, reached from `SV_Trace` (`sv_world.cpp:838,883-884`)
whenever game code calls `gi.trace(..., eG2TraceType, useLod)`. Game-side callers
with `G2_COLLIDE` (per-poly) include:

- **Saber damage:** `WP_SaberDamageForTrace`, `game/wp_saber.cpp:2506,2512,2517`
  (all `G2_COLLIDE, 10`); saber-vs-incoming check `:7832`.
- Projectiles/missiles: `game/g_missile.cpp:1360`, `wp_disruptor.cpp:226`,
  `wp_concussion.cpp:107` (all `G2_COLLIDE, 10`); a precise-shot test in
  `g_combat.cpp:6180` uses `G2_COLLIDE, 0`.
- Everything else traced (LOS, saber deflection checks at `wp_saber.cpp:2522,2633`,
  `g_utils.cpp:1680,1790`, `g_misc.cpp:691`) uses `G2_NOCOLLIDE` — bbox only,
  **zero** Ghoul2 vertex work.

**No ICARUS caller exists** (searched: no `CollisionDetect`/G2-trace call in the
ICARUS sources; ICARUS rides BState, Round 2 §2.3). **Marks/gore** do not use
CollisionDetect either: `G2API_AddSkinGore` is called from cgame on hit events
(`cgame/cg_players.cpp:123`) and is costed separately in §5.4.

### 3.2 When a trace actually transforms a given NPC

Three gates, in order:

1. **The trace must be issued at all.** Saber traces happen only inside
   `WP_SaberUpdate` (called per client per server frame from
   `game/g_active.cpp:5257`), and `WP_SaberDamageForTrace` is only reached for
   blades whose current `saberMove` does damage (attack/start/transition gates,
   `wp_saber.cpp:4704-4720,4949-4953`). An idle or out-of-combat NPC is never
   traced. Within a damage window, traces are issued **per blade**, sub-stepped
   every 8 units of blade travel (`wp_saber.cpp:4925-4935` loop) — so one swing
   can issue several traces per frame, not one.
2. **The cheap bbox test must hit that NPC first.** In `sv_world.cpp:732-736`
   the Ghoul2 pass runs only if the preceding `CM_TransformedBoxTrace` against
   the entity's bbox returned `trace.entityNum == touch->s.number` and the
   trace type is not `G2_NOCOLLIDE` (also skipped for `CONTENTS_LIGHTSABER`
   entities). NPCs merely *near* a swing but not bbox-intersected cost nothing.
3. **Then the full transform runs** — `G2API_CollisionDetect`
   (`rd-vanilla/G2_API.cpp:1899-1942`): `G2_ConstructGhoulSkeleton` (`:1910`),
   heap reset, `G2_TransformModel` (`:1921-1923`), `G2_TraceModels`, heap reset,
   qsort of collision records.

So the bench's "full collision re-transform of every NPC every frame" is wrong
on three axes: only bbox-hit NPCs, only during damage-capable saber motion (or
projectile flight), and — §3.4 — at the lowest LOD.

### 3.3 CORRECTION to Round 2: the `mMeshFrameNum` "guard" does not dedupe

Round 2 §2.2/§3.1 claimed `G2_TransformModel`'s frame stamp stops a model being
re-transformed for multiple traces in one frame. In this tree it does not:
`G2_misc.cpp:629` **writes** `g.mMeshFrameNum = frameNum` unconditionally (comment
at `:628`: "stop us building this model more than once per frame"), and a full-tree
search finds **no reader** of `mMeshFrameNum` as a guard — only initialisation/
reset writes (`G2_API.cpp:881,908,919`, `tr_ghoul2.cpp:2216`,
`ghoul2_shared.h:659`). `G2API_CollisionDetect` itself unconditionally resets the
heap and re-transforms on every call (`G2_API.cpp:1918-1923`).

**Consequence:** during an active swing, an NPC bbox-hit by N trace sub-steps /
blades in one server frame pays the collision transform **N times**. The saving
vs the bench is therefore *not* dedupe — it is gates 1–2 above plus LOD (§3.4).
(The skeleton *pose* is deduped: `G2_ConstructGhoulSkeleton` →
`G2_TransformGhoulBones` is gated by `G2_NeedsRecalc`'s `mSkelFrameNum` check,
`tr_ghoul2.cpp:2701-2712`, so repeat traces in a frame re-skin verts against
cached bones rather than re-posing.)

### 3.4 Trace LOD — saber traces run at LOD 3

Every saber/projectile caller passes `useLod = 10` (§3.1).
`G2_DecideTraceLod` (`rd-vanilla/G2_misc.cpp:390-412`) returns
`max(useLod, ghoul2.mLodBias)` clamped to `numLODs−1` → **LOD 3** for Kyle/Reborn
(4 LODs, `mLodBias` normally 0). `G2_TransformModel` applies it per model
(`G2_misc.cpp:652`). The one `useLod=0` caller (`g_combat.cpp:6180`, a
deliberate precision test) pays LOD 0.

**Effective collision transform size: Kyle 686 verts, Reborn 521 verts** (ON
surfaces at LOD 3, §1.3) — 26% of the ON LOD-0 count, 23%/22% of the bench's
all-surface LOD-0 count. The transform itself (`R_TransformEachSurface`,
`G2_misc.cpp:414-522`) is the *full* 6-dot3-per-weight shape (position **and**
normal per weight, `:460-468`) — but the computed normal is then **discarded**:
only 5 floats/vertex are stored (xyz + st, `:471-475`). It transforms **all ON
surfaces**, not a hit-relevant subset — there is no surface-level early-out by
ray proximity; the per-triangle rejection happens afterwards in
`G2_TraceSurfaces`.

---

## 4. LOD in practice — duel-range NPCs are LOD 0, full stop

`G2_ComputeLOD` (`tr_ghoul2.cpp:834-905`):

```
projectedRadius = ProjectRadius(0.75 · largestScale · ent->e.radius, origin)
flod = 1 − projectedRadius · r_lodscale        (r_lodscale default 10, tr_init.cpp:1559, clamped ≤20)
lod  = int(flod · numLods) + max(r_lodbias, mLodBias),  clamped [0, numLods−1]
```

`ProjectRadius` (`tr_mesh.cpp:32-67`) reduces to `pr = r · projectionMatrix[5] /
dist`, and `projectionMatrix[5] = cot(fov_y/2)` (`tr_main.cpp:539-555`).

**Inputs for a humanoid on the 3DS top screen (400×240):**

- `ent->e.radius`: set game-side to the largest axial bbox extent
  (`game/g_client.cpp:1693-1728`; fallback 60 at `:1726`). Humanoid ≈ **64 units**
  (1 unit ≈ 2.54 cm; a ~1.8 m character ≈ 72 units tall). Reborn's NPC
  `scale 94` multiplies modelScale, not radius.
- `cg_fov` default 80 (`cgame/cg_main.cpp:354`) is the horizontal FOV; at 5:3
  aspect, fov_y ≈ 53.5°, `cot(fov_y/2) ≈ 1.99`.
- Effective radius used: `0.75 × 64 = 48` units → `pr ≈ 48 × 1.99 / dist ≈ 95.5/dist`.

| Distance | pr | flod | LOD (numLods=4) | Kyle ON verts |
|---|---|---|---|---|
| 2 m (79 u) — duel | 1.0 (capped) | ≤0 | **0** | 2,599 |
| 5 m (197 u) | 0.485 | <0 | **0** | 2,599 |
| 10 m (394 u) | 0.242 | <0 | **0** | 2,599 |
| 20 m (787 u) | 0.121 | <0 | **0** | 2,599 |
| **32 m (1,273 u)** | 0.075 | 0.25 | boundary → **1** | 1,863 |
| 40 m (1,575 u) | 0.061 | 0.39 | **1** | 1,863 |
| **48 m (1,910 u)** | 0.050 | 0.50 | boundary → **2** | 1,037 |
| 75 m (2,953 u) | 0.032 | 0.68 | **2** | 1,037 |
| **97 m (3,820 u)** | 0.025 | 0.75 | boundary → **3** | 686 |

Boundaries solve `int((1−10·pr)·4) = k`. Sensitivity: radius 60 instead of 64
moves every boundary ~6% nearer; fov choices move them linearly in
`cot(fov_y/2)`. **Headline: with stock `r_lodscale=10`, projected-radius LOD
never engages inside any plausible combat distance — every NPC you can duel is
LOD 0. Distance LOD is not a crowd mitigation at default settings; it only
exists if the port raises `r_lodscale`/`r_lodbias` or adds a crowd bias
(Round 2 §4 items 1–4).** `RF_G2MINLOD` forces LOD 3 via bias 10
(`tr_ghoul2.cpp:2668-2671`) but is only used in-tree for fading corpses.

---

## 5. What the bench omits that the engine pays

### 5.1 Skeleton construction — twice per frame in principle, cache-gated in practice

- **Renderer side, per visible NPC per frame:** `R_AddGhoulSurfaces` calls
  `G2_TransformGhoulBones` once per Ghoul2 model in the entity
  (`tr_ghoul2.cpp:2662-2667`; impl `:1835`).
- **Game side:** `G2API_AnimateG2Models` (`rd-vanilla/G2_API.cpp:1436-1457`)
  walks the same model list; in-tree SP callers are the ragdoll update
  (`game/g_main.cpp:1703`) and pmove angle/IK handling
  (`game/bg_pangles.cpp:203`). Saber bolt queries (blade base/tip for §3
  traces) additionally force lazy bone evaluation game-side.
- **Collision side:** every `G2API_CollisionDetect` calls
  `G2_ConstructGhoulSkeleton` again (`G2_API.cpp:1910` →
  `tr_ghoul2.cpp:2756-2761`).

CORRECTION/refinement of Round 2 §3.1's flat "constructed twice": the second
and later constructions in the same frame are gated by `G2_NeedsRecalc`
(`tr_ghoul2.cpp:2701-2712` — `mSkelFrameNum != frameNum` test), so the *pose*
is computed once per frame number and re-used; what is **not** shared is the
per-pass vertex skinning (render, shadow, each collision call). Budget the
skeleton once per NPC per frame, the vertex passes separately.

### 5.2 Bolt-ons

An NPC's `CGhoul2Info_v` is a list: body model + bolted models (weapon/saber
hilt), sorted by `G2_Sort_Models` and each given its own
`G2_TransformGhoulBones` + `RenderSurfaces` walk in `R_AddGhoulSurfaces`
(`tr_ghoul2.cpp:2616-2696`). The saber hilt is a separate GLM
(`models/weapons2/saber/saber_w.glm`: 589 LOD-0 verts, 1 bone, 2 LODs —
glm-census) — roughly +20% of a Reborn's vertex count when drawn, at trivial
bone cost. The blade itself is a quad effect, not skinned. The 46 `*` bolt
*surfaces* on the body are not geometry (§1.1) but their matrices are computed
on demand (`G2_GetBoltMatrixLow`, `tr_ghoul2.cpp:2143+`) for hand/head bolts
the game queries every frame.

### 5.3 Bone-cache lazy evaluation — 46 of 53 bones, not 53

`CBoneCache::EvalLow/EvalRender` (`tr_ghoul2.cpp:138-160,351-375`) evaluate a
bone only on first touch per frame (touch counter), recursing to parents.
Measured from the GLM bone-reference lists: the ON surfaces of both Kyle and
Reborn reference **46 distinct bones of the GLA's 53** at LOD 0 (parser output).
The 7 unreferenced bones (face/finger-class leaves whose surfaces are caps or
tags) cost nothing. Per-surface bone-ref counts are small (1–10, parser
appendix) vs the `iMAX_G2_BONEREFS_PER_SURFACE = 32` cap — but note LOD does
**not** reduce the bone count: the same 46 bones are evaluated at LOD 3.

### 5.4 Other engine-only costs

- **Tessellation ceiling/bookkeeping:** every surface passes
  `RB_CheckOverflow(numVerts, numTriangles)` (`tr_ghoul2.cpp:2906`); indices
  are fully re-emitted per surface per pass (§2.1).
- **Shade stage:** after skinning, the generic backend computes per-vertex
  lighting/fog/dlight over the tess verts (`tr_shade.cpp`) — the bench's flat
  loop has no equivalent; on 3DS this lands on whatever the port's backend does
  per tess vertex.
- **Gore/marks transforms (event-driven, not per-frame):**
  `G2API_AddSkinGore` (`G2_API.cpp:2160-2204`) re-transforms the model **once
  per LOD** from `r_lodbias`-derived start to `min(numLods,3)`
  (`:2185-2199`) — up to 3 full `G2_TransformModel` passes per saber-mark event,
  at gore time only.
- **Ragdoll:** when active, `G2API_AnimateG2Models` runs the PCJ constraint
  solver in `G2_bones.cpp` (Round 2 §2.4) — per-frame, per ragdolled NPC, on
  top of everything above; no cap exists in-tree.

---

## 6. Frustum / visibility

- **Whole-model only.** `R_AddGhoulSurfaces` calls `R_GCullModel`
  (`tr_ghoul2.cpp:2590-2594`; impl `:743-776`): a single bounding-sphere test
  (`R_CullLocalPointAndRadius` on `ent->e.radius · largestScale`).
  `CULL_OUT` returns before any skeleton, LOD or surface work. `CULL_CLIP` is
  treated as `CULL_IN` (`:769-772`).
- **No per-surface frustum cull anywhere** in `RenderSurfaces`/`RB_SurfaceGhoul`
  — a visible model skins all 19/18 ON surfaces even if only a hand is on
  screen. (Backface culling is a GL/shader-stage property, not a skinning
  saving.)
- `r_noGhoul2` (`tr_ghoul2.cpp:2572-2575`) is the only cheaper exit.

---

## 7. Reconciliation: bench 6.5 ms → expected in-game

Per visible NPC per rendered frame, at duel range (LOD 0, defaults):

| Term | Bench assumption | Engine reality | Factor |
|---|---|---|---|
| Render skin verts | 2,920 (all surfaces) | **2,599** (ON only) | ×0.89 |
| Render per-vert math | 6 dot3 × W̄ (pos+normal blended) | 3 dot3 normal (bone 0) + ~3·W̄ pos; W̄=1.65 | ×~0.81 |
| Shadow re-skin | (not in bench) | **0** at `cg_shadows 1`; +1× render skin at 2/3 within 1,000 u | ×0 / ×+1 |
| Collision transform | full LOD-0 all-surface, every NPC, every frame | LOD-3 ON verts (**686**), only bbox-hit NPCs, only during damage-capable saber motion / projectile traces; **repeated per trace, no dedupe** | ×0.24 per event, event-gated |
| Skeleton pose | (not in bench) | once per NPC per frame (46/53 bones), shared across passes via `mSkelFrameNum` | +small (Round 2 est. ~0.07 ms ×1, not ×2) |
| Engine-only extras | (not in bench) | 82-node hierarchy walk, skin strcmp scan, index re-emission, tess + shade-stage per-vertex work, saber hilt model (+~589 verts when drawn) | +overhead |

**Bottom line:** the render-skin component of the 6.5 ms bench should land at
roughly **0.89 × 0.81 ≈ 0.72×** for Kyle in game (≈0.86 × 0.78 ≈ 0.67× for
Reborn, W̄=1.85), the always-on collision component should be **deleted** from
the per-frame budget and re-booked as an event cost (~¼-size transform, only
for NPCs actually being hit, but multiplied by trace sub-steps during swings),
and a modest engine-overhead term (hierarchy walk, tess/shade, bolt-on hilt,
one skeleton pose) must be **added**. Net: expect the steady-state per-NPC
Ghoul2 cost in a duel to be materially below the bench number, with the
collision term reappearing as spikes during active saber exchanges rather
than as a constant tax — and with **no help from distance LOD**, which never
engages at combat range under stock settings (§4).

## Appendix

- Parser: `audit-lane-b-onsurface.py` (alongside this report) — prints per-model
  surface classes, ON/ALL verts+tris per LOD, distinct referenced bones (46/53),
  and mean weights over ON verts (Kyle 1.651, Reborn 1.845). Full per-surface
  table (name, flags, verts per LOD, bone-ref count) was generated during this
  audit; rerun the script's predecessor logic or extend it to reproduce.
- Skins read: `models/players/kyle/model_default.skin`,
  `models/players/reborn/model_default.skin`, `model_boss.skin` (assets1.pk3).
- NPC files read: `ext_data/npcs/kyle.npc`, `reborn.npc`, `rebornboss.npc`
  (assets1.pk3).
