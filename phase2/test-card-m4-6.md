# Test Card — M4-6: Sentinel Discriminator Build (tag M4BOOT6)

**Build:** `builds/jka3ds-M4BOOT6.cia` — **frozen title**
`0x0004000004A4C200` (UniqueId 0x4A4C2, product CTR-P-JKM4),
**version 6.0.0** (TMD parse-back verified: raw 6144). Installs
OVER M4-5 (same title). Same Jedi Knight icon as M4-5.

## What this build is

M4-5's readbacks proved the rebuilt textures' GPU-side bytes are
wrong while everything CPU-side is provably right — but both bad
checksums shared a suspicious half-word, so one doubt survived:
maybe the CPU's readback of video memory itself lies. M4-6 is
the one isolated shot built to settle exactly that, three ways at
once. It changes nothing else: M4-5's retire-list fix stays in
(exonerated, harmless), the 2056/2083 checksums stay live, the
exit ladder is untouched.

About ten seconds after the menu appears, the build arms a
**sentinel test** by itself:

- It uploads the same test pattern three ways. The pattern is a
  position map: red increases left→right, green increases
  top→bottom, with a blue/white checkerboard — so a shifted or
  displaced copy is measurable, not just detectable.
  - **LEFT quad (white border) — CONTROL:** uploaded the ordinary
    synchronous way. Expected: perfect.
  - **MIDDLE quad (red border) — DEMOTE-VRAM:** forced through
    the exact demote-rebuild path that corrupts the menu font,
    into video memory.
  - **RIGHT quad (green border) — DEMOTE-LINEAR:** the same
    demote path, but the rebuilt texture lives in ordinary RAM.
- It then reads the GPU-side bytes back at four frame boundaries
  (+1, +2, +10, +60 frames after the rebuilds fire) and logs
  whether each matches, and if not, *what* actually landed
  (zeros? another texture's bytes? the right bytes at the wrong
  address?).
- The three quads stay on screen for the rest of the run, drawn
  last every frame, so your photo judges them directly — no font
  or menu art in between.

The three-way split your run decides:
- A quad's readbacks **converge to MATCH** at a later boundary →
  the copy lands late.
- Readbacks stay DIFF but the **photo shows the pattern
  correct** → the readback witness itself lies; every checksum
  verdict so far is suspect.
- Readbacks stay DIFF **and the photo shows the quad wrong** →
  the queued copy itself is broken, and the log's classification
  says what landed instead.

~2 minutes. No setup changes, no config files to swap.

## Setup (one-time, same as before)
1. Install `jka3ds-M4BOOT6.cia` (FBI) — overwrites the M4BOOT5
   title in place.
2. Game data already on SD: `sdmc:/jka/base/` with
   `assets0.pk3`–`assets3.pk3` (same folder as always).

## The test
1. Launch **Jedi Knight 3DS**. Boot to the main menu as usual
   (~15–40 s). The M4-5 A/B phase flip still happens ~2 s in —
   that's the old proof, ignore it.
2. **Wait ~30 seconds at the menu, touching nothing.** Around
   10 s in, three bordered squares appear across the middle of
   the screen and stay. The console will print
   `SENTINEL PHOTO POINT` when the readback sequence is done.
3. Take **ONE photo of the top screen** — the three quads are the
   whole verdict:
   - Each quad should show: red growing to the right, green
     growing downward, blue/white checkerboard.
   - Note which quads look right and which look wrong (and how:
     flat colour? noise? the pattern shifted or smeared?).
4. **Press START** to exit. It should exit cleanly to HOME, no
   crash dump, no hang.

## What to report back
- The photo.
- Per quad (left/middle/right): pattern correct, or wrong — and
  wrong how?
- Clean exit on START, or a hang/crash (and where)?
- Send the log either way: `sdmc:/jka/m4boot.log`. The lines
  that matter: `SENTINEL SETUP` / `SENTINEL TRIGGER`,
  `SENTINEL READBACK +1/+2/+10/+60` (MATCH or DIFF, plus
  landOff/srcOff/cross), `SENTINEL SUMMARY`, the
  `jkaGL DEMOTECHK` lines for 2056/2083, the exit ladder
  (`IN: START pressed` → … → `JKA3DS tag=M4BOOT6 EXIT clean`),
  and anything starting `EB-ERROR` or `M4 FATAL`.

## Known-expected quirks in this build
- The menu behind the quads is still the M4-5 picture (font may
  still smear) — this build doesn't fix the menu; it convicts
  the mechanism. Judge only the three quads.
- The quads sit on top of the menu for the whole run once armed;
  that's the design, not a glitch.
- The A/B phase flip at ~2 s and the early diagnostic flicker
  are the carried-over M4-4/M4-5 arms, as before.
- No sound (still baked off).
