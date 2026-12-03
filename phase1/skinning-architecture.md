# Skinning architecture decision — Jedi Knight New 3DS port

Phase 1 analysis pass, Dec 3, 2026. Decision input: the reconciliation in
`skinbench-reconciliation.md` (realistic per-NPC cost ≈2.7 ms naive CPU;
8-NPC crowd ≈21.6 ms vs an ~8 ms Ghoul2 allowance at 30 fps) and Lane C's
PICA200 audit (`audit-lane-c-gpu-skinning.md`). Mitigation numbering is
Round 2 task6 §4's checklist.

## Recommendation up front

**HYBRID, sequenced — optimized CPU path first (it is needed under every
outcome), GPU render-skinning behind the Ghoul2 seam as a Spike B item
gated on a 2–3-day hardware micro-test, collision always on CPU.**

1. **Now (Phase 1/Spike B foundation):** optimized CPU skin loop +
   realistic-conditions policy (crowd-LOD, trace discipline). This path
   is the shipping fallback, the collision path, and the pre-GPU
   milestone path — it gets built no matter what.
2. **Gate (2–3 days, Spike A M0/M1 slack):** MOVA-from-attribute
   micro-test on Nate's hardware. This is the one unproven hardware
   fact under the GPU design.
3. **Spike B (+2–3 weeks FTE):** if the gate passes, GPU render skinning
   per-surface behind the Ghoul2 seam (JAVITA's architecture resized to
   96 uniforms). If it fails, the CPU stack below still closes the
   budget at 8 NPCs (tighter, with threading doing real work), and GPU
   drops to Lane C's rigid-split fallback or nothing.

Nothing in this decision touches Spike A's price or exit criteria
(5–7 weeks FTE): GPU skinning does **not** go through the GL layer
(§3.3), and Spike A's M3 already isolates renderer cost with
static-posed models.

---

## 1. Option A — optimized CPU path (the 16 mitigations, ordered, priced)

Starting point (reconciled, per NPC, duel range): SKEL 0.05 + RENDER
2.30 + extras 0.40 ≈ **2.75 ms**; crowd of 8 ≈ **21.6 ms** + collide
spikes. Target: ≤8 ms total Ghoul2 for 8 NPCs.

| Step | Item (task6 #) | Mechanism | Expected effect (arithmetic) | Size |
|---|---|---|---|---|
| A1 | **Optimized skin loop** (NEW, from Lane A) | asm/intrinsics inner loop: `vldmia` palette block loads, hoisted pos/nrm, **no per-slot `vmrs`** (break-on-zero — verified data property: zeros always trail), dedicated 1-weight fast path (47.6% of Kyle verts are 1-weight) | per-wapp 540 → target ~200–250 cyc (Lane A: +30–90 is C-fixable, the latency slice needs the instruction-mix change only asm gives). RENDER 2.30 → **~0.95–1.15 ms**. Build 3 measures this before we bank it | M |
| A2 | **Crowd-LOD** (#4 port + #1/#2 tuning) | JK2VITA's ~25-line prev-frame-count LOD bias ported to the JKA tree, **plus** the distance ranking JK2VITA lacks (near duelists exempt, player exempt via `RF_THIRD_PERSON` as upstream) | In an 8-crowd: ~3 near at LOD 0, ~5 pushed to LOD 1/2 (ON verts ×0.72/×0.40) → crowd render ×~0.65. After A1: 8-NPC render ≈ 8 × 1.05 × 0.65 ≈ **5.5 ms** | S (+S–M for ranking) |
| A3 | **Collide discipline** (#6 exists + NEW cache) | Keep stock `useLod=10` traces (LOD 3, free). **Add the per-frame transform cache upstream lacks** (Lane B §3.3: `mMeshFrameNum` is written, never read): one LOD-3 transform per NPC per frame, reused across sub-step traces | Collide spikes capped: ≤1 event/NPC/frame ≈ 0.7 ms naive, ≈0.3 ms after A1; only for bbox-hit NPCs during damage windows | S |
| A4 | **Half-rate far skinning** (#10) | Non-combatant NPCs beyond a range band re-pose/re-skin at 15 Hz (traces never consume stale poses — combatants exempt) | Far set's SKEL+RENDER ×0.5. In the A2 crowd: ~5 far × ~0.5 ms × 0.5 ≈ saves ~1.2 ms → crowd ≈ **4.3 ms** | M |
| A5 | **Threading** (#7) | Bone-snapshot + per-character skin jobs on the second core (JAVITA/JK2VITA shape, snapshot discipline first; degrade-to-LOD on overflow, not drop) | Doesn't reduce total CPU; moves ~half the skinning off the frame-critical core: main-core Ghoul2 ≈ **2–2.5 ms** of the ~4.3 | M–L |
| A6 | **Ragdoll cap** (#13) + **shadow discipline** (#16) | Max N simultaneous ragdolls (beyond → death anim + `noRagTime=-1`); ship `cg_shadows 1` (blob — already default, keeps shadow re-skin at 0) | Removes the uncapped event costs (reconciliation E5/R3) | S–M / S |
| A7 | AI distance rates (#12) | BState interval ×2/×4 for non-engaged NPCs | Stage C, not skinning — listed because in real fights it is co-dominant (task6 §3.2); priced in Spike B, not here | M |

**Option A total (8-NPC melee, after A1–A6): ≈4–4.5 ms Ghoul2 across two
cores (~2–2.5 ms on the main core) + capped collide spikes ≈0.3 ms per
hit NPC.** Fits the 8 ms allowance with margin. Cost: A1 M + A2 S/M +
A3 S + A4 M + A5 M–L + A6 S ≈ **4–6 weeks FTE** of Spike B work, most of
it needed for any architecture (A2/A3/A6 are policy, A5 is structural).

Risk: A1's target (200–250 cyc/wapp) is an estimate until Build 3
measures the asm loop on hardware; if A1 lands at only ~350, the crowd
total grows ~1.5× (≈6–7 ms across cores) — still inside budget, thinner.

## 2. Option B — GPU skinning via the clean-room renderer (Lane C)

**Feasibility: YES, reduced form** (Lane C §5). Deciding facts:

- PICA200's vertex shader is programmable (picasso/citro3d) and supports
  **attribute-driven indexed uniform fetch**: `MOVA` takes a per-vertex
  input register; format-1 instructions add `a0` to a uniform index —
  palette rows live in uniforms, which is exactly where relative
  addressing works (3dbrew, *GPU/Shader Instruction Set*).
- **96 float4 uniforms total** (citro3d `C3D_FVUNIF_COUNT 96`) is the
  whole palette store: minus MVP (4) and misc (2–4), ~88–90 vec4 =
  **29–30 bones per draw at 3 rows/bone**.
- Ghoul2 caps surfaces at 32 bone refs — and Lane B *measured* Kyle/
  Reborn per-surface bone-ref counts at **1–10**. Every humanoid surface
  fits the per-draw palette with room to spare; the 31–32-ref CPU
  fallback JAVITA needs is, on this content, a safety valve that may
  never fire.
- Precedent: working GPU skinning in public homebrew (Bash-09/3ds-rust,
  ~20-bone limit at 4 rows/bone — matches the arithmetic at 3 rows →
  ~30). The Capcom/MT-Framework claim is **rumour, unverified** (Lane C
  §3) and is not load-bearing here.

**Shape:** JAVITA transplanted — load-time bind-pose GPU buffers per
model (all LODs, shared across NPCs of a model), surfaces classified
1/2/4-weight, per-draw palette upload of the surface's bone subset
(≤30 × 48 B ≈ 1.4 KB), `MOVA`→`DP4` blend in a dedicated skinning
shader, per-surface CPU fallback. Palette cache across passes (shadow
re-draw reuses the upload).

**Arithmetic:** removes the RENDER term for classified surfaces.
Per NPC CPU becomes SKEL 0.05 + palette compose/upload (~19 surface
draws; 8 NPCs ≈ 115–230 KB uniform traffic/frame — Lane C §2.0.4,
budgeted, ~2 orders below the vertex traffic replaced) + extras ~0.4
≈ **0.5–0.7 ms**; 8-NPC crowd ≈ **4–5.5 ms CPU**, of which skinning
proper is ~0.5 ms total, plus collide as Option A3. GPU vertex cost:
~25 K verts × ≤4 weights — trivial for PICA200 at 400×240.

**Cost to Spike A: zero, if placed correctly** — skinning lives
**behind the Ghoul2 seam** (renderer-internal, like JAVITA's
`RB_GpuSkinAdd`), NOT through the GL layer: the layer keeps honestly
reporting no ARB vertex program (that honesty is what kills the glow
path), and the state cache gains a program/format switch-and-restore —
a sentence change in the scope (§2.9), not a redesign (Lane C §4.1).
**Price: +2–3 weeks FTE charged to Spike B** (buffer build/classify
0.5–1 wk, shader family + palette/cache + fallback wiring 1–1.5 wk,
crowd validation 0.5 wk), **plus the 2–3-day MOVA micro-test up front**.
Forcing it inside Spike A instead: M3 grows to ~2.5–3.5 wk, total
~7.5–9.5 wk — **not recommended** (Lane C §4.2).

**Stays on CPU regardless:** skeleton evaluation, palette compose,
collision re-transform (GPU output is unreadable and f24 — JAVITA also
collides on CPU), gore surfaces, all of AI/pmove/ICARUS. GPU skinning
removes the biggest Ghoul2 term; it does not repeal Stage C.

**Risks:** (i) MOVA-from-attribute has one residual hardware-quirk risk
(old vs current 3dbrew wording) — hence the micro-test gate;
(ii) uniform-upload traffic scales with surfaces × characters — the
palette cache is load-bearing in crowds; (iii) f24 precision — visual
only, never fed to gameplay (nothing does).

## 3. Option C — hybrid (RECOMMENDED)

GPU render skinning (Option B) for the render pass + the Option A CPU
stack for everything else, in this order:

1. **A1 optimized CPU loop** — needed for collide, fallback surfaces,
   and every milestone before the GPU path lands. (Build 3 prices it.)
2. **A2 crowd-LOD + A3 collide cache + A6 caps** — policy items, cheap,
   help both paths (GPU path still pays LOD-shaped *vertex* load and
   CPU collide).
3. **MOVA micro-test** (2–3 days, M0/M1 slack) → go/no-go for B.
4. **B GPU render skinning** (Spike B, +2–3 wk) with A-path as the
   per-surface fallback — the fallback is free because step 1 built it.
5. **A4 half-rate + A5 threading** as Spike B margin, sized by whatever
   the crowd measurements still demand; A7 (AI rates) judged on Spike B
   encounter captures, not on this audit.

**Expected end state (8-NPC melee):** CPU Ghoul2 ≈ 1.5–2.5 ms total
(SKEL 0.4 + uploads ~0.5 + extras ~0.8, collide spikes capped ~0.3/hit
NPC) with the render-skin vertex term on GPU; the frame's remaining
pressure is Stage C AI and the world renderer — i.e. the crowd cliff
stops being a *skinning* cliff. If the MOVA gate fails, the end state
is Option A's ≈4–4.5 ms across two cores — a worse but shippable
answer, which is why the CPU path is built first either way.

## 4. What would change this decision

- Build 3's asm loop measuring ≥350 cyc/wapp (A1 underdelivers) →
  GPU becomes load-bearing, micro-test moves earlier.
- MOVA micro-test failing on hardware → Option A only; revisit Lane C
  §2.1 (rigid-split) only if A also underdelivers.
- Spike B encounter captures showing Stage C (AI) ≫ skinning → A7
  promotes ahead of B.
