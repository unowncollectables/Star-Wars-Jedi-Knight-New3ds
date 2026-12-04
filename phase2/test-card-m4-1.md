# Test Card — M4-1: Real OpenJK Client Boot (tag M4BOOT)

**Build:** `builds/jka3ds-M4BOOT.cia` (UniqueId 0x4A4C0) — the first
build where the REAL `openjk_sp` client boots on the 3DS: its own
Com_Init/CL_Init, its own main menu, rd-vanilla on our GL layer.
~2 minutes.

## Setup (one-time, same as the harness builds)
1. Install `jka3ds-M4BOOT.cia` (FBI).
2. Game data on SD: `sdmc:/jka/base/` with `assets0.pk3`–`assets3.pk3`
   (your own Jedi Academy data — same folder the M2/M3 harness used).

## The test
1. Launch **Jedi Knight 3DS (M4BOOT)**. A gold load bar walks the
   bottom of the top screen through named stages (host stage, engine
   lines) while the bottom screen logs progress.
2. Boot takes ~15–40 s on hardware. Watch for the client's own
   main menu: the JEDI ACADEMY logo background with the menu items
   (Single Player / Setup / Quit era list) on top.
3. **D-pad up/down** — does the menu highlight move? **A** on an
   item (Setup is safe) — does it react? **B** backs out.
4. **START** (or HOME) — the app should exit cleanly to the HOME
   menu, no crash dump, no hang.

## What to report back
- Did the load bar walk and reach the menu?
- **Do the menu item labels show, and is the picture the right way
  up?** (In Azahar emulation the logo frame came up rotated 180°
  and the labels weren't visible — the emulator's display path
  proved unreliable, so your screen is the deciding verdict.)
- Did D-pad/A do anything visible?
- Clean exit, or a hang/crash (and where)?
- If anything looks wrong, grab the log: `sdmc:/jka/m4boot.log`
  (SD → `jka/m4boot.log`). The lines that matter most:
  `M4 MENU REACHED`, the last `M4 frames=` line, and anything
  starting `EB-ERROR` or `M4 FATAL`.

## Known-expected quirks in this build
- No sound (sound init is baked off for M4-1; NDSP lands in M4-4).
- The menu background video is a still frame (the GL layer's
  texture-streaming stub) — expected, not a hang. The frame counter
  in the log keeps climbing regardless.
- First boot is slower (menu load ~10 s of engine time).
