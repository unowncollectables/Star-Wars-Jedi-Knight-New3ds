# STAR WARS JEDI KNIGHT — M5B11 test card (the load, sixth asking)

**Build:** `jka3ds-M5B11.cia` — version **16.0.0**, installs over
M5B10 (15.0.0), same title (0x0004000004A4C200). Data stays at
`sdmc:/jka/base/` — nothing to copy.

**Your turn** — this build attacks the exact wall M5B10 died on.

**What's new:** M5B10's run got ~3.5 minutes into the world-asset
phase — deeper than any run before it — and died when a
4,194,349-byte whole-file read fell onto the shredded shared
heap (14 MB free, no 4.19 MB hole in it). M5B11 gives that class
of read its own house:

- **FSSLOT** — a reusable 5 MiB slot for transient whole-file
  reads in the 1–5 MiB band (claimed per read, released at
  free; if it's ever busy, the read falls back with a log line
  and nothing blocks). Model files (.glm/.gla) deliberately do
  NOT use it — they're read once and pinned for the session, so
  they ride the heap as they always have; the slot stays free
  for the reads that actually churn.
- **Every fallback now names its file.** The M5B10 killer is
  already identified from the emulator gate: the 4,194,349-byte
  read is `gfx/menus/main_background.tga`. Whatever the load
  throws this time, it will have a name.
- **LOAD STARTED, re-sited.** It never fired in M5B10 because
  the whole load runs inside a single frame call, where the
  old frame-loop trigger could never see it. It now fires off
  the map's own disk-image claim — provably at load start —
  and the 64 MiB parachute is released at that same moment, so
  its hole serves the load from the first big read instead of
  sitting out the run.

Everything else is M5B10 whole — the sound backend (proven by
your ears last run), the preview fix, the skinning split, the
three memory containers, all untouched.

**Gate (Azahar, done):** boot → menu on the ship CIA.
`M5B11 FSSLOT init OK backing=5242880`; the slot then served
9 transient reads and released every one — including the
4,194,349-byte menu background — refused all 6 player model
files by name, and never once fell back busy. Sound live,
clean exit. Character creation wasn't driven in the emulator
(the menu driving there is too lossy to certify focus; the
creation flow's own assets loaded through the same witnessed
paths) — **the load leg below is the real gate, and it's
yours, as ever.**

## The run (~6 minutes — the load now starts 3.5 minutes deeper than any before it)

1. Install `jka3ds-M5B11.cia`, launch it. **Check the bottom
   screen says M5B11** before you start.
2. Menu → **NEW** → difficulty → **NEXT** → character
   creation. (Sound and the preview character should both be
   there, as in M5B10.)
3. **BEGIN** — and let the load run. This is the sixth asking
   for the map, but the run now starts where M5B10 died: if
   the slot does its job, the world-asset phase that killed
   the last three builds is exactly what this one is built
   to survive.
4. If Yavin loads: **play about a minute** — walk around,
   swing the saber. The in-game skinning receipts (below)
   only exist if the split does real in-game work.
5. One photo of the **spawn view**, in passing (streaks?
   yellow? — owed since M5B3).
6. Exit with **START**.

## Receipts to read back (in load order)

- **Line 1 of the log:** `JKA3DS tag=M5B11`. The log is
  `sdmc:/jka/m5b11.log`.
- **Slot armed (boot):** `M5B11 FSSLOT init OK
  backing=5242880`.
- **Slot working (menu/creation):** `M5B11 FSSLOT serve
  size=... name=...` + `release` pairs — the menu background
  (size=4194349) is the headliner; `FSSLOT pin-class
  fallback ... name=models/players/...` lines are the model
  files correctly staying off the slot.
- **Load start (new witness):** `M5 LOAD STARTED
  (menu-initiated) frames=... (CM-claim witness, M5B11)` and
  `M5B11 PARACHUTE released at load start ...` — if these
  two lines are in the log, the re-sited trigger works.
- **BSP slot:** `M5B11 BSPSLOT serve size=8153500 (CM disk
  image)`.
- **The wall, if it's still there:** a `Z_Malloc(): Failed
  to alloc ... (TAG_FILESYS)` — this time the lines above it
  name the file and say which route it took (slot busy,
  pin-class, or a size outside the band). That names the
  next build.
- **The map:** `M5 MAP REACHED` — the line six builds have
  been chasing.
- **Skinning, in game:** `M5B11 SKINFRAME ... mode=split
  ...` and `M5B11 SKINCHK ... MATCH` under real play (the
  creation copies are already proven; in-game is the owed
  half).
- **Slot at exit (if the exit path prints it):** `M5B11
  FSSLOT size=5242880 state=free ...` — `state=held` with a
  name on the last serve would mean something pinned the
  slot; send the log either way.

## If it dies

Send the log (`sdmc:/jka/m5b11.log`) as-is. The death will
have a name and a route this time — that's the point of the
build.
