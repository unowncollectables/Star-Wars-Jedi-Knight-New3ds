# JK M5B11 — implementation record

Build: `builds/jka3ds-M5B11.cia`, title 0x0004000004A4C200,
**version 16.0.0** (TMD parse-back verified from the shipped
CIA: title_id 0x0004000004a4c200, version_raw 16384; parser
calibrated against M5B10's CIA = 15360 and M5B7's = 12288).
Log `m5b11.log`; bottom-screen tag `Jedi Knight M5B11`;
single TAG/VER source in `build-m5-11.sh`.

Base: M5B10 whole. The three proven containers are untouched
in behaviour: BSPSLOT (18 MiB), the hunk region (13 MiB),
BIGSLOT (12 MiB). Scoped by `hardware-verdict-m5-10.md` §8 —
the M5B10 death: ~3.5 min into the world-asset phase, a
4,194,349 B TAG_FILESYS whole-file read fell to the raw libc
heap (14,097,448 B free in 9,359 blocks, no 4.19 MB hole),
because M5B7's layout had retired the FILESYS arena to 0 and
every transient band read rode the churn-shredded heap.

## Item 1 — FSSLOT: a reusable transient-read slot

**Shape.** A fourth container on the BSPSLOT pattern
(`JKFSSlot_*` in `z_memman_pc.cpp`): a single reusable
backing, claimed per read and released at free, for
TAG_FILESYS allocations in the transient band. Busy or
unbacked → the request continues down the exact pre-M5B11
routes (arena attempt → named miss line → libc) with a log
line naming the reason. It never blocks and never fails a
read the old routes would have served.

**Band.** Claim window **[1 MiB, 5 MiB)**
(`JK_FSSLOT_MIN` = 1,048,576; the top is the existing
`JK_FS_ARENA_MAX` boundary, above which BIGSLOT's discipline
already applies). The band is the verdict's census of the
recurring transient class — reads that are freed after
parse: 4,194,349 (×2: menu phase and world-asset phase),
2,178,413, and the repeated 1,048,621 menu texture reads.
Backing **5 MiB** (`JK_FSSLOT_BYTES` = 5,242,880), so the
largest band payload (4,194,349) fits with the zone block
header. Sub-band reads (< 1 MiB) keep their existing routes:
they were never the failure (a sub-MiB hole exists in any
realistic heap), and claiming for them would only churn the
slot.

**Funding trade (stated, per the brief).** The slot is one
more eager backing inside the declared 96 MiB heap, taken in
`Com_InitZoneMemory` in size order (18 BSP, 13 hunk, 12 big,
**5 FSSLOT**, 0 FS arena, then the two 5 MiB PNG/workspace
arenas). Total container backings: 55,574,528 → **60,817,408
B of the 100,663,296 B declared extent**. The zone pool
loses 5 MiB of extent; the process commit does not move —
at M5B10's death instant the pool held 14,097,448 B free,
so the reservation is affordable out of memory the run
provably was not using. The commit-ceiling discipline
holds: nothing outside the declared heap was added.

**Claim discipline — refined in this build's own gate.**
The verdict's shape was a pure size claim. The first
(unrefined) build's Azahar gate falsified it within one
boot: the FIRST band claimant was
`models/players/jedi_hf/model.glm` (1,436,573 B — the
menu's player-model precache precedes every transient), a
read that is **morphed into a session pin**, and all
fifteen later band reads — including the 4,194,349 B menu
background — took the busy fallback. A pure size claim
ships a dead slot; the M5B10 log had left the claim order
ambiguous (its 4,194,349 line preceded creation's GLM
serves but not the boot precache's), and the gate settled
it. The shipped discipline therefore refuses **pin-class**
reads before the claim: the only FS_ReadFile class that
morphs is model disk images — `RE_RegisterModels_Malloc`
(tr_model.cpp) morphs the read buffer into the session
model cache, and its reads are `.glm`/`.gla` files — so
`JK_FS_IsPinClassRead()` identifies them by the Item-2
name and routes them to libc, the route they took in every
build through M5B10, where their early, young-heap serves
never failed. Refusals are logged by name
(`FSSLOT pin-class fallback`) and counted (`pinfallbacks`).
Residual exposure, stated plainly: a pin-class read that
does NOT come through FS_ReadFile (name unknown) can still
claim and hold the slot; the failure mode is then exactly
the M5B10 route, and the exit stats (`state=held held=N`)
will say so.

**Accounting** mirrors the other containers: serves,
busy fallbacks, oversize fallbacks, pin-class fallbacks,
peak payload, held size at exit — in `JKArena_PrintStats`
plus per-event serve/release lines.

## Item 2 — the fallback paths name the file

`FS_ReadFile` (files.cpp) brackets its
`Z_Malloc(len+1, TAG_FILESYS)` with
`JK_FS_ReadNameBegin(qpath)` / `JK_FS_ReadNameEnd()`. The
zone layer's FILESYS paths print `name=%s`: the FSSLOT
serve/release, busy and oversize fallback lines, the
pin-class refusal, the band fallback line, and the arena
miss line. Allocations not made under an FS_ReadFile get
`name=?`.

**It paid off in the gate, before hardware:** the M5B10
killer is named — `size=4194349
name=gfx/menus/main_background.tga`, the newgame menu's
own background item (`background
"gfx/menus/main_background"` in ui/newgame.menu). The
world-phase twin of that size will name itself in the
M5B11 hardware log if it recurs.

**files.cpp is now vendored** into the m4 tree (it was a
symlink into the OpenJK checkout; replaced with a
byte-identical copy, diff-verified before editing — the
tree's own pattern for common.cpp / hstring.cpp /
cl_main.cpp), and the build's qcommon link loop excludes
it from the checkout objects like the other vendored
files.

## Item 3 — LOAD STARTED: RE-SITED, not retired

**Why it never fired (from source).** Both the rider and
the parachute release polled `cls.state` in the
`client_boot.cpp` frame loop, between `Com_Frame` calls.
But BEGIN's server spawn, CM load, game init and the
entire world-asset phase execute inside **one** Com_Frame
call — corroborated by the M5B10 log itself (SNDSTAT lines
stop dead after BEGIN: the frame loop never iterates
during the load), and a mid-load death longjmps out before
the loop regains control. No frame boundary ever observes
a load state, so a state-polling trigger at load start is
structurally dead, not merely miscalibrated. The same
defect meant the parachute (64 MiB of the declared heap,
held against menu-phase peaks) was still held when the
M5B10 load died — its hole was never released into the
load it exists to serve.

**The new trigger.** `M5_LoadStartedHook()`, called from
Z_Malloc when the **CM disk-image claim is served** (the
TAG_BSP_DISKIMAGE route into BSPSLOT). That claim provably
fires inside the load at its start — in the M5B10 log it
is the serve at line 1485, immediately after `Server:
yavin1` — on the engine thread, mid-Com_Frame, exactly
where a witness has to live to see a load at all. The hook
(one-shot) logs `M5 LOAD STARTED (menu-initiated)
frames=%u (CM-claim witness, M5B11)` and releases the
parachute there (`M5B11 PARACHUTE released at load start
(CM disk-image claim witness, frames=%u)`), so the hole
serves the load from its first big read. The old
CA_LOADING / frame-loop polling blocks are removed;
`HStatus("Loading...")` polling in the loop is unchanged,
and the NOT REACHED budget now reads the file statics the
hook sets. The hook fires only on a SERVED claim — if the
BSP read itself ever fails, the load is already dead and
the rider's absence stays truthful. Decision recorded per
the brief: **re-sited** — the rider carries information no
other witness phrases the same way (the load provably
began, and when the parachute hole joined it), and its
new trigger is witnessed in the M5B10 log itself.

## Gate (Azahar, ship CIA, this build)

Two gate runs exist because the first falsified the claim
discipline (see Item 1); the shipped binary is the second
run's. Refined-run receipts (`scratch/azahar-m5b11/
refined-gate-m5b11.log`; unrefined run preserved beside it
as `unrefined-gate-m5b11.log`):

- Boot: tag line `JKA3DS tag=M5B11`; COREPROBE workers=2;
  `M5B11 FSSLOT init OK backing=5242880` alongside the
  untouched BSPSLOT/hunk/BIGSLOT inits.
- **FSSLOT: 9 serves / 9 releases, 6 pin-class refusals,
  0 busy, 0 oversize.** Serves: 8× 1,048,621 B menu TGAs
  and the 4,194,349 B `gfx/menus/main_background.tga`,
  each released before the next claim — the slot cycles.
  Refusals: the six player GLMs, named.
- The named arena-miss path also fired below the band
  (524,333 B `menu_boxes_left/right.tga`; 262,189 B
  character/saber menu textures — the creation flow's
  assets preload through the same witnessed paths).
- MENU REACHED; SNDSTAT advancing to exit (menu sound
  live); 64 clean FUNNEL lines; EXIT clean. Bottom screen
  showed the M5B11 tag.
- **Creation was NOT driven in the gate** — stated
  plainly. Two drive mechanisms proved lossy in the
  window available: Tab counting (the guest input log
  flushes in batches, and 200–300 ms holds repeat —
  focus position could not be certified; attempts landed
  on CONTROLS and LOAD, both recovered) and circle-pad
  mouse driving (xctl arrow keysyms produced no UI mouse
  movement). The menu phase exercised every M5B11 code
  path (band serves, pin-class refusals, named misses)
  including the creation flow's own preloaded assets; the
  creation screen's distinct paths (preview, skinning)
  are untouched by this build and were hardware-proven in
  M5B10. The load leg is hardware-first, as scoped.

## What would change my mind

- A hardware run whose FSSLOT exit stats show
  `state=held` with the load still dying on a named band
  read: an unnamed pin seized the slot — the next step is
  a caller-raised pin hint, not a bigger slot.
- A busy-fallback storm in the world-asset phase (two
  band transients genuinely in flight at once): the slot
  becomes two holders, funded the same way.
- LOAD STARTED absent again on a run that reaches
  BSPSLOT serves: the hook's call site is wrong despite
  the source reading — re-derive from that log, do not
  re-site on theory.
