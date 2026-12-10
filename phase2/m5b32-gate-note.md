# JEDI KNIGHT — M5B32 GATE NOTE (for the gate lane)

**Build:** builds/jka3ds-M5B32.cia — v37.0.0, title
0x0004000004A4C200, TMD parse-back verified, SHA1
`38c5ad7a78d7c0affbb60b536f3e034dccceb1cf`. Gate as always: CIA boot
(never .3dsx), real user path (boot → menu → creation
→ BEGIN → in-game), frames captured and inspected, not
log counters. Impl + diagnosis: m5-32-impl.md.

## What changed vs M5B31 — one thing

`JK_HUNK_ARENA_BYTES` 13 MiB → 18 MiB
(z_memman_pc.cpp). The hunk region — TAG_HUNKALLOC's
container since M5B7 — is resized to the measured
whole-path need the B31 gate receipted: live
11,314,068 B at the planes claim's arrival + the
4,869,520 B planes claim itself = 16,183,588 B, plus
overhead and post-planes serve room. Everything else
is M5B31 byte-identical: texture ladder/formats,
deferred MUSIC (full 12 MiB) and MAPGLA carves, the
music reserve, SNDSLOT, panel fix, T1 accounting,
FAILEDCOPY, WSMUSIC/FSMOVE/LOGBATCH.

## The re-gate must show — the falsifiers

1. **Zero `Z_Malloc(): Failed to alloc` lines.**
   B31 gate: 2 distinct (4,869,520 TAG_HUNKALLOC;
   2,047,732 TAG_SND_DYNAMICMUSIC) → Sys_Error exit.
   Any Z_Malloc failure fails this gate.
2. **The planes claim served from its container:**
   a `M5B19 HUNKCENSUS serve size=4869520` line with
   live ≈16.18 MB, and NO `HUNKCENSUS fallback
   size=4869520` line. (Other, smaller hunk fallbacks
   would be news — B30/B31 gates each had exactly this
   one fallback.)
3. **The end state is the standing park or better:**
   `MAP REACHED` fires (with the `M5B31 ETCENCODE at
   MAP REACHED` aggregate beside it), or the run ends
   in the known post-load SUBMIT/SWAP park — NOT a
   Sys_Error exit, NOT an EXIT in LOADING.
4. **Music accounted, no failure:** either the
   deferred carve lands at first serve —
   `M5B19 MUSIC arena init OK … M5B31 deferred carve
   landed at first serve, attempt N` BEFORE the first
   `M5B19 MUSIC serve` line, with the yavin1 set's
   serves (1,973,547 / 2,047,732 / …) coming from the
   arena — or, if the carve still cannot land, every
   music claim is served via the libc route with miss
   lines and NO Z_Malloc failure, and the gate record
   says so plainly (that outcome prices the next rung:
   a carve attempt hooked to the map-entry LINEAR
   release, which B31's release detector already
   receipts).
5. **The texture census holds:** `C3D_TexInit…
   failed` lines at ~0 (B31 gate: 0; B30 gate: 373),
   FAILEDCOPY 0, PACK16 final in B31's shape
   (graded≈128, saved≈16.5 MB). Any return of the
   failure burst fails the gate even if the load
   completes.
6. **Carried receipts in their B31 shape:** MAPGLA
   landed at first serve (attempt 1, free
   before=24,787,712 in B31); SNDSLOT aggregate
   (fallbacks expected — its claims are transient and
   its carve window is post-release by the documented
   arithmetic; serves are a bonus, not a falsifier);
   MODELDUMP freed=19,848,006; BSPSLOT claim-sized
   carve 8,153,500; panel rebuild receipt
   `JKBTM panel tex rebuilt at LOADING` + TEXSUBCHK
   witness through the load; BOUNDARY RESET
   fordblks in B31's territory (~9.5 MB).
7. **Pool pricing of the bigger carve:** the zone
   dumps' `M5ZMALLINFO` lines are the receipt for the
   +5,242,880 B eager carve. Watch for any NEW
   mid-load malloc-shaped distress (purge-loop
   activity, a fallback line that was not in B30/B31)
   — the resize's named risk is pool grow-room, and
   the dumps are where it would show.
8. **In-game frame:** if MAP REACHED fires, the first
   in-game frame is the gate's decisive read — yavin1
   textured as Yavin (the question B31's gate could
   not reach). If the run parks pre-frame as in
   B25–B30, say so and do not claim the read.

## Honest expectation

Stages 1–4 should reproduce B31's pass exactly (same
code). The load should pass the point where B31 died:
the planes claim is the load's only ≥64 KiB hunk
fallback in both prior gates, and it now has a
container that fits it. The remaining unknowns are
the ones named above: whether the deferred music
carve lands in the post-release window Azahar
presents, and whether the +5 MiB carve prices out of
the pool anywhere visible. Both are receipts, not
guesses, in the gate log.
