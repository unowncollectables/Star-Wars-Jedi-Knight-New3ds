# STAR WARS JEDI KNIGHT — M5B7 test card (the second-core build)

**Build:** `jka3ds-M5B7.cia` — version **12.0.0**, installs over M5B6 (11.0.0),
same title (0x0004000004A4C200). Data stays at `sdmc:/jka/base/` — nothing
to copy.

**What this build is:** M5B6 whole (ETC1, ring staging, copy release)
plus four things:

- **Ghoul2 skinning runs on the second core** — your "if star wars is
  same way fix that shit": it was single-core, and skinning was
  52–55 ms of the ~80 ms character frame. The renderer's skinning now
  goes to a worker thread on core 1, with a byte-exactness proof
  running in the build (below).
- **The load's giant requests each have a named reservation** instead
  of fighting over the fragmented heap: the hunk traffic (the M5B6
  precache death, 1,142,214 B) gets a 13 MiB region; `_humanoid.gla`
  (11,802,401 B) gets a 12 MiB slot; the BSP disk image (8,153,500 B)
  claims the M5B6 BSP slot at server init — the renderer then reads
  it from there, the hand-off the engine was always designed for.
- **The filesystem arena's backing is retired** (accounting stays).
  The gate showed its reserved megabytes starved the main heap worse
  than the churn it quarantined; ordinary file reads ride the heap
  again, with the giants above removed from it.
- **The build identifies itself:** the log is `sdmc:/jka/m5b7.log`,
  and the bottom screen shows **M5B7** at boot and at the menu.

## The run (~4 minutes)

1. Install `jka3ds-M5B7.cia`, launch it. **Check the bottom screen says
   M5B7** before you start — that's the receipt the install took.
2. Menu → **NEW** → difficulty → character creation → **BEGIN** — the
   same run as the M5B6 card. This load has died four times, each time
   one stage later; the receipts below are in load order.
3. If the map loads: **play about a minute** — walk around, swing the
   saber, let a couple of NPCs move. The skinning split needs real
   in-game work, not a still frame.
4. One photo of the **spawn view**, in passing (streaks? yellow? —
   still owed, fifth build).
5. Exit with **START**.

## Receipts to read back (in load order)

- **Line 1 of the log:** `JKA3DS tag=M5B7` — instant attribution.
- **Skinning proof (menu/creation already):** `M5B7 SKINCHK ... MATCH`
  lines (four expected, zero DIFF) and `M5B7 SKINSPLIT worker up
  core=1 ...` — the split proving itself byte-exact while the
  character preview renders.
- **Hunk witness (precache — the M5B6 death):** `M5B7 HUNKCENSUS serve
  size=1142214`-class lines, and in the zone dumps `M5B7 HUNKREGION
  size=13631488 ... fallbacks=0`. M5B6 died in precache on a
  1,142,214 B hunk request with 25 MB free; that request is now
  served by the hunk region.
- **GLA witness (precache):** `M5B7 BIGSLOT serve size=11802401` —
  the humanoid animation file in its own slot instead of the heap.
- **BSP slot (server init):** `M5B6 BSPSLOT serve size=8153500
  (CM disk image)` — the slot's first-ever hardware serve. It stays
  held for the map (the renderer reads the image from it); the
  release prints at map change or shutdown.
- **MAP REACHED** — then `M5B7 CENSUS in game: ... skin thread
  role=Ghoul2 skin worker core=1 ... jobs enqueued=... workerticks=
  ...` — the split's timesheet under real load.

## If it dies

Send the log (`sdmc:/jka/m5b7.log`) as-is. The failure branch prints
the heap + every arena/slot/region state at the death, so one log
answers where it stopped.
