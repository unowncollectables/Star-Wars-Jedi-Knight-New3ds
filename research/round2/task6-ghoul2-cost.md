# Task 6 — Ghoul2 cost model + crowd-cliff mitigations (from code)

Round 2, Jedi Knight (JK2/JKA via OpenJK) → New 3DS. All Ghoul2 claims below are
read from source, not READMEs, unless marked otherwise. No commercial game data
was downloaded or used; every number that is not in the code is labelled
**ESTIMATE**.

Sources read:

| Tree | Origin | Local copy |
|---|---|---|
| JAVITA (JKA, SP+MP) | `https://github.com/NDRWhun/JAVITA` | `round2/downloads/JAVITA/` (also the earlier full clone at `downloads/stream3/javita/`) |
| JK2VITA (JK2, SP) | `https://github.com/NDRWhun/JK2VITA` | `round2/downloads/JK2VITA/` |
| OpenJK (upstream) | `https://github.com/JACoders/OpenJK` | `round2/downloads/OpenJK/` (also `downloads/stream3/openjk-upstream/`, commit `e0d2d8e`) |

---

## 1. JAVITA / JK2VITA availability verdict — SOURCE IS PUBLIC, BOTH GAMES

**Verdict: YES, fully public source, GPL-2.0, author NDRWhun.** This corrects any
"reportedly shipped" framing: both ports can be read line-by-line.

- JAVITA — Jedi Academy SP **and** MP, v1.1.0 (GameBrew last-updated
  2026-10-25). GameBrew source link: `https://github.com/NDRWhun/JAVITA`.
- JK2VITA — Jedi Outcast SP only, v1.0.1 (GameBrew last-updated 2026-09-21).
  GameBrew source link: `https://github.com/NDRWhun/JK2VITA`.
- Both are built on OpenJK (JAVITA vendors upstream commit
  `2ba50212c2c24e90c6b28753340cc53e71fd5d0b`, per its `OPENJK_PROVENANCE.txt`)
  with a from-scratch native sceGxm renderer in `src/rd-gxm/` replacing vitaGL.
- Both were cloned into `round2/downloads/` for this task and read there.

### 1.1 The headline correction: "Ghoul2 crowd-LOD" is JK2VITA-only, and it is *not* what the name suggests

Prior research (ch. 03 §3 / SYNTHESIS) said "JAVITA/JK2VITA … Ghoul2 crowd-LOD"
as if it were a shared, general system. From code:

- **JAVITA (JKA) has no crowd-LOD at all.** `grep -r CrowdLod JAVITA/src/` =
  zero hits; its README/GameBrew cvar table has no such cvar. JKA instead gets
  GPU skinning + world-merge batching (§1.2), which JAVITA's JK2 sibling lacks.
- **JK2VITA (JK2) has crowd-LOD, and no GPU skinning** (`grep gpuSkin JK2VITA/src/`
  = zero hits; its changelog says only "Ghoul2 vertices skin on the render
  thread"). The two games shipped *different* crowd mitigations. A 3DS port of
  both games needs both ideas ported across, neither comes free with the other.

### 1.2 What JK2VITA's crowd-LOD actually does (code, not changelog)

Files: `JK2VITA/src/code/rd-vanilla/tr_ghoul2.cpp` (`G2_ComputeLOD`,
`R_AddGhoulSurfaces`), `tr_init.cpp:1720-1724`, `tr_local.h:1155-1156`,
README cvar table.

Mechanism, exactly:

1. **Counting.** In `R_AddGhoulSurfaces`, after the frustum cull
   (`R_GCullModel == CULL_OUT` returns), each visible Ghoul2 *entity* increments
   `g_g2VisibleCount`. On the first Ghoul2 entity of a new `tr.frameCount`, the
   count is latched into `g_g2VisibleCountPrev` and reset. So the bias is driven
   by **last frame's** visible-character count — the code comment says why:
   "otherwise it's chicken-and-egg within a frame."
2. **Bias.** In `G2_ComputeLOD`, after the normal projected-radius distance LOD
   and after `r_lodbias`/`mLodBias` are applied:

   ```c
   if ( r_ghoul2CrowdLod && r_ghoul2CrowdLod->integer > 0
        && !( ent->e.renderfx & RF_THIRD_PERSON ) ) {
       const int over = g_g2VisibleCountPrev - r_ghoul2CrowdLod->integer;
       if ( over > 0 ) {
           int step = r_ghoul2CrowdLodStep->integer > 0 ? r_ghoul2CrowdLodStep->integer : 3;
           lod += ( over + step - 1 ) / step;   // ceil(over/step)
       }
   }
   // then clamped to numLods-1
   ```

3. **Cvars.** `r_ghoul2CrowdLod` default **`0` = OFF** (threshold: visible
   characters before extras drop), `r_ghoul2CrowdLodStep` default **`3`**
   (visible characters per extra LOD level). JK2VITA's v1.0 changelog confirms
   the shipped default: "Ghoul2 crowd LOD is off." It is an opt-in tuning knob,
   not a shipped-on mitigation.

What it does **not** do — each checked in code:

- **No per-character distance ranking.** The bias is *uniform* for every
  non-player character. The code comment claims it drops "the far ones," but
  mechanically far characters only suffer more because their distance LOD was
  already higher, so the same `+N` pushes them into the `numLods-1` clamp
  sooner. Near NPCs drop by the same `+N` (unless already LOD 0 and the bias
  is small). There is no sort, no nearest-K exemption beyond the player.
- **Player exemption only:** entities with `RF_THIRD_PERSON` are exempt (the
  third-person player model). First-person view models never reach here.
- **No bone-count reduction.** LOD selection is the in-file GLM LOD
  (`mdxmHeader_t.numLODs`, same surface count per LOD, fewer verts/tris per
  surface). The skeleton is still fully evaluated — `CBoneCache` evaluates every
  referenced bone regardless of LOD (see §3).
- **No update-rate halving, no animation LOD, no model swapping** beyond the
  LOD index above, **no AI change.** It is a ~25-line LOD-bias patch in one
  function plus the counter. Worked example at defaults-if-enabled
  (threshold 5, step 3): prev-frame count 6–8 → `+1` LOD for all non-player
  characters; 9–11 → `+2`; clamped at the model's lowest LOD.

### 1.3 What JAVITA's GPU skinning actually does (code)

Files: `JAVITA/src/rd-gxm/gxm_skin.h`, `gxm_skin.cpp`,
`shaders/skin_v.cg`; integration in `JAVITA/src/code/rd-vanilla/tr_ghoul2.cpp`
(`R_GpuSkinBuildModel`, `R_AddGhoulSurfaces`/`RenderSurfaces`),
`tr_shade.cpp` (`RB_GpuSkinAdd`), `tr_init.cpp:1795`. Mirrored in
`src/codemp/rd-vanilla/` for MP.

- **Cvar:** `r_gpuSkin 1` default, `CVAR_LATCH`. Comment: "ghoul2 skinned in
  the vertex program, buffers built at model load."
- **Load-time upload, all LODs.** `R_GpuSkinBuildModel` walks
  `mdxm->numLODs × mdxm->numSurfaces`, and `GXM_SkinBuildModel` packs every
  surface of every LOD into **one uncached LPDDR block per model file**
  (vertices first, then 16-bit indices; CDRAM reserved for textures). Models
  are keyed by the loaded file image pointer, so all NPCs sharing a `.glm`
  share one GPU copy. Freed via `GXM_SkinFreeModel` when the file image dies.
- **Vertex format / weight classes.** `SkinClassify` scans a surface once at
  load: it validates bone refs against `GXM_SKIN_MAX_BONES = 86` and the
  per-vertex slot indices against `numBoneRefs`, and returns the surface's max
  weight count, bucketed to **1, 2, or 4** (≥3 becomes 4). Strides are
  28 / 32 / 36 bytes respectively (`GXM_SKIN_STRIDE`): xyz f32×3, st f32×2,
  normal s8n×4, bone indices u8×4 (stored as `bone*3`, the palette row), and
  u16n weights for the 2/4 classes. Weights are re-encoded to reproduce the CPU
  skinner exactly (10-bit file weights, last weight takes the remainder).
  A surface that fails classification gets `weights = 0` and **stays on the
  CPU path** — GPU skinning is best-effort per surface, not all-or-nothing.
- **Shader.** `skin_v.cg`: uniform palette `uBones[86*3]` of float4 rows
  (3×4 bone matrices). Per vertex: 1/2/4 palette fetches + weighted sum of
  `dot(row, p4)` triples. The **normal is rotated by bone 0 only**, deliberately
  matching the CPU skinner's approximation. Lighting (diffuse from the bone-0
  normal), specular, environment texcoords and fog are folded into the same
  vertex program variants (`LIGHT/SPEC/ENV/FOG` defines) so a skinned draw
  needs no CPU per-vertex lighting pass either.
- **Per-frame cost that remains on CPU:** the bone palette. `GXM_SkinPalette`
  copies `numBones × 48 bytes` (3 float4 rows/bone) from the frame's bone
  snapshot into a ring buffer, once per character per frame, with a 64-slot
  pointer-keyed cache so a character drawn in several passes/shadow views
  copies once. Skeleton evaluation itself is **not** removed — see §1.4.
- **Eligibility gates at draw time:** GPU path only when
  `r_renderThread 1` (the palette must come from the frontend's immutable bone
  snapshot), the shader/renderfx/fog combination passes `R_GpuSkinBatchOk`,
  `paletteBones <= boneCache->mNumBones`, and there is no gore chain on the
  surface (`newSurf->gpuSurf = NULL` for gore — gore verts are CPU-baked).
  Draws are batched in `tr_shade.cpp` (`gpuSkinDraws[]`, flushed via
  `GXM_DrawSkinned`).
- **3DS transfer warning:** this is a *programmable vertex-shader* design
  (sceGxm/Cg). The PICA200 has no equivalent general vertex-shader palette
  skinning path in the citro3d model used by the other 3DS precedents, so
  "port JAVITA GPU skinning" is **not** a port — it is a research item
  (see checklist item 9).

### 1.4 What else JAVITA/JK2VITA changed for crowds (both trees, code)

Shared by both Vita trees (JK2VITA has the same block, slightly earlier caps):

1. **Render-thread bone-snapshot + job pool** — `tr_ghoul2.cpp`, `#ifdef VITA`
   block, `RB_PrepGhoulSkinMT` / `G2_SkinJob` / `G2_RunCharJob`. The frontend
   snapshots each visible character's bone matrices (the only Ghoul2 state
   whose lazy `Eval` mutates `CBoneCache` and would race the next frame —
   comment cites a confirmed device crash in `G2_TransformBone`). Whole
   characters are drained as jobs on a worker pool (`Sys_RunJobs`): JAVITA
   README states game on core 1, renderer backend on core 2, skinning jobs on
   core 0 (+ core 3 with CapUnlocker). Caps: `G2MT_MAX_CHARS 96`,
   `G2MT_MAX_SURFS_PER_CHAR 128`, `G2MT_MAX_BONES 512`, snapshot arena
   `G2_SNAP_ARENA_SIZE 1 MB` × 2 buffers. Overflow policy is brutal and
   deliberate: a character/surface without a snapshot is **dropped for that
   frame** rather than evaluated racily.
   *This removes serialisation, not work:* per-vertex skinning still happens,
   on the render thread from the snapshot (CPU path) or on the GPU (JAVITA).
2. **NEON matrix/skin inner loops** — `Multiply_3x4Matrix` NEON path
   (~9 FMAs vs 36 mult + 24 add scalar) and inlined `G2_Dot3` in the skin loop
   ("that's an out-of-line extern … the skin loop would eat a call per matrix
   row per vertex"). ARM11 has **no NEON** — the lesson transfers (inline the
   dot, batch the multiply), the instruction selection does not.
3. **World-space merge (JAVITA only)** — `r_g2WorldMerge 1` default,
   `tr_ghoul2.cpp` `G2_MERGE_MAX 48`, `G2_ShaderMergeable`: eligible characters
   are skinned straight into world space (entity transform folded into the
   bone snapshot) and submitted as world geometry, so same-shader draws merge
   **across characters** with no modelview swap. Shaders with deforms,
   polygon offset, or per-entity rgbGen/alphaGen/tcGen are excluded and keep
   the stock path. JAVITA v1.0 changelog: "Character draws merge across NPCs
   that share materials." This is a *draw-call* mitigation, not a vertex one.
4. **Draw-distance discipline (both, different defaults)** — `r_distanceCull`
   clamps the map's `distanceCull` (frustum + zFar): JAVITA default `5000`,
   JK2VITA default `0` (off). Plus `r_forceFog` to mask the cut. World-side,
   not character-side: it does not cull NPCs inside the cap.
5. **Shadow distance falloff (JAVITA)** — `cg_shadowCasterRange 1024`:
   characters past it keep a blob instead of casting a stencil volume;
   upstream already had the simpler `r_shadowRange` gate in `tr_ghoul2.cpp`
   (`bInShadowRange`).

**Explicit negatives (searched both Vita trees):** no NPC AI think-rate change,
no distance-based AI culling, no ragdoll disabling or cap, no IK disabling,
no animation update-rate halving, no bone-count reduction, no crowd system
other than §1.2. The Vita answer to crowds is: thread it, GPU-skin it (JKA),
merge its draws (JKA), and optionally bias its LOD (JK2, off by default).

---

## 2. What OpenJK already has in-tree (upstream inventory)

Paths are upstream OpenJK (`code/` = SP, `codemp/` = MP mirrors the renderer
items). "Exists" means usable by a 3DS port with no new mechanism.

### 2.1 Ghoul2 / model LOD

| # | Mechanism | Where | Knobs |
|---|---|---|---|
| a | **In-file GLM LODs**: `mdxmHeader_t.numLODs`, same `numSurfaces` at every LOD, fewer verts/tris per surface; skeleton/frames shared across LODs | `code/rd-common/mdx_format.h` | asset-side only |
| b | **Distance LOD selection**: `G2_ComputeLOD` — `flod = 1 − projectedRadius(0.75·scale·radius) · r_lodscale`, `lod = flod · numLods`, clamped | `code/rd-vanilla/tr_ghoul2.cpp:834` (`R_AddGhoulSurfaces` caller) | `r_lodscale` default `10` (clamped ≤20), `tr_init.cpp` |
| c | **Global LOD bias** | same | `r_lodbias` default `0`, `CVAR_ARCHIVE_ND`; also raises MD3 LOD (`tr_mesh.cpp`) and gate in `tr_model.cpp` |
| d | **Per-instance LOD bias**: `CGhoul2Info::mLodBias`, set at creation or later; `G2_ComputeLOD` takes `max(r_lodbias, mLodBias)` | `code/game/ghoul2_shared.h:457`; `G2API_InitGhoul2Model(…, lodBias)`, `G2API_SetLodBias` in `code/rd-vanilla/G2_API.cpp:819,828`; exposed to game via `code/game/g_public.h:280`, `code/server/sv_game.cpp:745` | API only, **no cvar**. Notably *unused*: the only game-side call sites (`code/game/wp_saber.cpp:411,998,1006`) are commented out |
| e | **Force-minimum-LOD flag**: `RF_G2MINLOD` → `G2_ComputeLOD(ent, model, 10)` (bias 10 ⇒ lowest LOD after clamp) | `code/rd-common/tr_types.h:71`; `tr_ghoul2.cpp:2668` | used in-tree for fading player corpses: `code/cgame/cg_players.cpp:4805` (`RF_ALPHA_FADE|RF_NOSHADOW|RF_G2MINLOD`) |
| f | **Collision/trace LOD**: `G2_DecideTraceLod(ghoul2, useLod)` = `max(useLod, mLodBias)` clamped to `numLODs−1`; used by every trace-transform | `code/rd-vanilla/G2_misc.cpp:390`; callers `G2_misc.cpp:652,1636`, `G2_surfaces.cpp:318` | `G2API_CollisionDetect(…, int useLod, float fRadius)` — `code/ghoul2/G2.h`, `G2_API.cpp:2159,2188` (trace path additionally clamps with `r_lodbias` via `G2_DecideTraceLod(ghoul2[0], r_lodbias->integer)`, clamped 0–2). `fRadius` is the trace's fattening radius, **not** a culling radius. Caller-chosen per trace — saber/game code decides how cheap a trace is |
| g | **Whole-model frustum cull** before any LOD/skin work: `R_GCullModel` → `CULL_OUT` return | `code/rd-vanilla/tr_ghoul2.cpp` (`R_AddGhoulSurfaces`) | — |
| h | **Kill switch**: don't add Ghoul2 surfaces at all | same | `r_noGhoul2` (`r_noghoul2`, `CVAR_CHEAT`) |
| i | MD3 (non-Ghoul2) LOD: projected-radius in `tr_mesh.cpp` + `r_lodbias`; curve LOD: `r_lodCurveError` default `250` | `tr_mesh.cpp:212,228`, `tr_surface.cpp` | world/props only, not characters |

### 2.2 Skeleton / animation update

| Mechanism | Where | Note |
|---|---|---|
| **Lazy bone cache**: `CBoneCache::Eval/EvalLow` evaluates a bone only on first touch per frame (`mCurrentTouch`), recursively evaluating parents; unreferenced bones cost nothing | `code/rd-vanilla/tr_ghoul2.cpp` (`CBoneCache`), `EvalBoneCache` in `G2_misc.cpp` | the single biggest built-in saving: cost scales with *referenced* bones, not file bones |
| **Once-per-frame transform guard** (collision side): `G2_TransformModel` stamps `g.mMeshFrameNum = frameNum` so a model isn't re-transformed for multiple traces in one frame | `code/rd-vanilla/G2_misc.cpp` (`G2_TransformModel`) | render side has no equivalent cross-pass dedup except the bone cache itself |
| Per-bone anim timing/blending: `G2_TimingModel` computes current/new frame + lerp per bone; torso/legs can run different anims concurrently | `code/rd-vanilla/G2_bones.cpp`, `G2_ConstructGhoulSkeleton` / `G2_TransformGhoulBones` | **no throttling**: every visible model is re-posed and re-skinned every rendered frame; there is no half-rate, distance-rate, or "skip anim, reuse verts" path anywhere in-tree |
| Render smoothing of bones (`SmoothLow`, `mSmoothBones`) | `tr_ghoul2.cpp` (`CBoneCache`) | a *cost*, tied to ragdoll — see below |

### 2.3 NPC AI think rates

| Mechanism | Where | Note |
|---|---|---|
| `NPC_Think` reschedules itself at `level.time + FRAMETIME/2`; behaviour state (`NPC_ExecuteBState`) runs only when `NPCInfo->nextBStateThink <= level.time`, at `FRAMETIME` intervals — or `FRAMETIME/2` for saber NPCs of rank > `RANK_LT_JG` on `g_spskill ≥ 2` | `code/game/NPC.cpp:2365,2369,2455-2475` | fixed rates, **no distance term, no crowd term, no cvar**. Dead NPCs take `DeadThink` and only tick ICARUS on the same gate |
| ICARUS update gated by the same `nextBStateThink` for dead NPCs; living NPC scripts run inside BState | `NPC.cpp` (above) | scripting cost rides the AI rate, it isn't separate |
| Debug/freeze only: `d_npcai`, `d_npcfreeze`, `g_npcdebug` | `NPC.cpp:2537-2586`, `g_main.cpp:656` | cheat/debug, not performance knobs |

### 2.4 Ragdoll / IK

| Mechanism | Where | Note |
|---|---|---|
| Ragdoll entry: `G_RagDoll(ent, forcedAngles)` — humanoid check, speed/angle checks, then `G2API_SetRagDoll` + per-frame `G2API_AnimateG2Models(…, CRagDollUpdateParams)` with PCJ constraint solving in `G2_bones.cpp` (the `ragBones/Gs/Enew` blocks, ~4 `Multiply_3x4Matrix` per constraint iteration) | `code/game/g_main.cpp:1456-1884`; `code/game/g_public.h:344-345`; `code/rd-vanilla/G2_bones.cpp` | **no global on/off or count-cap cvar found**. `broadsword` (`g_broadsword`, default `1`, `g_main.cpp:699`) is the saber-realism cvar; the ragdoll gate that read it in `G_RagDoll` is commented out (`g_main.cpp:1462`), so do not rely on it as a ragdoll switch |
| Per-entity suppression: `client->noRagTime` (`-1` = never) — set for vehicle pilots, grip deaths, etc. | `code/game/g_shared.h:772`; call sites `SpeederNPC.cpp`, `g_vehicles.cpp`, `g_combat.cpp` | exists as a *mechanism*; a crowd policy that sets it is new code |
| IK: `G2API_SetBoneIKState` / IK move entry points in the G2 API surface (via `AnimateG2Models` params, `bg_pangles.cpp`) | `code/ghoul2/G2.h`; `code/game/bg_pangles.cpp:106-193` | no cvar; IK state is per-bone data set by game code |

### 2.5 What does **not** exist in OpenJK (searched, negative results)

- No crowd counter / crowd LOD of any kind.
- No animation or skinning update-rate throttling by distance or count.
- No distance-based AI think scaling; no NPC sleep/wake by range in SP game code.
- No ragdoll count cap; no "disable IK/ragdoll past N characters" knob.
- No GPU skinning anywhere (all skinning is CPU, §3); `rd-rend2` does not change
  the Ghoul2 vertex path's CPU nature for this purpose.
- No bone-count LOD: LOD changes geometry only; the skeleton is LOD-invariant.

---

## 3. Per-model cost model (from the transform path in code)

### 3.1 The path, per animated model per rendered frame

One visible NPC is **not** one Ghoul2 model: it is a `CGhoul2Info_v` — body
plus bolt-ons (saber, weapons) — and the skeleton is constructed **twice** per
frame in SP: once game-side (bolts, ragdoll/IK, anim via
`G2API_AnimateG2Models` → `G2_ConstructGhoulSkeleton`) and once renderer-side
(`R_AddGhoulSurfaces` → `G2_TransformGhoulBones`). Vertex transformation then
happens **up to three times** per surface per frame: render skin
(`RB_SurfaceGhoul`, `tr_ghoul2.cpp`), shadow pass (same function, second
surface), and collision re-transform (`G2_TransformModel` →
`R_TransformEachSurface`, `G2_misc.cpp`, into the server-supplied `CMiniHeap`
at 5 floats/vertex) for each `G2API_CollisionDetect` consumer (saber traces,
marks, gore) — mitigated only by the once-per-frame `mMeshFrameNum` guard
per trace *type* pass, not across all consumers.

**Stage A — Skeleton evaluation** (`G2_bones.cpp`: `G2_TransformBone`,
`G2_ConstructGhoulSkeleton`; cache in `tr_ghoul2.cpp`):

```
cost_A ≈ B_ref × ( decompress + blend + compose + hierarchy-multiply )
```
- `B_ref` = bones referenced by the model's surfaces/bolts, ≤ file bones.
  Format anchors from code: GLA bones are compressed-quaternion pool entries
  (`mdxaCompQuatBone_t`, 14 bytes, `mdx_format.h`); the humanoid skeleton's
  old-bone list in `tr_ghoul2.cpp` is 72 bones, and JAVITA's GPU palette caps
  a model at **86 bones** (`GXM_SKIN_MAX_BONES`) — treat **~70–86** as the
  humanoid range. Per bone: decompress two frames' quats from the pool,
  slerp/lerp by `G2_TimingModel`'s frame/lerp, compose a 3×4, then
  `Multiply_3x4Matrix` against the parent (36 mult + 27 add scalar; the file
  format stores `BasePoseMat`/`BasePoseMatInv` precisely to save runtime
  inverses). Bone overrides, IK and ragdoll PCJ solves add per-bone matrix
  multiplies on top (ragdoll: several per constraint, §2.4).

**Stage B — Vertex skinning** (`RB_SurfaceGhoul`; identical math in
`R_TransformEachSurface`):

```
cost_B ≈ Σ_surfaces  V_s × W̄ × ( 6 dot3 + weight-decode )
```
- Per weight: position = 3 dot products against the bone's 3×4 rows (+
  translation), normal = 3 more dot products. A dot3 is 3 mult + 2 add, so
  ≈ 18 mult + 15 add + weight decode (packed 10-bit weight extraction,
  `G2_GetVertBoneWeight`) per weight, plus the tess write.
- Format caps from `mdx_format.h`: `iMAX_G2_BONEWEIGHTS_PER_VERT = 4`,
  `iMAX_G2_BONEREFS_PER_SURFACE = 32` (5-bit slots), vertex record is a packed
  32-byte `mdxmVertex_t`. `W̄` (mean weights/vertex) is asset data, not code:
  **ESTIMATE 1.3–2.0** for humanoids (most verts sit in one bone's rigid
  region; joints carry 2–3).
- `V_s` is asset data. No `.glm` was measured for this task (no game data, by
  design). **ESTIMATE:** a JKA humanoid at LOD 0 is in the low thousands of
  verts across ~10–20 surfaces; each in-file LOD step typically removes
  roughly a third to a half of the verts. These two numbers are the model's
  softest inputs and should be replaced by a census from Nate's own PK3s
  before any budget is signed off (prior round flagged exactly this census
  as outstanding).

**Stage C — Per-NPC game cost** (not Ghoul2, but it is what makes the cliff a
*cliff* rather than a slope): `NPC_Think`/BState + saber-combat AI
(`AI_Jedi.cpp` et al.) + `ClientThink`/pmove + ICARUS, at the fixed rates in
§2.3, plus saber collision traces that trigger Stage B's re-transform.
Saber NPCs are the expensive class on every axis simultaneously: densest
models, most traces, fastest BState rate on hard difficulty.

### 3.2 Worked estimate at 6–8 saber NPCs — ESTIMATE, assumptions stated

Assumptions (all labelled, replaceable): LOD-0 humanoid `V ≈ 3,000` verts,
`W̄ ≈ 1.5`, `B_ref ≈ 70`; scalar ARM11 (no NEON — JAVITA's NEON path and the
Vita's Cortex-A9 do not transfer); ~50 cycles per weight-application
(6 dot3 + decode + accumulate + store, scalar VFP, cache-warm); ~400 cycles
per bone evaluation (decompress + slerp + compose + multiply, both
constructions); 30 fps target ⇒ 26.8 M cycles/frame at 804 MHz across all
cores, ~8.9 M cycles for an 8 ms single-core Ghoul2+AI allowance.

| Term | Per model / frame | ×8 NPCs | Notes |
|---|---|---|---|
| Skeleton eval (×2 constructions) | 70 × 400 × 2 ≈ 56 k cycles ≈ 0.07 ms | ≈ 0.6 ms | small; LOD-invariant — crowd-LOD does **not** touch this |
| Render skin (LOD 0) | 3,000 × 1.5 × 50 ≈ 225 k cycles ≈ 0.28 ms | ≈ 2.2 ms | the dominant Ghoul2 term; LOD 1–2 cuts it roughly in proportion to verts |
| Shadow re-skin (blob off / stencil on) | 0 to +1× render skin | 0 to +2.2 ms | why `cg_shadows` and JAVITA's caster range matter in crowds |
| Collision re-transform (saber-active) | ≈ render skin per full-model trace pass (5 floats/vert out, normals computed then discarded in `R_TransformEachSurface`) | ≈ +1–2 ms in a melee | the hidden second skin; `useLod` (§2.1f) is the existing lever |
| AI + pmove + ICARUS (Stage C) | not derivable from Ghoul2 code; porter evidence (Pandora/Pi, ch. 03) says this is comparable to the skinning term in real fights | — | measure, don't model |

**What dominates at 6–8 saber NPCs:** CPU vertex transformation — render skin
first, collision re-transform second — *not* skeleton evaluation (an order of
magnitude smaller) and not draw calls (tens of surfaces × 8 is trivial next to
~25–50 k weight-applications/frame). Three consequences:

1. **LOD is the right-shaped lever** (it cuts `V` directly), which is why
   JK2VITA's tiny bias patch is rational — but at its defaults it is off, and
   its uniform bias wastes detail on the near NPCs the player is duelling.
2. **GPU skinning (JAVITA) removes the render-skin term only.** Skeleton,
   collision re-transform and AI survive it untouched — consistent with
   JAVITA still needing the render-thread split, and with JK2VITA (no GPU
   skin) reaching for LOD instead.
3. **The cliff is superlinear in a melee, not linear in NPC count:** each
   added saber NPC adds its own skin *and* new trace pairs against every
   nearby model. That, plus fixed-rate AI, is the mechanism behind the
   ">5–6 active NPCs" reports on Pandora/Pi (ch. 03) — the count is where
   the sum crosses the frame budget on ~1 GHz-class single cores, and the
   ARM11 (slower per clock, no NEON) should be expected to cross it earlier
   without mitigations. **ESTIMATE / inference, not a measurement.**

---

## 4. Mitigation checklist — priced

Size key: **S** < ~100 LOC, days not weeks · **M** ~100–400 LOC + testing ·
**L** > 400 LOC / new subsystem / research risk. "Price" is for the 3DS port.

| # | Mitigation | Status | Size | Notes |
|---|---|---|---|---|
| 1 | Distance LOD (`G2_ComputeLOD` + `r_lodscale`) | **Exists in OpenJK** | — | §2.1b. Tune `r_lodscale` up for 3DS; free |
| 2 | Global `r_lodbias` (ship a nonzero default) | **Exists in OpenJK** | — | blunt: hits the player model too unless combined with #4's exemption idea |
| 3 | Per-instance `G2API_SetLodBias` crowd policy (e.g. bias far/dormant NPCs at spawn) | **API exists, policy must be written** | S | API is in-tree and exposed to game code (§2.1d) but its only call sites are commented out. A distance/crowd policy in game code is small |
| 4 | **JK2VITA crowd-LOD** (`r_ghoul2CrowdLod`/`Step`, prev-frame count, player exempt) | **Exists in JK2VITA only** | S to port | ~25 LOC in `G2_ComputeLOD` + counter + 2 cvars. Port to the JKA tree verbatim, then consider the improvement JK2VITA didn't make: sort/exempt by distance so near duelists keep LOD 0 (that improvement itself is S–M) |
| 5 | Force-min LOD for non-combatants (`RF_G2MINLOD`) | **Exists in OpenJK** | S to apply | renderer flag exists (§2.1e); setting it on distant/idle NPC refEntities from cgame is the new part |
| 6 | Cheaper saber/Ghoul2 traces (`useLod` ↑, trace at LOD 1–2) | **Exists in OpenJK** | S | `G2API_CollisionDetect(useLod, fRadius)` already parameterised (§2.1f); audit the saber/mark callers and raise `useLod` where precision allows. Directly attacks the hidden second skin (§3.2) |
| 7 | Render-thread bone snapshot + per-character job pool | **Exists in JAVITA/JK2VITA only** | M–L to port | `RB_PrepGhoulSkinMT` block (§1.4.1). New 3DS core budget differs (no 4th core without extra work); the snapshot discipline is required before *any* threaded skinning. Drop-on-overflow policy should become degrade-to-LOD on 3DS, not drop |
| 8 | World-space draw merge (`r_g2WorldMerge`) | **Exists in JAVITA only** | M | draw-call term only; worthwhile after #7, pointless before it |
| 9 | GPU skinning | **Exists in JAVITA only — and does not port** | L / research | sceGxm vertex-shader palettes have no PICA200 equivalent in the established 3DS renderer model (§1.3). Do not budget this as a port; if pursued, it is a Spike, with CPU skinning (§7 + LOD) as the shipping fallback |
| 10 | Half-rate skinning/anim for far NPCs (pose+skin at 15 Hz, interpolate or hold) | **Must be written** | M | no precedent in any tree. Biggest single saving available after LOD: halves Stage A+B for the far set. Needs care with saber traces (traces must use current poses for *combatants* — restrict half-rate to non-combatants) |
| 11 | Bone-count reduction at distance (skip finger/face/cape bones, freeze bolt-ons) | **Must be written** (mechanisms exist: `G2API_SetSurfaceOnOff`, bone overrides) | M | LOD never reduces `B_ref` today (§2.5). Even a coarse version (drop the leaf bones past a distance) cuts Stage A and the palette/copy size, not Stage B's per-vert cost |
| 12 | AI think-rate distance scaling (BState at 2×/4× interval beyond range bands; wake on damage/sight) | **Must be written** | M | §2.3 rates are fixed and cvar-less. Touches game feel — Jedi duels must stay at full rate; apply to non-engaged NPCs only. This is Stage C, likely co-dominant in real fights |
| 13 | Ragdoll cap (max N simultaneous ragdolls; beyond it, death anim + `noRagTime = -1`) | **Must be written** | S–M | suppression mechanism exists per-entity (§2.4); the counter/policy is new. Death piles are a distinct cost profile (PCJ solves in `G2_bones.cpp`) and the cheapest crowd win after LOD |
| 14 | IK off for non-player / distant characters | **Must be written** | S | IK is per-bone API state (§2.4); a policy that never enables it outside the player and cinematic NPCs is small, if IK usage in SP content cooperates — needs a content audit |
| 15 | Character distance cull (skip `R_AddGhoulSurfaces` beyond a cvar range, with fog) | **Must be written** | S | only the *world* has `r_distanceCull` (Vita trees); characters have frustum cull only (§2.1g). Pop-in risk makes this a last resort for SP, more acceptable for MP bots |
| 16 | Shadow discipline in crowds (`cg_shadows 1` blob default; distance-gate stencil) | **Mostly exists** | S | upstream `r_shadowRange` gate + JAVITA's `cg_shadowCasterRange` (Vita-only, S to port). Prevents the shadow re-skin term in §3.2 |

**Recommended order for the 3DS port:** 1+2 (tune, free) → 4 (port crowd-LOD,
then distance-rank it) → 6 (trace LOD audit) → 13 (ragdoll cap) → 7
(snapshot/jobs, the structural one) → 12 (AI distance rates, non-engaged
only) → 10/11 (half-rate + bone LOD, the new-code pair) → 8/16 (batching and
shadow polish). Item 9 (GPU skinning) is explicitly **not** on the shipping
path; it is a spike with a CPU fallback, per §1.3's hardware warning.

---

## 5. Caveats

- JAVITA/JK2VITA were read at their current `main` (shallow clones,
  2026-12-03); JAVITA README self-reports v1.1.0, JK2VITA v1.0.1 — matching
  GameBrew. Release-tagged trees were not diffed against `main`.
- Vertex/bone counts per character model are **estimates** (§3.2): the code
  gives caps and the humanoid bone range, but per-asset `V`/`W̄` require the
  `.glm` census from legally-owned PK3s, which was out of scope here.
- Cycle figures in §3.2 are an order-of-magnitude model for planning, built
  from the code's operation counts — they are not a substitute for the
  Spike-B hardware measurement, and they predict (as inference) that the
  crowd cliff arrives *earlier* on ARM11 than the ~5–6 NPCs reported on
  Pandora/Pi, not at a specific count.
