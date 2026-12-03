# TEST CARD — Jedi Knight 3DS, Build 3 (skinbench v2: the realistic number)

Your turn, Nate. One CIA + one data file, ~2 minutes, runs itself.
This is the follow-up to Build 2's scary 6.5 ms/NPC: the audit found
the bench was charging for work the game never does. Build 3 measures
the realistic case — and settles the two things only hardware can:
the true VFP cost (calibration section) and whether the optimised
asm skinning loop (the port's planned fix) actually delivers.

## Setup

1. Install `jka3ds-BUILD3-SKINBENCH-178.cia` with FBI (new icon:
   "Jedi Knight 3DS Build 3"; it coexists with Builds 1/2).
2. Copy `benchdata2.bin` into `sdmc:/jka/` (next to build2's
   benchdata.bin — different name, no clash). This file is extracted
   from your own .pk3s, same as before.

## Run

1. Launch **Build 3** from the HOME menu. Note: bounce on the way in?
2. It runs itself (~1–2 minutes, progress on screen, no input).
   Wait for **BENCH DONE**.
3. Press **HOME**, wait ~10 s, resume, press **START** — clean exit?

## Send back

- The file `sdmc:/jka/build3.log`
- One line: bounce? / HOME ok? / resume ok? / clean exit?

## What the log must show (Ghost checks these)

- `CALIB-DEP` / `CALIB-INDEP` — VFP latency/throughput in ns, with the
  implied cycles at 804 vs 268 MHz. This closes the audit's one
  unexplained residual and proves the clock.
- Per model: `SKEL-REAL`, `RENDER-REAL` per LOD, `CROWD-REAL` (8-NPC
  mix), `COLLIDE-REAL` per trace event, and `STEADY-PER-NPC` — the
  reconciled prediction is ≈2.3 ms render + ≈0.05 ms skeleton for
  Kyle (vs Build 2's 3.19 + 0.28 on inflated work).
- `OPT-CHECK ... MATCH` — the asm fast path's output verified against
  the C reference on-device; `RENDER-OPT` then prices the optimised
  loop (the number the skinning architecture banks on).
- Ends with `BENCH DONE` and `EXIT clean`.

## What this decides

- STEADY lands near prediction → the reconciliation is confirmed and
  the crowd plan (architecture doc) is built on measured ground.
- RENDER-OPT vs RENDER-REAL is the optimised-CPU lever, measured:
  it sizes mitigation A1 before anyone writes the engine version.
- CALIB pins the per-weight cost model — every future Ghoul2 number
  in this project gets computed from it.
