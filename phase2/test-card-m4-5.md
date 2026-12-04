# Test Card — M4-5: Demote-Rebuild Conviction Build (tag M4BOOT5)

**Build:** `builds/jka3ds-M4BOOT5.cia` — **frozen title**
`0x0004000004A4C200` (UniqueId 0x4A4C2, product CTR-P-JKM4),
**version 5.0.0**. Installs OVER M4-4 (same title). **New icon:**
this is the first build with the real Jedi Knight icon (silver
JEDI KNIGHT lettering + blue light bar) — the HOME menu picture
changes from the old placeholder glyph.

## What this build is

M4-4's menu was, in your words, "just a garbled mess": the NoMip
fix fired perfectly in the log, but every texture it rebuilt came
out as gold noise on screen. M4-5 is built to kill that one defect
and prove it in the same run:

- **The fix:** the rebuild's texture uploads were being copied by
  the GPU from a staging buffer the code had already freed. The
  staging (and the texture object being replaced) is now kept
  alive until the GPU is provably done with it.
- **The proof, built in:** at the menu, the build first runs
  ~2 seconds with the fix's path switched OFF (the old M4-3
  behaviour — correct pictures, smudgy font), then switches it ON
  by itself. The log also checksums the actual GPU-side texture
  bytes after the rebuild — the thing no previous build ever read
  back.
- **Also in:** the splash/menu art now loads at up to double the
  old resolution (the 256-pixel cap that shrank it is raised to
  512 — the emulator gate killed a bigger jump as too hungry for
  the memory budget, so it ships bounded). The yellow bar stays
  fixed. The diagnostic arms from M4-4 still run.

~2 minutes. No setup changes, no config files to swap.

## Setup (one-time, same as before)
1. Install `jka3ds-M4BOOT5.cia` (FBI) — overwrites the M4BOOT4
   title in place.
2. Game data already on SD: `sdmc:/jka/base/` with
   `assets0.pk3`–`assets3.pk3` (same folder as always).

## The test
1. Launch **Jedi Knight 3DS**. Gold load bar walks, bottom screen
   logs. Boot ~15–40 s.
2. When the main menu comes up, **don't touch anything for ~10
   seconds**. The build runs its sequence by itself. Around ~2 s
   in, the menu picture will CHANGE once (the A/B switch flipping)
   — that's expected, it's the proof running.
3. **Wiggle the D-pad** a couple of times — the UI cursor should
   move between menu items.
4. Take **ONE photo of the top screen**. This photo is the whole
   verdict:
   - NEW / EXIT (and the other items): **crisp readable letters**,
     or still slabs/noise?
   - Menu art (ring, window frames, logo lockup): present as real
     art on the black background, or still gold noise blocks?
   - Corner block: still there? Frozen or changing?
5. **Press START — this step matters.** It should exit cleanly to
   HOME, no crash dump, no hang. (The exit has never actually been
   exercised in a log we received — the last run's log ended
   mid-menu. This build records the exit from the START press
   onward, so whatever happens is on record.)

## What to report back
- The photo.
- Text readable? Art real or noise? Corner block frozen/moving?
- Did the menu visibly change at the ~2 s mark?
- Clean exit on START, or a hang/crash (and where)?
- Send the log either way: `sdmc:/jka/m4boot.log` (same name as
  always). The lines that matter: `M4-5 DEMOTE A/B phase A/B`,
  the `jkaGL DEMOTECHK` lines (especially `READBACK-DEFERRED …
  MATCH`), the `demoted to non-mipmap` lines, the exit ladder
  (`IN: START pressed` → `M4 EXIT: client loop returned` →
  `M4 host: GL layer shutdown begin` → `done` →
  `JKA3DS tag=M4BOOT5 EXIT clean`), and anything starting
  `EB-ERROR` or `M4 FATAL`.

## Known-expected quirks in this build
- For the first ~2 s at the menu, the picture is the OLD
  behaviour on purpose (font smudgy, art correct) — the control
  half of the proof. Judge the menu by what it looks like AFTER
  the change, in your photo.
- Brief diagnostic flicker in the first seconds (the M4-4 arms:
  one frame with depth off, one frame drawing only the
  background) — the arms working, not a new defect.
- Menu background is black (the M4-4 clean frame); the menu's own
  art draws on top of it.
- The corner block should sit frozen for most of the run (the
  long freeze window); that's the cinematic arm, as before.
- No sound (still baked off).
