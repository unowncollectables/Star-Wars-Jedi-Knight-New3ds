# TEST CARD — Jedi Knight 3DS, Build 2 (Ghoul2 skinning benchmark)

**Your turn, Nate.** Total time: ~2 minutes, no input needed while it runs.

This is **NOT the game** — it's a CPU-only benchmark (no renderer) that prices the port's #1 risk: the Ghoul2 crowd cliff. It loads real character-model data extracted from your own .pk3s — Kyle (2,920 verts), Reborn (2,318 verts), 53-bone humanoid skeleton, real bone weights (mean 1.63 and 1.81 weights/vertex) — and times, per frame, for crowds of 1 / 4 / 6 / 8 NPCs:

- **SKEL** — skeleton compose
- **RENDER** — the render skinning pass
- **COLLIDE** — the collision re-transform (the hidden second skinning pass saber hit-traces pay for)
- **TOTAL**, plus a line scaling TOTAL to the planning number of 3,000 verts/NPC

Context: Spike B's PASS line is total game logic ≤8 ms/frame in a 6+ NPC saber fight. Ghoul2 skinning is the biggest single piece of that — AI/ICARUS are separate and not in this build. Round 2's code model estimated ~2.2 ms render skin + ~1–2 ms collision at 6–8 NPCs. This build replaces the estimate with your hardware's number.

## Install / copy

1. Install `jka3ds-BUILD2-SKINBENCH-178.cia` (~138 KB) with FBI. HOME title: **"Jedi Knight 3DS Build 2 178MB"**. The CIA is the verdict build — the 178 MB profile only takes effect via the CIA's RSF. (A `.3dsx` is included as a Homebrew Launcher alternative.)
2. **Required:** copy `benchdata.bin` (230,652 bytes) into `sdmc:/jka/`. The build creates the folder if missing. Without the file the log says `DATA NOT FOUND` and the bench aborts — that's a setup miss, not a failure.
3. The .pk3s are **NOT** needed for this build — the data was extracted from them beforehand.

New 3DS only. 178 MB profile, 804 MHz + L2.

## Run

1. Launch **Jedi Knight 3DS Build 2 178MB** from the HOME menu.
2. Watch the top screen — it runs by itself through both models × four crowd sizes, printing progress.
3. When it says **BENCH DONE**, press **HOME**, wait ~10 seconds.
4. Resume, then press **START** for a clean exit.

## Send back

- `sdmc:/jka/build2.log` — just the file, no summary line needed.

## What Ghost checks in the log

- `BUILD 2` header (first line carries the build number and tag)
- `MODEL` lines for both models
- The `NPCS=1/4/6/8` lines with SKEL / RENDER / COLLIDE / TOTAL
- The `SCALED-TO-3000V` lines
- `CHECKSUM`, `BENCH DONE`, `EXIT clean`

## What this decides

Whether Ghoul2 skinning at real crowd sizes fits the frame budget with room for AI + renderer (PASS trajectory), lands in the mitigation zone (the plan's priced knobs, in order: LOD tuning, crowd-LOD, trace LOD), or busts it (the crowd cliff is real and early). Your number picks the path.

## If it misbehaves

- **Black screen / hang:** note roughly when it happened, and send the log anyway — it flushes per line as it goes.
- **`DATA NOT FOUND`:** `benchdata.bin` isn't in `sdmc:/jka/` — copy it there and re-run.
