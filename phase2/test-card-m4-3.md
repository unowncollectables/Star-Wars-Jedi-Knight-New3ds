# Test Card — M4-3: Submit Census (tag M4BOOT3)

**Build:** `builds/jka3ds-M4BOOT3.cia` — **frozen title**
`0x0004000004A4C200` (UniqueId 0x4A4C2, product CTR-P-JKM4),
**version 3.0.0**. From M4-3 on, every M4 build uses this same
title and updates in place — no more new icon per build. Contents:
M4-2 (row flip + real TexSubImage2D) plus a **submit census**:
when the menu comes up, the build logs the next 80 draw
submissions to the log file — each one named with its screen rect,
texture, mean colour, and blend/alpha state. Nothing about the
rendering itself changes; this build exists so the log can tell us
exactly what the menu is drawing (the missing button art, the slab
text, and the yellow bar). Also folded in invisibly: an ABI fix
(`-fno-short-enums`, the Sam hazard caught on paper — no visible
change, it protects future savegames). ~2–3 minutes.

## Setup (one-time, same as before)
1. Install `jka3ds-M4BOOT3.cia` (FBI). It sits beside M4BOOT2 as
   its own icon one last time — future M4 builds will overwrite
   THIS title instead of adding new ones.
2. Game data already on SD: `sdmc:/jka/base/` with
   `assets0.pk3`–`assets3.pk3` (same folder as always).

## The test
1. Launch **Jedi Knight 3DS (M4BOOT3)**. Gold load bar walks, bottom
   screen logs. Boot ~15–40 s.
2. When the main menu comes up, take **ONE photo of the top screen**
   (same framing as the M4-2 menu photo if you can — the census in
   the log gets cross-checked against it).
3. **START** — should exit cleanly to HOME, no crash dump, no hang.

## What to report back
- The photo.
- Clean exit, or a hang/crash (and where)?
- Send the log either way: `sdmc:/jka/m4boot.log` (same name as
  before — this build overwrites it). **The census in the log is
  the payload of this test**: the lines that matter are
  `M4 CENSUS ARMED`, the ~80 `jkaGL CENSUS #…` lines after it,
  `jkaGL CENSUS DONE`, and anything starting `EB-ERROR` or
  `M4 FATAL`.

## Known-expected quirks in this build
- The menu will very likely look the same as M4-2 (splash frame
  showing through, slab text) — this build diagnoses, it does not
  fix. The photo is a cross-check, not a verdict on new rendering.
- No sound (still baked off; NDSP is M4-4).
- First boot is slower (menu load ~10 s of engine time).
