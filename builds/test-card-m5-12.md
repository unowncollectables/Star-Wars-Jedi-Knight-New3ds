# STAR WARS JEDI KNIGHT — M5B12 test card (the load, seventh asking + THE WITNESS)

**Build:** `jka3ds-M5B12.cia` — version **17.0.0**, installs over
M5B11 (16.0.0), same title (0x0004000004A4C200). Data stays at
`sdmc:/jka/base/` — nothing to copy.

**Your turn** — this build attacks the exact wall M5B11 died on,
and it brings the new logger with it.

**What's new:**

- **MAPGLA — a house for the per-map skeleton.** M5B11's run
  cleared every wall we'd containered and died ~9 seconds into
  the load, in Game Initialization, on Yavin's own cinematic
  skeleton (`_humanoid_yavin1.gla`, 2,178,413 bytes). Three
  correct rules composed into the hole: the transient slot
  refuses model files by name (a rule written for the SESSION
  skeleton, which the big-file slot holds), and the shared heap
  had 20 MB free in 8,470 pieces — no 2.18 MB hole. M5B12 adds a
  dedicated 11 MiB slot claimed by name for exactly this class
  (`_humanoid_<map>.gla` — the session file can't match the
  pattern and keeps its own slot). It's sized from a census of
  all 32 per-map skeletons in the game data; the biggest
  (Korriban 2's, 10,464,695 bytes) fits with room. One honest
  funding note: the slot's memory comes from the console's
  linear heap, not the main heap — the emulator gate proved the
  main heap is completely full at menu time, and carving there
  broke a menu font read. The gate receipts the linear heap's
  free space before and after (45.4 MB → 33.9 MB), so there's
  room and it's measured, not hoped.
- **THE WITNESS comes to Star Wars** (Sam got it first; this is
  the second adoption). The build streams its witness live to
  The Witness app on your PC while you play — if the game ever
  parks mid-load again, the stream shows exactly which doorway
  it stopped in, as it happens, and the same lines land in
  `sdmc:/jka/m5b12-witness.log` on the card as the record of
  truth. Nothing changes on screen; the bottom screen stays
  the clean status line.

Everything else is M5B11 whole — FSSLOT, BSPSLOT, the hunk
region, BIGSLOT, the sound (proven by your ears), the preview,
the skinning split, all untouched.

**Gate (Azahar, done):** boot → menu on the ship CIA.
`M5B12 MAPGLA init OK backing=11534336 (linear heap, free
before=45442048 after=33907712)`; menu reached; zero allocator
failures; the witness file flowed end to end (288 sample lines;
the emulator refuses the actual network sends, and the client
says so itself in its own log — the stream's live proof is
yours to give on hardware). Character creation wasn't driven
in the emulator (same lossy menu driving as M5B11's gate) —
**the load leg below is the real gate, and it's yours, as
ever.**

## The run (~6 minutes)

1. **Start The Witness app on your PC first** (it should be
   listening before the console boots, so the session's first
   lines are captured). No config needed — the console
   broadcasts on the default port; if your network eats
   broadcast, say so and we'll set the unicast file instead.
2. Install `jka3ds-M5B12.cia`, launch it. **Check the bottom
   screen says M5B12** before you start.
3. Menu → **NEW** → difficulty → **NEXT** → character
   creation. (Sound and the preview character should both be
   there, as in M5B11.)
4. **BEGIN** — and let the load run. This is the seventh
   asking for the map. The phase that killed M5B11 — Game
   Initialization, ~9 seconds in — is exactly what MAPGLA is
   built to carry.
5. If Yavin loads: **play about a minute** — walk around,
   swing the saber. The in-game skinning receipts (below)
   only exist if the split does real in-game work.
6. One photo of the **spawn view**, in passing (streaks?
   yellow? — owed since M5B3).
7. Exit with **START**.

## Receipts to read back (in load order)

- **Line 1 of the log:** `JKA3DS tag=M5B12`. The log is
  `sdmc:/jka/m5b12.log`.
- **Witness armed (boot):** `M5B12 WITNESS live tag=JK/12
  core=2 file=sdmc:/jka/m5b12-witness.log` — and on the PC,
  The Witness should show a `JK/12` session flowing.
- **Slot armed (boot):** `M5B12 MAPGLA init OK
  backing=11534336 (linear heap, free before=... after=...)`.
- **Load start:** `M5 LOAD STARTED (menu-initiated) ...
  (CM-claim witness, M5B12)` and `M5B12 PARACHUTE released at
  load start ...`.
- **BSP slot:** `M5B12 BSPSLOT serve size=8153500 (CM disk
  image)`.
- **The M5B11 wall, answered:** `M5B12 MAPGLA serve
  size=2178413 name=models/players/_humanoid_yavin1/
  _humanoid_yavin1.gla` — this line, in Game Initialization,
  is the build's whole point. (A `MAPGLA busy fallback` or a
  fresh `Z_Malloc(): Failed to alloc` at the same spot names
  what M5B13 has to do instead.)
- **The map:** `M5 MAP REACHED` — the line seven builds have
  been chasing.
- **Skinning, in game:** `M5B12 SKINFRAME ... mode=split
  ...` and `M5B12 SKINCHK ... MATCH` under real play.
- **Slots at exit:** the exit dump carries `M5B12 MAPGLA
  size=11534336 state=... serves=...` beside the FSSLOT line
  — `state=held` is the expected shape mid-session (the map's
  skeleton is a model pin); send the log either way.

## Returnables

- `sdmc:/jka/m5b12.log` — the engine log.
- **The Witness capture from the PC app** (the `JK/12`
  session) — if the run parks anywhere, the capture shows
  the doorway; if it flows start to finish, it's the first
  clean JK stream on record.
- `sdmc:/jka/m5b12-witness.log` — the on-card copy of the
  same lines (the cross-check).

## If it dies

Send the log as-is, plus whatever The Witness captured. The
death will have a name, a route, and — for the first time — a
live witness that was watching the exact moment it stopped.
