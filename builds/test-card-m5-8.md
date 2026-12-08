# STAR WARS JEDI KNIGHT — M5B8 test card (the printf-crash fix)

**Build:** `jka3ds-M5B8.cia` — version **13.0.0**, installs over M5B7
(12.0.0), same title (0x0004000004A4C200). Data stays at
`sdmc:/jka/base/` — nothing to copy.

**Your turn** — this is the build that answers M5B7's crash.

**What happened on M5B7:** the run died in character creation's
precache — the engine formatted a print whose `%s` argument was the
integer 2, and the C library walked address 0x2 until it faulted.
The dump couldn't name the call site. The source hunt for this build
found the following, stated plainly:

- **A live defect cluster of the exact crash class, fixed:** M5B7's
  own seven skinning prints (SKINSPLIT / SKINCHK / SKINFRAME /
  SKINVERIFY) were missing their first argument, so an integer sat
  where a string pointer belongs. They never ran in your creation-only
  run — the first in-game skinned frame would have hit them.
- **The specific precache site did not convict from source** — every
  print reachable in precache checks out on its face. So the funnel
  itself is now instrumented: **every renderer print leaves a
  `M5B8 FUNNEL` witness line in the log before it formats** (format
  pointer + first two argument words). If anything like dump 38 ever
  recurs, the last FUNNEL line before the death names the print —
  no more anonymous crashes.
- **The skin worker now prefers core 2.** Your M5B7 run proved this
  console refuses core 1 (rc=0xe0a01839 — same refusal Jak's loader
  met) and grants core 2; the worker asked for 1 first. Order
  flipped, probe-verified as before.
- Everything else is M5B7 whole — the proven memory layout (zero
  allocator deaths on your run) is untouched.

**Gate (Azahar, already done):** boot → menu → creation driven
end-to-end; precache ran past texture 2156 (where M5B7's log ended);
the split engaged — `worker up core=2`, SKINCHK ×4 all MATCH;
116 FUNNEL witness lines, formatting undisturbed; clean START exit.

## The run (~4 minutes)

1. Install `jka3ds-M5B8.cia`, launch it. **Check the bottom screen
   says M5B8** before you start — that's the receipt the install
   took.
2. Menu → **NEW** → difficulty → character creation → **BEGIN** —
   the same run as the M5B7 card. Creation itself is the first
   receipt: M5B7 died there; this build should walk through it.
3. If the map loads: **play about a minute** — walk around, swing
   the saber, let a couple of NPCs move. The skinning split needs
   real in-game work, not a still frame.
4. One photo of the **spawn view**, in passing (streaks? yellow? —
   still owed).
5. Exit with **START**.

## Receipts to read back (in load order)

- **Line 1 of the log:** `JKA3DS tag=M5B8` — instant attribution.
  The log is `sdmc:/jka/m5b8.log`.
- **Creation survives:** the precache texture traffic runs past
  texture 2156 and creation opens. (If it dies anywhere, the last
  `M5B8 FUNNEL` line in the log names the print that killed it —
  send the log as-is.)
- **Core receipt (precache/creation):** `M5B8 COREPROBE proven
  workers=... (core1=0 core2=1)` — the refusal and the grant, same
  as your M5B7 run; the flip is in which one the worker takes.
- **Hunk witness (precache):** `M5B8 HUNKCENSUS serve
  size=1142214`-class lines, and in the zone dumps `M5B8
  HUNKREGION size=13631488 ... fallbacks=0`.
- **GLA witness (precache):** `M5B8 BIGSLOT serve size=11802401`.
- **BSP slot (server init — fourth asking):** `M5B8 BSPSLOT serve
  size=8153500 (CM disk image)` — the slot's first-ever hardware
  serve. Three runs have ended before BEGIN, so this receipt is
  still uncollected; it prints when the load actually starts.
- **MAP REACHED** — then the skinning receipts land in game
  (creation is baked-pose, so they can't appear earlier):
  `M5B8 SKINSPLIT worker up core=2 ...`, `M5B8 SKINCHK ...
  MATCH` lines, `M5B8 SKINFRAME ... mode=split ...`, and
  `M5B8 CENSUS in game: ... skin thread role=Ghoul2 skin worker
  core=2 ... jobs enqueued=... workerticks=...`.

## If it dies

Send the log (`sdmc:/jka/m5b8.log`) as-is. Between the FUNNEL
witness lines and the failure branch's heap + arena/slot/region
dump, one log answers where it stopped and — for a print death —
which print did it.
