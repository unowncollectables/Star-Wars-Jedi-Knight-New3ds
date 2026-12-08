# STAR WARS JEDI KNIGHT — M5B13 test card (the allocator fix, the witness that retries, and the eighth asking for the load)

**Build:** `jka3ds-M5B13.cia` — version **18.0.0**, installs over
M5B12 (17.0.0), same title (0x0004000004A4C200). Data stays at
`sdmc:/jka/base/` — nothing to copy.

**Your turn** — this build fixes the exact thing that killed
M5B12, teaches the witness to keep knocking, and — for the
first time — gives you hands that can actually play if the
map loads.

**What's new:**

- **The allocator's geometry is fixed.** M5B12 died with
  5,125,972 bytes free in its workspace arena — in 2,607
  fragments that could never merge, because every block
  recorded a slightly smaller size than the space it
  actually occupied, so the merge check never matched. The
  fix makes every block's recorded size equal its true
  extent, in every arena that shares the allocator. In the
  emulator gate the healed arena took a 5.7 MB peak and
  settled back to **one free block spanning the whole
  backing**. A torture gate (300 mixed-size alloc/free
  cycles + the exact overlap pattern that killed M5B12)
  passes all four legs.
- **A dedicated slot for image decodes.** The 4 MB decode
  that died now has its own single-holder slot (IMAGESLOT,
  8 MB, funded from the console's linear memory where there
  was room), claimed before the arena ever sees it. The
  menu alone used it 68 times in the gate.
- **The witness can't be silenced at birth.** M5B12's
  stream died on a single failed socket attempt — no retry,
  no reason recorded. Now: a retry ladder (a fresh attempt
  every 5 seconds until the stream is up, every failure
  named with its error), and **beacon auto-discovery** —
  the console listens for The Witness app's beacon and
  adopts it as the target, so **JK/13 should appear in the
  app on its own**, no config, no broadcast luck.
- **You can play now (G1–G3).** ZR = attack, ZL =
  alt-attack, C-stick = look, and in-game the circle pad
  becomes movement (up/down = forward/back, left/right =
  strafe). Menus work exactly as before (pad = mouse
  there). This is the minimum viable set — Force keys,
  weapon select and friends are still owed.
- **The etc= A/B rides along** (separate short exercise
  below) — one binary, a marker file picks the arm.
- **Config writes are atomic now** (temp + rename, the
  saves' own pattern) — a power cut mid-write can't
  corrupt `openjk_sp.cfg` anymore.
- One honest non-item: the **music arena** the censuses
  prescribed is built but ships **unfunded** — every size
  we priced (12, 8, 5 MB) starved the menu phase in the
  gate, on *both* heaps, and the layout record names the
  exact budget lines. Music still loads the M5B12 way;
  its allocations are at least named in the log now.
  Funding it is M5B14's layout item #1.

**Gate (Azahar, done):** churn twin — ARENACHURN legs 0–3
**PASS**, then boot → menu, zero allocator failures. Ship
CIA — boot → menu, zero failures; slot receipts
`MAPGLA init … free before=45442048 after=33907712` and
`IMAGESLOT init OK backing=8388608 (linear heap, free
before=33907712 after=25519104)`; witness file flowing.
The census twin (boots straight into the load) **passed
every point M5B12 died at** — MAPGLA serve, BSPSLOT serve,
88 decode-slot serves — and died much later in the
emulator's texture phase with its linear memory nearly
out (see the LINEAR receipt below; the emulator's packing
isn't the hardware's, which is exactly why that number
matters on your run). Character creation still can't be
driven in the emulator — **the load leg below is the real
gate, and it's yours, as ever.**

## The run (~8 minutes)

1. **Start The Witness app on your PC first.** This time
   watch for the receipt: **a `JK/13` session should appear
   on its own** once the console boots (the app beacons,
   the console adopts it). If it only ever shows broadcast
   traffic, say so — the log will say which side failed.
2. Install `jka3ds-M5B13.cia`, launch it. **Check the
   bottom screen says M5B13** before you start.
3. Menu → **NEW** → difficulty → **NEXT** → character
   creation. (Sound and the preview character should both
   be there, as in M5B11/M5B12.)
4. **BEGIN** — the load, eighth asking. The phase that
   killed M5B12 was the world-texture phase, ~3.5 minutes
   in, on the main menu backdrop's own 4 MB decode. That
   decode now has a slot with its name on it.
5. If Yavin loads: **play about two minutes** — and this
   time you can: **ZR swings the saber, C-stick looks,
   circle pad moves and strafes.** First in-game checks of
   the new input, plus the skinning receipts below.
6. One photo of the **spawn view**, in passing (streaks?
   yellow? — owed since M5B3).
7. Exit with **START**.

## Receipts to read back (in order)

- **Line 1 of the log:** `JKA3DS tag=M5B13`. The log is
  `sdmc:/jka/m5b13.log`.
- **Witness (boot):** in the app — the `JK/13` session
  appearing on its own. In the log: `M5B13 WITNESS live
  tag=JK/13 …` and, once adopted, `W31NET beacon adopted
  target=… (unicast)`. If the stream ever had to retry,
  each failed attempt is a named `W31NETERR` line — send
  them; that's the fix working, not failing.
- **Slots armed (boot):** `M5B13 MAPGLA init OK
  backing=11534336 (linear heap, free before=... after=...)`
  and `M5B13 IMAGESLOT init OK backing=8388608 (linear
  heap, free before=... after=25519104)`.
- **Input armed (boot):** `M5B13 IN irrstInit rc=0x00000000
  (ok) - ZL/ZR + C-stick live (G1/G2)`.
- **Creation:** `M5B13 SKINCHK ... MATCH` (×4) and
  `M5B13 SKINFRAME ... mode=split` at the preview; sound
  stat line as before.
- **Load start:** `M5 LOAD STARTED (menu-initiated) ...`
  and `M5B13 PARACHUTE released at load start ...`.
- **The skeleton:** `M5B13 MAPGLA serve size=2178413
  name=models/players/_humanoid_yavin1/
  _humanoid_yavin1.gla`.
- **BSP slot:** `M5B13 BSPSLOT serve size=8153500 (CM disk
  image)`.
- **The M5B12 wall, answered:** in the world-texture phase,
  `M5B13 IMAGESLOT serve size=4194304` — the main_background
  decode, in its slot. (If a decode ever misses the slot,
  the new `M5B13 workspace arena miss ...` line names it —
  no more convicting by size.)
- **The map:** `M5 MAP REACHED` — the line eight builds
  have been chasing.
- **In game:** `M5B13 SKINFRAME ... mode=split` +
  `SKINCHK ... MATCH` under real play; and by your hands:
  ZR attacks, ZL alt-attacks, C-stick looks, pad strafes.
  Music allocations print as `M5B13 MUSIC arena miss
  size=...` lines on this build (the arena is unfunded —
  expected, named, not an error).
- **Exit dump:** the workspace arena should read
  `freeblocks=1` (or close to it after real churn) — the
  geometry fix's signature. Send the log either way.
- **Linear headroom (new, important):** every zone dump now
  prints `M5B13 LINEAR free=...`. In the emulator's census
  run the load's texture phase ate linear down to
  572,544 bytes by texture #2382 — if your run dies in the
  texture phase, **that number is the verdict**: under
  ~1 MB means the texture phase starved, and the next
  build shrinks the decode slot to hand ~3 MB back
  (already priced). If it reads comfortably higher, the
  emulator was lying about packing and we keep the room.

## The etc= A/B (separate, ~4 minutes, two boots)

Do this whenever — it doesn't need the load.

1. **Boot 1 (Arm A, default):** launch, go to character
   creation. Photograph the **menu backdrop** and the
   **creation pane** (the character panel skins). The log
   line: `jkaGL M5B13 ETCAB arm=A (shipped ETC1 policy)`.
2. **Boot 2 (Arm B):** create an empty file at
   `sdmc:/jka/etc-ab-armb` (any content), relaunch, same
   two photographs. Log line: `jkaGL M5B13 ETCAB arm=B
   (bypass: ...)`.
3. **Read it this way:** the backdrop is the *control* —
   it must look **identical** in both photos. If it
   differs, tell me and stop: the build leaked a second
   variable and the run is void. The pane is the *witness*:
   clean in B + static in A → the ETC texture format is
   convicted; static in both → ETC is acquitted and the
   pane joins the backdrop mystery; clean in both → the
   static is already dead in this tree. Delete the marker
   file when you're done (Arm B makes world loads heavier
   — don't load a map in Arm B).

## Returnables

- `sdmc:/jka/m5b13.log` — the engine log.
- **The Witness capture from the PC app** (the `JK/13`
  session).
- `sdmc:/jka/m5b13-witness.log` — the on-card copy of the
  same lines (the cross-check).
- The A/B photographs (backdrop + pane, both arms).

## If it dies

Send the log as-is, plus whatever The Witness captured.
Wherever it stops, the stop now has a name, a route, and a
witness that kept knocking until it got in.
