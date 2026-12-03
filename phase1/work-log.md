# Phase 1 work log — Jedi Knight 3DS (Dec 3, 2026)

Nate's instruction for this pass: "keep pushing all 3 of these hard even
tho ive had no starwars test yet." This pass gives JK its first two
hardware tests. Nate's rulings during the pass: (1) the picaGL
licence-email route is CLOSED permanently — picaGL code is never used;
the renderer is a clean-room GL-subset layer we write ourselves;
(2) picaGL's DESIGN may be studied and heavily inspired-from at the idea
level — no code text copied; (3) subagent fan-out authorized for speed.

## Hardware Test 1 — Build 1, platform probe (DONE, awaiting Nate's run)

`phase1/probe/` — the Sam Build 0 pattern retargeted: 178 MB profile
(SystemModeExt 178MB, 804 MHz, L2 — the ioQuake3DS-proven RSF shape),
house-style SD log at `sdmc:/jka/build1.log` (build number first line,
flush per line), APPMEMALLOC measurement with an explicit verdict line
against 186,646,528 bytes, heap/linear/malloc-probe readings, NDSP init,
HOME/suspend/START protocol. It also defines the port's SD layout —
`sdmc:/jka/` + `sdmc:/jka/base/` — and lists every `.pk3` mounted there
with sizes, count and total.
Deliverables in `builds/`: `jka3ds-BUILD1-PROBE-178.cia` (140,736 B,
product code CTR-P-JK01 verified in-file) + `.3dsx`; test card
`phase1/test-card-build1.md`.

## Hardware Test 2 — Build 2, Ghoul2 skinning benchmark (DONE, awaiting run)

Real data, no synthetic substitute was needed:
- `phase1/tools/extract_benchdata.py` walks `.glm` (MDXM v6) files
  exactly as OpenJK's `R_LoadMDXM` does (structs from `mdx_format.h`,
  weight unpacking = `G2_GetVertWeights/BoneIndex/BoneWeight` verbatim
  logic) and emits `benchdata.bin` (230,652 B) with LOD-0 positions,
  normals, and resolved (global bone, weight) pairs.
- Validation against the Phase 0 census is exact: Kyle 2,920 verts /
  2,948 tris / 82 surfaces; Reborn 2,318 / 2,878 / 81 — every number
  matches. Header bones 53, max referenced bone index 51 (a 53-bone
  palette covers both models). Mean weights/vertex now MEASURED:
  Kyle 1.626, Reborn 1.807 (task6's estimate band was 1.3–2.0).
- `phase1/skinbench/` times, per frame, for 1/4/6/8 NPCs: SKEL
  (palette compose), RENDER (render skin, 6 dot3/weight), COLLIDE
  (collision re-transform, pos-only, 5-float stride — the hidden second
  pass), TOTAL, and TOTAL scaled to 3,000 verts/NPC. Single core, -O2,
  VFP scalar (ARM11 has no NEON) — engine conditions. The same
  `bench_run.h` loop runs on host and device; only the clock differs.
- Host pre-measure (x86-64, throttled shared VM — order-of-magnitude
  only, NOT hardware evidence; two runs bracket it): per-NPC TOTAL
  ≈0.5–1.1 ms; at 8 NPCs, Kyle ≈4.0 ms and Reborn ≈6.1 ms in the
  cleaner run. Full output: `phase1/host-premeasure.log`. The ARM11
  number is the one that counts and it's Nate's run that produces it.
Deliverables in `builds/`: `jka3ds-BUILD2-SKINBENCH-178.cia`
(138,176 B, CTR-P-JK02 verified in-file) + `.3dsx` + `benchdata.bin`
(delivered with the build, never committed — extracted game data);
test card `phase1/test-card-build2.md`.

## Spike A prep — now THE renderer plan (DONE, paper)

`phase1/spike-a-gl-scope.md` (definitive, per Nate's ruling):
- The seam is `qgl.h` (373 qgl defines); rd-vanilla needs no structural
  change. Measured surface: **91 distinct qgl entry points** actually
  called (full census taken from the tree this pass).
- The glow gate (tr_init.cpp, verified in source): dynamic glow needs
  texture-rectangle + ARB vertex program + ≥4 texture units + NV
  combiners/ARB fragment program. Our layer reports none → the engine
  itself forces `r_DynamicGlow 0` → the whole tr_arb / NV-combiner /
  ARB-program set (14 entry points) is DEAD-BY-CAPABILITY, zero
  implementation. The census's 659 glow shaders get a static additive
  disposition, named per shader in the classification log.
- Remaining surface is bounded fixed-function: 2 texture units, 5
  classic TexEnv modes (MODULATE/ADD/BLEND/DECAL/REPLACE), client
  arrays as hot path, immediate mode as compatibility path, software
  matrix stack, display lists stubbed to record/replay (3 call sites).
- Shader plan dispositions all 1,782 DEGRADES by census reason, with a
  ≥4-stage multipass policy (249 shaders) and per-shader logging.
- Design lessons section: idea-level only — picaGL's gaps (no COMBINE,
  USHORT-only indices, stencil wrap ops, no mipmaps, stubbed
  ReadPixels, no stereo) become explicit requirements in our design;
  ioQuake3DS platform choices (178 MB RSF, core-2 render thread, NDSP
  dumb pipe, sdmc layout, static build) adopted as platform decisions.
  No picaGL code text anywhere near the tree.
- Build order M0–M5 with exit evidence per milestone; price refined
  from the Round 2 research figure (5–9 wk FTE) to **5–7 weeks FTE**
  to Spike A verdict on the dead-by-capability savings. Acceptance =
  plan §2.2's bands restated.

## Decisions / state carried forward

- picaGL: closed. Record: `phase0/picaGL-decision.md`. The licence
  email will never be sent; the fallback is the product.
- SD layout is now defined and shipped in Build 1: `sdmc:/jka/`,
  `sdmc:/jka/base/`, logs in the port folder.
- Still open (unchanged): JK2 data gap (no Jedi Outcast in Nate's
  Drive — blocks nothing until Phase 3); Spike C (taspir2 + t2_rancor
  RAM ceiling) still ahead, now unblocked by Build 1's proven layout;
  Spike B's full encounter build still wants Spike A's backend or a
  flat stub — Build 2 prices its Ghoul2 core in isolation first.

## Analysis pass — Build 2 reconciliation + architecture + Build 3 (Dec 3, 2026, later)

Nate's Build 1/2 logs came back: Build 1 PERFECT (verdict file
`hardware-verdict-builds1-2.md`); Build 2's 6.5 ms/NPC was ~20-30x the
Round 2 model for a whole crowd. Three audit lanes (fanned out):

- **Lane A (bench forensics)** `audit-lane-a-bench-forensics.md`:
  no bugs; per-wapp 540 cyc decomposes as ~50 math + 30-90 codegen +
  150-250 genuine scalar-VFP latency on in-order VFP11 + 20-60 L2
  streaming + ~100-200 residual (VFP11 real throughput; clock caveat
  flagged, unlikely). SKEL's pose generator overstates engine compose
  3-10x (only 0.28 of 6.5 ms).
- **Lane B (engine path)** `audit-lane-b-engine-path.md` (+ parser):
  only flags==0 surfaces transform — Kyle 19/82 surfaces, ON verts
  2599/1863/1037/686 by LOD (bench overstates 11-14%); engine render
  math ~0.81x bench shape (normal from bone 0 only); collide is
  event-gated (bbox hit + damage-capable saber move), at LOD 3 via
  useLod=10, and — CORRECTION to Round 2 — the mMeshFrameNum stamp
  does NOT dedupe, repeat traces re-transform. Distance LOD never
  engages under ~32 m at stock r_lodscale.
- **Lane C (GPU skinning)** `audit-lane-c-gpu-skinning.md`: FEASIBLE
  in reduced form — PICA200 MOVA + relative uniform addressing gives
  attribute-driven palette fetch; 96 vec4 uniforms = ~29-30 bones per
  draw at 3 rows/bone; measured per-surface bone refs are only 1-10,
  so per-surface subsets fit easily. Homebrew precedent exists
  (3ds-rust); Capcom claim is rumour. Lives behind the Ghoul2 seam,
  +2-3 wk on Spike B, zero Spike A delta, gated on a 2-3-day MOVA
  hardware micro-test.

**Reconciliation** (`skinbench-reconciliation.md`): realistic
steady-state ≈ **2.7 ms/NPC** (render 2.30 + SKEL ~0.05 + extras ~0.4;
collide 0 steady-state, ~0.7 ms per trace event when hit). 8 NPCs
≈ 21.6 ms naive — crowd cliff confirmed real but ~2.4x smaller than
Build 2 suggested; Round 2's model error was the 50-cycle wapp.

**Architecture** (`skinning-architecture.md`): HYBRID, sequenced —
optimized CPU loop first (A1), crowd-LOD + collide cache + caps,
MOVA micro-test gate, then GPU render skinning in Spike B with the
CPU path as per-surface fallback. CPU-only stack closes the 8-NPC
budget at ~4-4.5 ms across two cores if the gate fails.

**Build 3 (skinbench v2)** built and supplied: CALIB (vmla latency/
throughput + clock), SKEL-REAL (precomputed-table compose),
RENDER-REAL (engine shape, ON data, all LODs + 8-NPC crowd mix),
RENDER-OPT (asm 1-weight fast path with vldmia palette loads +
optimised C, self-checked on-device), COLLIDE-REAL (LOD 3 per
event). New extractor `tools/extract_benchdata2.py` (ON surfaces,
all LODs, weight-class sorted; counts verified against Lane B
exactly). CIA CTR-P-JK03 verified in-file. Test card:
`builds/test-card-build3.md`. Awaiting Nate's run.
