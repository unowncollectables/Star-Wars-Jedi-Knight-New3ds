# STAR WARS JEDI KNIGHT — M5B10 test card (first sound)

**Build:** `jka3ds-M5B10.cia` — version **15.0.0**, installs over
M5B9 (14.0.0), same title (0x0004000004A4C200). Data stays at
`sdmc:/jka/base/` — nothing to copy.

**Your turn** — this build gives the port its first sound.

**What's new:** the null sound stub is gone. M5B10 carries a
real NDSP backend (the engine's own mixer painting into a
looping DSP buffer at 22050 Hz stereo; the mix clock is the
DSP's own position, so audio advances on the audio clock, not
the frame rate). Everything else is M5B9 whole — including the
preview fix, whose verdict is still owed from the M5B9 card;
this run answers both if you walk the same path.

**One hardware prerequisite:** NDSP needs the DSP firmware
dump at `sdmc:/3ds/dspfirm.cdc` (the standard Luma3DS dump —
most CFW setups already have it). If it's missing, the build
logs `M5B10 SNDINIT FAILED` and runs silent rather than
crashing; the log line says so.

**Gate (Azahar, done):** `M5B10 SNDINIT ok` with your
dspfirm.cdc in place, SNDSTAT counters advancing and wrapping
sanely at the menu (dmaPos = 2× the DSP frame position, every
sample). The no-firmware path was also exercised: SNDINIT
FAILED logged, engine booted on silent — no crash.
**Audibility itself is hardware-owed** — the emulator proves
the backend lives and the clock moves; only your console can
prove it makes noise. Stated plainly: if the menu is silent
on hardware, that's the headline result, send the log.

## The run (~4 minutes)

1. Install `jka3ds-M5B10.cia`, launch it. **Check the bottom
   screen says M5B10** before you start.
2. **Listen at the menu.** Moving the menu focus should blip;
   selecting should click. Sound — or silence — is the #1
   receipt. (Volume up; the menu music/effects in this game
   are quiet-ish, the focus blips are the tell.)
3. Menu → **NEW** → difficulty → **NEXT** → character
   creation. **The preview pane photo is still the M5B9
   receipt** — character, sliver, or empty, it decides the
   preview's next rung.
4. **BEGIN** — if the map loads, **play about a minute**:
   footsteps, saber swings, NPC voices are the in-game sound
   receipts; the skinning split also needs the real work.
5. One photo of the **spawn view**, in passing (streaks?
   yellow? — owed since M5B3).
6. Exit with **START**.

## Receipts to read back (in load order)

- **Line 1 of the log:** `JKA3DS tag=M5B10`. The log is
  `sdmc:/jka/m5b10.log`.
- **Sound init (boot):** `M5B10 SNDINIT ok rate=22050
  channels=2 samplebits=16 samples=8192 chunk=1 ...` — or the
  `SNDINIT FAILED` line (check dspfirm.cdc if so).
- **Clock moving:** `M5B10 SNDSTAT submits=... dmaPos=...
  dspFramePos=...` lines — dmaPos advancing/wrapping is the
  audio clock ticking.
- **Your ears:** menu blips? creation? in-game? — noted in
  whatever words the run earns.
- **The pane photo** (step 3) — the M5B9 preview verdict.
- **BSP slot (fifth asking):** `M5B10 BSPSLOT serve
  size=8153500 (CM disk image)`.
- **Skinning, in game:** `M5B10 SKINSPLIT worker up core=2
  ...`, `M5B10 SKINCHK ... MATCH`, `M5B10 SKINFRAME ...
  mode=split ...`.
- **Clean exit:** `M5B10 SNDSHUTDOWN ok submits=...`.

## If it dies

Send the log (`sdmc:/jka/m5b10.log`) as-is. A sound-backend
death will sit right after the SNDINIT/SNDSTAT lines; anything
else follows the usual FUNNEL/slot witnesses.
