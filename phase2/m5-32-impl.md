# M5B32 — implementation record (Ghost's build, night-shift fix-forward)

**Base:** M5B31 whole — the LIVE tree rooted at `phase2/`
(`gl-layer/`, `m4/`; the `m45-build-tree/` stale snapshot
was not touched). M5B32 changes exactly ONE functional
thing: the size of the hunk region. Everything else —
B31's texture ladder and format rungs, the deferred
MUSIC (full 12 MiB) / MAPGLA carves, the music reserve,
SNDSLOT, the lane-8 panel fix, T1 accounting, FAILEDCOPY,
WSMUSIC / FSMOVE / LOGBATCH — is byte-identical to
M5B31. Two comment-only additions in the same file
document the reserve arithmetic and the resize.

**Version:** 37.0.0 (build script `phase2/build-m5-32.sh`,
TAG=M5B32, VER=37888). SD unchanged.

## (a) DIAGNOSIS — what actually died, and what B31 changed

Evidence: `builds/m5b31-gate-evidence/m5b31-run1.log`
(B31 gate) against
`phase2/scratch/azahar-m5b30-visual/evidence-20261210-020858/m5b30-run1.log`
(B30 gate). Line numbers are the B31 gate log unless
stated.

### Failure #1 — the planes claim was never container-served, in any build

`Z_Malloc(): Failed to alloc 4869520 bytes
(TAG_HUNKALLOC)` (line 6114). The size is convicted in
the M5B7 design note in `z_memman_pc.cpp`:
`R_LoadPlanes` asks 121,738 × 2 × 20 B = 4,869,520 B —
yavin1's planes lump, map-lifetime residency.

The hunk region (`jkArenaHunk`) is this tag's container,
but at the claim's arrival it could not serve it — in
either gate:

| Hunk region at the planes claim | M5B31 gate | M5B30 gate |
|---|---|---|
| live payload | 11,314,068 (line 6088) | 11,348,800 (line 4927, fallback line) |
| free / largest hole | 2,298,008 / **2,297,096** | (same shape — the claim took the fallback line there too) |
| Route taken | `HUNKCENSUS fallback … libc route` (line 6078) | `HUNKCENSUS fallback … libc route` (line 4927) |

So the claim has ALWAYS depended on the libc pool
finding it a 4.87 MB hole at the load's most fragmented
moment. M5B7 sized the region at 13 MiB from a
whole-path peak estimate of ~13–14 MB that assumed
inter-phase frees; the gates measure live=11.31 MB at
planes arrival with the planes NOT yet served — the
true whole-path need is 11,314,068 + 4,869,520 =
**16,183,588 B**, over the region's 13,631,488 B
backing. The container was undersized against its own
mandate ("the relief must cover the WHOLE load path").

### Why B31's pool refused what B30's pool granted

The B31 failure dump (line 6080): process mallinfo
`arena=97,255,424 uordblks=79,910,456
fordblks=17,344,968 ordblks=8,097`. The declared extent
is 100,663,296 B (96 MiB) — only **3,407,872 B of top
remained, less than the request**, and the 17.34 MB of
free blocks (mean ≈2,142 B) held no fitting hole;
`malloc` failed, the purge loop freed bytes not holes,
and the retry failed. B30's identical claim succeeded
— its pool still had a hole or top room at that
instant. That is the whole delta: **the request was a
coin flip on pool fragmentation in both builds; B31
lost the flip.**

What B31 changed that loaded the dice, ranked by the
evidence:

1. **Texture success changed the load's pool traffic.**
   B30's 373 failures short-circuited per-texture work
   (FAILEDCOPY freed the copy; no build, no staged
   upload). B31 builds every texture: PACK16 final
   graded=128 (B30: the population was unmeasured, its
   rgba4 count 5 vs B31's 99), 437 build lines, 1,702
   caller-level uploads dropped at the R1 door — a
   different, heavier process-pool churn profile
   through the same load. The boundary dump already
   shows it: B31 enters the load with ordblks=8,646 /
   fordblks=9,495,752 against B30's 8,137 / 8,004,928 —
   more, smaller free blocks before the burst even
   starts. Zone peak is identical (52,985,799 B both
   gates), so this is fragmentation shape, not totals.
2. **SNDSLOT's 42 libc rides — contributing churn, not
   the convicted cause.** Present in both gates (B30's
   first deferred attempt is its line 4122). At the
   B31 death the zone table shows SND_RAWDATA live =
   4,096 B in 1 block: the rides are transient
   read-and-release traffic. They manufacture holes;
   they do not hold the pool down.
3. **MAPGLA's deferred carve — checked and cleared for
   failure #1.** It is a linear-heap carve in both
   builds (eager at B30 line 39, deferred-landing at
   B31 line 1788, same 11,534,336 B); it does not spend
   the process pool either way.
4. **The music reserve — NOT charged with failure #1.**
   Music's first claim arrives at line 6195, AFTER the
   planes failure (line 6114). See failure #2.

### Failure #2 — a cascade of #1, arriving in the unwind

`Z_Malloc(): Failed to alloc 2047732 bytes
(TAG_SND_DYNAMICMUSIC)` (line 6235). Sequence: planes
fails (6114) → the error path asks for the dynamic
music set (6195: `MUSIC arena carve deferred (linear
free=5914240, attempt 1)`) → first claim 1,973,547 B
rides libc and SUCCEEDS (it is live in the next dump's
zone table) → second claim 2,047,732 B hits the same
exhausted pool as #1 and fails → recursive Sys_Error
(6315) → clean EXIT in LOADING.

In B30's gate the same set's serves are at lines
6447–6463, AFTER its load completed, from the eager
arena. Music's claims are a post-load event in every
surviving run; B31 only met them early because the
load had already died. The deferred carve's refusal at
linear free=5,914,240 B is the carve working as
designed — mid-burst, textures legitimately hold the
linear heap (that is B31's win), and the map-entry
release that would fund the carve sits past the point
this run never reached.

### The reserve rule and SNDSLOT — the honest arithmetic

The brief's suspicion is half right and worth stating
exactly. SNDSLOT's carve condition under the reserve
is `free >= 25,165,824 + 12,582,912 = 37,748,736 B`,
but the most linear free that ever exists after the
eager IMAGESLOT carve is **35,742,720 B** — so SNDSLOT
cannot land pre-release while music is uncarved. But
no carve order fixes this: the four linear carves
total 8,388,608 + 11,534,336 + 12,582,912 + 25,165,824
= **57,671,680 B against 44,131,328 B of usable linear
free**, before a single texture. Somebody waits for
the map-entry release in every ordering; B31's reserve
chooses that the waiter is the carve whose gate claims
are transient (SNDSLOT, live 4,096 B at the death)
rather than the one whose claims are level-lifetime
(MUSIC). And in the gate itself the reserve changed
nothing: SNDSLOT's first claim arrived at linear
free=2,888,960 B — below its own size alone, reserve
or no reserve. The rule is therefore documented in
the code (M5B32 note at `JKLinearReserveForMusic`)
and left as built. It is not reverted: it killed
nothing in this gate, and removing it would expose
music — the claim class with two prior fatal libc
deaths on record (M5B12/M5B13) — to exactly the
starvation lane 6 priced.

## (b) THE FIX — the container pattern, applied to the convicted class

`phase2/m4/code/qcommon/z_memman_pc.cpp`:

- **`JK_HUNK_ARENA_BYTES`: 13 MiB → 18 MiB**
  (13,631,488 → 18,874,368 B), with the full M5B32
  sizing note at the define. The hunk region is the
  TAG_HUNKALLOC container (M5B7); the fix resizes the
  existing container to the measured whole-path need:
  16,183,588 B (live-at-arrival + planes) + per-block
  overhead + room for the largest post-planes serve
  the gates have measured (862,868 B, B30 gate, served
  from the region there) — 18 MiB leaves ~2.69 MB over
  the measured need. The planes claim now serves from
  the region (`HUNKCENSUS serve size=4869520 …`) and
  never asks the pool for a 4.87 MB hole.
- Funding: the same eager process-heap malloc, first
  in the eager set at `Com_InitZoneMemory` (youngest
  heap), +5,242,880 B of carve. The pool loses that
  much young-heap room and gains the removal of its
  single largest late-load demand (the 4,869,520 B
  payload now lives inside the carve it already
  counted). The gate's mallinfo lines price the trade
  on the record. The taspir named limit stands: a ~2×
  planes lump still overflows to the libc route,
  loudly, through the existing fallback line.
- Failure #2 needs no separate mechanism once #1 is
  fixed: the load reaches map entry, the linear
  release fires, and music's first serve retries the
  carve against a funded window (the per-claim retry
  is B31's, unchanged) — or, worst case, rides a pool
  that is no longer being asked for the planes. The
  re-gate receipts below make this a measured claim,
  not a hope.

**Kept intact, explicitly:** texture failures ~0 is
B31's code, untouched; music's full 12,582,912 B (no
shrink — lane 6's pricing stands); FAILEDCOPY
byte-identical; WSMUSIC / FSMOVE / LOGBATCH behaviour;
B31's ladder, deferred carves and reserve otherwise
as built. No B31 mechanism is reverted.

## (c) BUILD

`phase2/build-m5-32.sh` (log: `build-m5-32-ship.log`) —
SUCCEEDED, exit 0, ship config
JK_CTRU_LINEAR_HEAP_MB=48.

**Shipped CIA:** `builds/jka3ds-M5B32.cia`,
2,573,248 B, SHA1
`38c5ad7a78d7c0affbb60b536f3e034dccceb1cf`. TMD
parse-back (`phase2/scratch/tmd_parse.py`): title
0x0004000004a4c200, version_raw 37888 = **37.0.0** —
installs over 36.0.0. ELF carries the M5B32 strings
(strings-verified). Warnings in the ship log are the
pre-existing B30/B31 set. No SD changes.

## (d) What the re-gate must show

See `phase2/m5b32-gate-note.md` — in one line: zero
Z_Malloc failures; the 4,869,520 B planes claim served
from the hunk region; MUSIC carve landed at first
serve (post-release) or its serves otherwise accounted
with no failure; MAP REACHED or the standing park;
TexInit failures holding at ~0.
