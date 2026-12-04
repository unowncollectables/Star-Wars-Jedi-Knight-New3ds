# JK Build 3 hardware verdict — Nate's log, Dec 3, 2026
BENCH DONE, EXIT clean. Realistic case CONFIRMED on hardware:
- STEADY-PER-NPC: Kyle 2.930 ms (SKEL 0.166 + RENDER LOD0 2.764);
  Reborn 2.401 ms (0.165 + 2.235). Matches the reconciliation's ~2.7 ms.
- CROWD-REAL 8 NPCs mixed LOD (2xLOD0+3xLOD1+3xLOD2): Kyle set TOTAL
  16.181 ms; Reborn set 13.706 ms.
- COLLIDE LOD3 per event: 0.682 / 0.545 ms (event-driven only, as audited).
- RENDER-OPT asm fast path: NO gain vs C (2.800 vs 2.764 Kyle) though
  OPT-CHECK = MATCH (correct). Bottleneck is not 1-weight codegen.
- CALIB vmla: 48.68 ns/iter dep and indep alike (39.14 cyc @804 MHz).
