# TEST CARD — Jedi Knight 3DS, Build 1 (platform probe)

**Your turn, Nate.** Total time: ~1 minute (plus the optional .pk3 copy, if handy).

This is **NOT the game.** It's the platform skeleton: does the 178 MB memory mode actually take, does audio init, and can it see your game data on the SD card?

## Install / copy

1. Install `jka3ds-BUILD1-PROBE-178.cia` (~140 KB) with FBI. HOME title: **"Jedi Knight 3DS Build 1 178MB"**. The CIA is the verdict build — the 178 MB profile only takes effect via the CIA's RSF. (A `.3dsx` is included as a Homebrew Launcher alternative.)
2. **Optional — do it if handy, skip it if not:** copy your own `assets0.pk3`, `assets1.pk3`, `assets2.pk3`, `assets3.pk3` (from your PC JKA install's `GameData/base`, ~1.22 GB total) into `sdmc:/jka/base/`. The build creates `sdmc:/jka/` and `sdmc:/jka/base/` itself on first run, so run it once first if the folders aren't there yet. The test works without the .pk3s — the log just shows count 0.

New 3DS only. 178 MB profile, 804 MHz + L2.

## Run

1. Launch **Jedi Knight 3DS Build 1 178MB** from the HOME menu. Note any reboot bounce.
2. Wait for **READY** on screen.
3. Press **HOME**, wait ~10 seconds.
4. Resume the game.
5. Press **START** for a clean exit.

## Send back

- `sdmc:/jka/build1.log`
- One line: **bounce? / HOME ok? / resume ok? / clean exit?**

The log flushes per line, so a crash still leaves a record — send it anyway.

## What Ghost checks in the log

- `BUILD 1` header (first line carries the build number and tag)
- `MODEL new3ds=1`
- `APPMEMALLOC` limit reads **186,646,528 bytes / 178.0 MiB**, and the verdict line says **"MATCHES 178MB PROFILE"**
- Heap/linear readings and the `MALLOC-PROBE` (largest malloc)
- `NDSP` init ok
- `DATA-PK3` lines — every .pk3 found in `sdmc:/jka/base/` with sizes; count 4 and total 1,225,008,939 bytes if you copied them
- `ELAPSED` and `EXIT clean`

## What this decides

The 178 MB profile is confirmed on your hardware for this port — the same profile Serious Sam's Build 0 already proved on this console; this confirms the JK RSF/title behaves identically — and the SD data layout (`sdmc:/jka/`, `sdmc:/jka/base/`) is live.
