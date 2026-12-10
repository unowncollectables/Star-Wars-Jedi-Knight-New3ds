# JEDI KNIGHT — M5B33 GATE NOTE (for the gate lane)

**Build:** builds/jka3ds-M5B33.cia — v38.0.0, title
0x0004000004A4C200, TMD parse-back verified, SHA1
`95d45cd56b8b6deb099e6631ff0fcd07d6ff276c`. Gate as always: CIA boot
(never .3dsx), real user path (boot → menu → creation
→ BEGIN → in-game), frames captured and inspected, not
log counters. Impl + diagnosis + the full ≥1 MB claim
enumeration: m5-33-impl.md.

## What changed vs M5B32 — one thing

`JKBSPSlot_Release` no longer returns the BSPSLOT
backing to the process pool (z_memman_pc.cpp). B32's
gate died on the sequence: CM disk image served
(8,153,500 B, take 8,388,608) → mid-load release
returned the backing → the renderer's re-read of
maps/yavin1.bsp (8,153,501 B) needed a fresh
8,388,608 B carve → the fragmented pool refused
(arena=98,816,000 of 100,663,296 B, top 1,847,296 B,
fordblks=21,171,112 in 7,942 blocks) → Z_Malloc
failure → Sys_Error in LOADING. The release is normal
engine behaviour (the Z_Malloc failure-recovery purge
ditching the cached BSP image; B30 hardware shows the
same release firing harmlessly AFTER the renderer
parse, B31 shows it never firing before its death) —
so B33 removes the dependency instead of chasing the
timing: the release now frees the block's contents
only, the carve is retained for the session, and any
re-read re-serves from it with no malloc. Receipt:
`M5B33 BSPSLOT backing retained (8388608 bytes)`.
Everything else is M5B32 byte-identical: hunk 18 MiB,
texture ladder/formats, deferred MUSIC (full 12 MiB)
and MAPGLA carves, the music reserve, SNDSLOT, panel
fix, T1 accounting, FAILEDCOPY, WSMUSIC/FSMOVE/
LOGBATCH.

## The re-gate must show — the falsifiers

1. **Zero `Z_Malloc(): Failed to alloc` lines.**
   B32 gate: 1 distinct (8,153,501 TAG_FILESYS) →
   Sys_Error exit. B31 gate: 2 distinct. Any Z_Malloc
   failure fails this gate.
2. **The BSPSLOT release + re-read sequence, served
   or proven absent-by-design.** Either shape passes;
   the B32 shape fails:
   - *Served:* a `M5B19 BSPSLOT release size=8153500`
     line followed by `M5B33 BSPSLOT backing retained
     (8388608 bytes)`, then a second serve
     `M5B19 BSPSLOT serve size=8153501 (renderer BSP
     read)` with NO `BSPSLOT init FAILED` line and no
     new carve line between them; final aggregate
     serves=2.
   - *Absent-by-design:* no release line at all; the
     renderer consumes the cached image; every dump
     reads `BSPSLOT size=8388608 state=held
     held=8153500 serves=1` (B31's shape) — and the
     load completes past the parse this time.
   - *Fail:* any `backing returned to the pool` line
     (that string must not exist in this build's log),
     any `BSPSLOT init FAILED`, or any FSSLOT oversize
     + filesystem-arena-miss cascade on
     maps/yavin1.bsp.
3. **The planes claim served from its container**
   (B32's fix, still on trial): a `M5B19 HUNKCENSUS
   serve size=4869520` line, NO `HUNKCENSUS fallback
   size=4869520` line, hunk aggregate fallbacks=0.
   B32's gate never reached this claim; this gate
   must.
4. **The end state is the standing park or better:**
   `MAP REACHED` fires (with the `M5B31 ETCENCODE at
   MAP REACHED` aggregate beside it), or the run ends
   in the known post-load SUBMIT/SWAP park — NOT a
   Sys_Error exit, NOT an EXIT in LOADING.
5. **Music accounted, no failure:** either the
   deferred carve lands — `M5B19 MUSIC arena init OK
   … M5B31 deferred carve landed at first serve,
   attempt N` before the first `M5B19 MUSIC serve`
   line, the yavin1 set (1,973,547 / 2,047,732 /
   63,203 / 82,120 / 151,924 / 330,686 / 229,398 /
   146,326 / 245,815) served from the arena — or every
   music claim is served via the libc route with miss
   lines and NO Z_Malloc failure, and the gate record
   says so plainly. (In B31/B32 the set was only ever
   met in the Sys_Error unwind; in a surviving load it
   is a map-entry event, and this item is its first
   honest receipt.) WSMUSIC: if the cinematic borrow
   fires, it reads `served from the music arena` as in
   B29/B30.
6. **The texture census holds:** `C3D_TexInit…
   failed` lines at ~0 (B31/B32 gates: 0; B30 gate:
   373), FAILEDCOPY 0, PACK16 final in B31's shape
   (graded≈128, saved≈16.5 MB). Any return of the
   failure burst fails the gate even if the load
   completes.
7. **Carried receipts in their B31/B32 shape:**
   MAPGLA landed at first serve (attempt 1, free
   before=24,787,712 in both gates); MODELDUMP
   freed=19,848,006; BIGSLOT serves=2 held=11802401;
   FSSLOT serves in the 40s, peak 4,194,349;
   IMAGESLOT serves in the 80s+; SNDSLOT aggregate
   (pre-map-entry fallbacks expected; the 3,578,112 B
   cinematic serve from the slot, as in B30, is the
   post-entry receipt); panel rebuild receipt
   `JKBTM panel tex rebuilt at LOADING` + TEXSUBCHK
   witness through the load; BOUNDARY RESET
   fordblks in B31/B32 territory (~9 MB).
8. **Pool pricing of retention:** the `M5ZMALLINFO`
   lines are the receipt. Expected shape vs B32: the
   boundary arena is unchanged (the carve was already
   paid there); at any post-release dump the BSPSLOT
   line reads size=8388608 state=free/held — never
   size=0 — and no new mid-load malloc distress
   (purge-loop-shaped failures, a fallback line not
   in B30–B32) appears. The retained 8,388,608 B is
   the named cost; a NEW failure that prices against
   it must name the claim that needed the room.
9. **In-game frame:** if MAP REACHED fires, the first
   in-game frame is the gate's decisive read — yavin1
   textured as Yavin (the question B31 and B32 both
   died short of). If the run parks pre-frame as in
   B25–B30, say so and do not claim the read.

## Honest expectation

Stages 1–4 should reproduce B31/B32's pass exactly
(same code). The load should now pass BOTH prior death
points in either claim order: if the cache is ditched
early (B32's order), the renderer re-read serves from
the retained backing and the parse reaches the planes
claim, which B32's hunk region serves; if the cache
survives to the parse (B31's order), the planes claim
is the only wall and it is container-served. The
remaining unknowns are the ones named above: whether
the deferred music carve lands in the post-release
window Azahar presents, and what the first in-game
frame shows. Both are receipts, not guesses, in the
gate log.
