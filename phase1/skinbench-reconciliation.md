# Skinbench reconciliation — bench 6.5 ms → expected in-game ms per NPC

Phase 1 analysis pass, Dec 3, 2026. Inputs: Nate's Build 2 hardware log
(`~/workspace/user/files/build2.log`), the three audit lanes in this folder
(`audit-lane-a-bench-forensics.md`, `audit-lane-b-engine-path.md`,
`audit-lane-c-gpu-skinning.md`), Round 2 `task6-ghoul2-cost.md`, OpenJK HEAD
`e0d2d8e` (clone at `~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK`,
paths below relative to its `code/`).

**Short version:** the bench's *math* is honest and its *work definition* is
not the game's. Per weight-application the bench and the engine pay the same
scalar-VFP price (~540 cycles — the Round 2 model's ~50 was the single
biggest error in the programme so far). But the bench skins ~11–14% more
verts than the game ever transforms, does ~24% more math per vert than the
engine's render loop, charges a full collision re-transform to every NPC
every frame when the game charges a quarter-size one only to NPCs actually
being hit, and books a skeleton-compose figure that is mostly harness
fiction. Net: **expect ≈2.7 ms per visible NPC per frame in a duel
(steady state), not 6.5 ms** — and the crowd cliff is still real: that is
≈21 ms of skinning at 8 NPCs before mitigations.

---

## 1. Where the 6.5 ms goes (device, Kyle, per NPC per frame)

Build 2 log, NPCS=1 (identical per-NPC at 4/6/8 — scaling is exactly linear):

| Term | ms | Basis the bench charges |
|---|---|---|
| SKEL | 0.276 | 52-bone palette compose, incl. a per-bone pose generator |
| RENDER | 3.189 | 2,920 verts (ALL surfaces), 4,747 wapps, 6 dot3/wapp |
| COLLIDE | 3.038 | same 2,920 verts, pos-only, every NPC, every frame |
| **TOTAL** | **6.503** | |

Per weight-application (wapp): RENDER 540 cycles, COLLIDE 514 cycles
@ 804 MHz (Lane A §1). Round 2's model assumed ~50.

### 1.1 The per-wapp gap (540 vs ~50) — Lane A's decomposition

| Component | cycles/wapp | Basis |
|---|---|---|
| The math, ideally scheduled | ~50 | Round 2 model; host floor ~58 cyc/wapp on OoO x86 + SSE corroborates the math itself is ~50–90 anywhere (Lane A §4–§5) |
| Harness codegen / loop structure | +30–90 | 77 insns/wapp emitted vs ~30 ideal; source restructuring buys only 1.0–1.3× on host and barely changes ARM codegen — landing this slice needs intrinsics/asm, not tidier C (Lane A §3) |
| Genuine scalar-VFP latency/issue cost of this loop shape on in-order VFP11 | +150–250 | ~27 FP ops/wapp in ~4-deep dependent `vmla` chains at 5–7 cyc latency; ~20 load-use pairs/wapp; 4× `vcmp`+`vmrs` scoreboard drains per vertex (2.37 of 4 slot visits are dead slots) |
| Memory streaming | +20–60 | 128 KB vertex stream from L2 (32 KB L1D); palette (2.5 KB) is L1-resident, not a factor |
| **Residual (unexplained)** | **~+100–200** | Most likely VFP11-on-MPCore real throughput under this dependency mix; host experiments cannot see it. One flagged alternative — the core not actually at 804 MHz — is unlikely (Build 1 proved the same CIA exheader's 178 MB mode applied) but not directly clock-verified; Build 3 carries a calibration section to close it (§4) |

Diagnostic anchor: COLLIDE does half RENDER's flops but costs 95% as much —
the loop is load/latency-bound, not flop-bound. **Consequence: the real
engine, skinning in this same scalar form, pays this same per-wapp price.**
No reconciliation below assumes a cheaper per-wapp; cheaper per-wapp is an
*optimization* question (architecture doc), not an audit finding.

**Bench bugs: none that change the numbers** (Lane A §5): checksums match
host↔device exactly, no malloc/logging/IO inside timed sections,
`osGetTime` 1 ms resolution is 0.04% at these section lengths. Two
*misrepresentations* (not bugs): SKEL's pose generator (§2.3) and the
whole-model/no-gating work definition (§2.1–2.2).

---

## 2. Line-by-line reconciliation: bench → in-game

Per visible NPC per rendered frame, duel range, stock settings
(`cg_shadows 1`, `r_lodscale 10`), Kyle (Reborn in brackets where different).

### 2.1 RENDER: 3.189 → ≈2.30 ms

| # | Line | Factor | Evidence |
|---|---|---|---|
| R1 | Verts skinned: 2,920 (all 82 surfaces) → **2,599** (19 ON surfaces) [Reborn 2,318 → **2,003**, 18 ON] | ×0.89 [×0.86] | Only `mdxmSurfHierarchy_t.flags==0` surfaces are ever transformed — renderer `tr_ghoul2.cpp:2269`, collision `G2_misc.cpp:548`. The other 63–64 are 46 three-vert `*` bolt tags + 17 `*_off` dismember caps (Lane B §1, measured from Nate's pk3s) |
| R2 | Per-vert math: bench 6 dot3 × W̄ (pos+normal blended per weight) → engine ≈3 dot3 (normal, **bone 0 only**, `tr_ghoul2.cpp:2971-2973`) + ~3·W̄ dot3 position (1-wt direct, 2-wt lerp trick, ≥3 per-weight; `:2977-3068`). At W̄(ON)=1.65 [1.85]: ≈8.0 [8.6] vs 9.9 [11.1] dot3-equiv/vert | ×0.81 [×0.78] | Lane B §2.1. (ON-vert W̄ measured: Kyle 1.65, Reborn 1.85) |
| R3 | Shadow re-skin: not in bench → **+0** at default `cg_shadows 1` (blob; no re-skin). At `cg_shadows 2/3` within `r_shadowRange` 1000 u it would be +1× render skin | ×1.00 | Lane B §2.3 (`tr_ghoul2.cpp:2299-2332`, `cg_main.cpp:357`) |
| | **RENDER in-game ≈ 3.189 × 0.89 × 0.81 ≈ 2.30 ms** [Reborn ≈ 2.634 × 0.86 × 0.78 ≈ 1.77 ms] | | |

Caveat: R1/R2 scale the flop-shaped part; the bench's per-slot fixed
overheads (Lane A §2.1) scale with verts/slots visited, which the engine
also reduces (ON verts only, same slot structure) — 0.72× combined is
Lane B's figure and this doc adopts it.

### 2.2 COLLIDE: 3.038 → 0 steady-state; ≈0.7 ms per trace event, event-gated

| # | Line | Effect | Evidence |
|---|---|---|---|
| C1 | Bench charges every NPC every frame. Game: traces reach `G2API_CollisionDetect` only from `sv_world.cpp:776,784`, only when the cheap bbox test hits that NPC first (`sv_world.cpp:732`), and saber traces (`wp_saber.cpp:2506-2517`) fire only during damage-capable saber moves, per blade, sub-stepped every 8 units of blade travel. Idle/out-of-combat NPCs: never traced | steady-state term **deleted** | Lane B §3.1–3.2 |
| C2 | Trace LOD: all saber/projectile callers pass `useLod=10` → `G2_DecideTraceLod` (`G2_misc.cpp:390`) clamps to **LOD 3**: Kyle **686** ON verts [Reborn **521**] per transform, not 2,920 | ×0.24 per event (verts) | Lane B §3.4 |
| C3 | **Correction to Round 2:** the `mMeshFrameNum` stamp does NOT dedupe — `G2_misc.cpp:629` writes it unconditionally and nothing reads it as a guard; `G2API_CollisionDetect` re-transforms on *every* call (`G2_API.cpp:1918-1923`). An NPC hit by N trace sub-steps in one frame pays N transforms. (The *pose* is deduped via `mSkelFrameNum`/`G2_NeedsRecalc`, `tr_ghoul2.cpp:2701-2712`.) | event cost ×N during swings | Lane B §3.3 |
| C4 | Per-event cost: engine transform is the full 6-dot3/wapp shape (`G2_misc.cpp:460-468`, normal computed then discarded, 5 floats/vert stored) — but the pass is load/latency-bound (Lane A), so per-wapp ≈ bench COLLIDE's. 686 verts × ~1.6 wapp/vert ≈ 1,100 wapps × ~514 cyc ≈ **0.70 ms per event** [Reborn ≈ 0.55] | ≈0.7 ms × events | Lane A §1 + Lane B §3.4 |
| | **COLLIDE in-game: 0 ms steady-state; ~0.7 ms spikes for NPCs actually being hit, multiplied by sub-steps (a hard swing frame could charge one NPC 2–3 events ≈ 1.4–2.1 ms)** | | |

No ICARUS caller exists; marks/gore use `G2API_AddSkinGore` (event-only,
up to 3 LOD transforms per mark, Lane B §5.4).

### 2.3 SKEL: 0.276 → ≈0.05 ms

Bench SKEL is mostly harness fiction: `sk_local_quats` runs an LCG + 3
libm `sqrtf` + 12 `vdiv` per bone *per compose* (`skin_core.h:56-91`) —
Lane A §2.2 estimates it overstates engine palette compose 3–10×.
Engine reality: one pose per NPC per frame (46 of 53 bones referenced by
ON surfaces; lazy `CBoneCache` touch-eval), **shared** across render and
collision passes via the `mSkelFrameNum` gate — Round 2's "constructed
twice" is corrected to once (Lane B §5.1, §5.3). At Round 2's ~400
cycles/bone: 46 × 400 ≈ **0.02–0.07 ms**. Book **≈0.05 ms**.

### 2.4 What the bench omits that the engine pays (add back)

| # | Item | Est. | Evidence |
|---|---|---|---|
| E1 | 82-node hierarchy walk + override lookup + skin-name strcmp scan (≤35 compares) per ON surface, per pass; `AllocRS`/drawsurf insertion | small, per-surface | Lane B §2.2 (`tr_ghoul2.cpp:2239-2440`) |
| E2 | Index re-emission: all indices unrolled into `tess.indexes` per surface per pass (Kyle ON: 2,761 tris → 8,283 writes) + `RB_CheckOverflow` | small | Lane B §2.1 (`tr_ghoul2.cpp:2906-2925`) |
| E3 | Shade stage per-vertex work over tess arrays (lighting/fog/dlight) — generic Q3 backend cost, not skinning, but real per-vertex CPU in a CPU-backend world | unmeasured; belongs to Spike A frame split | Lane B §5.4 |
| E4 | Saber hilt bolt-on model: separate GLM, 589 LOD-0 verts, 1 bone — ≈ +0.3–0.4 ms at bench per-vert rates when drawn (estimate) | +~0.35 | Lane B §5.2 (glm-census) |
| E5 | Ragdoll PCJ solves when active (no cap in-tree) | event-driven cost, uncapped | Lane B §5.4; task6 §2.4 |
| | **Book E1+E2+E4 ≈ +0.4 ms/NPC** (E3/E5 excluded, flagged) | | |

### 2.5 Distance LOD gives nothing at stock settings

`G2_ComputeLOD` (`tr_ghoul2.cpp:834`) with `r_lodscale 10`: a humanoid
(radius ~64 u) stays LOD 0 until **~32 m**, LOD 1 to ~48 m, LOD 2 to
~97 m (Lane B §4, math shown there). Every NPC you can duel is LOD 0.
LOD only becomes a crowd lever if the port *changes* policy (crowd bias /
raised lodscale) — that's a mitigation (architecture doc), not an audit
correction.

### 2.6 Frustum culling

Whole-model sphere only (`R_GCullModel`, `tr_ghoul2.cpp:2590`); no
per-surface cull. The bench's all-NPCs-visible assumption matches a
crowd-in-view frame, which is the case that matters. No correction.

---

## 3. The reconciled number

Per visible NPC per frame, duel range, stock settings, naive scalar code:

| Term | Bench | In-game |
|---|---|---|
| SKEL | 0.276 | ≈0.05 |
| RENDER | 3.189 | ≈2.30 |
| COLLIDE | 3.038 | 0 steady-state (+≈0.7/event when hit) |
| Engine extras (E1+E2+E4) | — | ≈+0.40 |
| **TOTAL (Kyle)** | **6.503** | **≈2.75 ms** (range 2.5–3.0) |

Reborn scales to ≈2.3 ms by the same arithmetic (1.77 render + 0.05 +
~0.45 extras at its vert counts).

**Crowd projection (naive CPU path, reconciled):**

| NPCs | Bench said | Reconciled | vs 8 ms Ghoul2 allowance (task6) |
|---|---|---|---|
| 1 | 6.5 ms | ~2.7 ms | fine |
| 4 | 26.0 ms | ~10.8 ms | over |
| 6 | 39.2 ms | ~16.2 ms | 2× over |
| 8 | 52.1 ms | ~21.6 ms | 2.7× over — cliff confirmed |

Plus collide spikes during saber exchanges (C4) and Stage C AI/pmove
(task6 §3.1 — never part of this bench) on top.

**How the two estimates were both wrong:** Round 2's model got the work
definition roughly right (it modelled ON-ish LOD-0 skinning + gated
collide ≈ 4.3 ms for *eight* NPCs) but its 50-cycle/wapp was ~10×
optimistic for scalar VFP on an in-order ARM11 — the model's error.
The bench measured per-wapp honestly but charged a work definition
~2.4× heavier than the game's — the bench's error. The truth is the
product: realistic work × honest per-wapp ≈ 2.7 ms/NPC.

---

## 4. What Build 3 settles

The reconciliation still rests on three things only hardware can close:
(1) Lane A's ~100–200 cycle/wapp residual and the 804 MHz clock
assumption — a calibration section (dependent vs independent `vmla`
chains) settles both readings; (2) the optimized-CPU-loop lever
(intrinsics/asm: `vldmia` palette loads, no per-slot `vmrs`, 1-weight
fast path for the 47.6% single-weight verts) — Lane A prices it at
+30–90 cycles/wapp from C restructuring alone, more from asm; Build 3
measures an asm fast path on device; (3) the realistic-conditions
number itself — Build 3 re-runs the bench with ON-surface data at all
LODs, engine math shape, engine-shaped SKEL, and LOD-3 event collide,
so the ~2.7 ms prediction gets a measured counterpart. See
`test-card-build3.md`.
