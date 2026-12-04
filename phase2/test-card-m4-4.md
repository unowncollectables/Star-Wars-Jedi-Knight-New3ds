# Test Card — M4-4: Menu Fixes + Art Arms (tag M4BOOT4)

**Build:** `builds/jka3ds-M4BOOT4.cia` — **frozen title**
`0x0004000004A4C200` (UniqueId 0x4A4C2, product CTR-P-JKM4),
**version 4.0.0**. Installs OVER M4-3 (same title, no new icon).
This is the fix build for the three M4-3 menu defects, plus a
one-run bisection for the missing menu art:

1. **Yellow bar — fixed.** At menu entry the build presents one
   clean black frame, so the loading screen's leftover progress
   fill can't survive into the menu. (The splash picture goes with
   it — the menu now sits on black; that's expected, not a new bug.)
2. **Slab text — fixed (we believe).** The font texture was being
   built with a mip chain despite being registered NoMip, which
   smeared glyph alpha at menu scale. The layer now honours NoMip.
   NEW / EXIT should read as actual letters.
3. **Missing menu art + corner block — instrumented, not yet
   fixed.** In the first seconds at the menu, the build runs a
   fixed sequence of diagnostic arms by itself (depth off for one
   frame, full state re-emit for one frame, one frame where only
   the fullscreen background draws, then a long window where the
   background-video texture is frozen). Because menu frames are
   never erased, anything an arm makes appear STAYS on screen —
   your photo reads the result, and the log names the arm that did
   it. The moving block in the top-left corner is that frozen
   video texture: during the freeze window it must stop changing
   while the rest of the menu keeps animating.

~2 minutes. No setup changes, no config files to swap.

## Setup (one-time, same as before)
1. Install `jka3ds-M4BOOT4.cia` (FBI) — overwrites the M4BOOT3
   title in place.
2. Game data already on SD: `sdmc:/jka/base/` with
   `assets0.pk3`–`assets3.pk3` (same folder as always).

## The test
1. Launch **Jedi Knight 3DS**. Gold load bar walks, bottom screen
   logs. Boot ~15–40 s.
2. When the main menu comes up, **wait ~10 seconds** (the arms run
   themselves; the video freeze is active by then).
3. **Wiggle the D-pad** a couple of times — this moves the UI
   cursor. Watch the top-left corner: does any part of the block
   follow the D-pad? (Settles whether part of the block is the
   cursor drawn wrong.)
4. Take **ONE photo of the top screen**. What we're reading:
   - Yellow bar: gone?
   - NEW / EXIT: crisp letters or still slabs?
   - Menu art (ring, window frames, logo lockup): any of it
     appeared on the black background?
   - Corner block: still there? Frozen, or still changing?
5. **START** — should exit cleanly to HOME, no crash dump, no hang.

## What to report back
- The photo.
- Bar gone? Text readable? Any art? Corner block frozen/moving?
- Did the D-pad move anything in the corner?
- Clean exit, or a hang/crash (and where)?
- Send the log either way: `sdmc:/jka/m4boot.log` (same name as
  always). The lines that matter: `M4 MENU CLEAN FRAME`,
  `M4-4 ARM B/C/D/E` markers, the `jkaGL CENSUS2` lines, the
  `demoted to non-mipmap` line for the font, the exit bracket
  `M4 host: GL layer shutdown begin` → `done`, and anything
  starting `EB-ERROR` or `M4 FATAL`.

## Known-expected quirks in this build
- Menu background is black now (clean frame) — the splash is gone
  by design; the menu art may or may not appear on it (that's what
  the arms are deciding).
- For the first second or two at the menu, individual frames are
  diagnostic frames (one has depth off, one draws only the
  background) — a brief flicker then is the arms working, not a
  new defect.
- The corner block should sit frozen for most of the run (the
  freeze window is long); it may start changing again near the
  ~20-minute mark — far past this test.
- No sound (still baked off).
