# JK M5B13 — implementation record

Build: **STAR WARS JEDI KNIGHT — M5B13 (18.0.0)**, tag `M5B13`,
CIA version stamp 18432 (18 << 10), frozen title
0x0004000004A4C200 / UniqueId 0x4A4C2. Base: M5B12 whole.
Evidence: `phase2/hardware-verdict-m5-12.md`,
`phase2/temp-workspace-census.md`,
`phase2/snd-dynamicmusic-census.md`,
`phase2/save-config-audit.md`, `phase2/input-menu-audit.md`,
`phase2/texture-corruption-audit2.md` §6,
`~/workspace/the-witness/LIVE-VIEW-DESIGN.md` §2.1 + §5.
Builder: `phase2/build-m5-13.sh` (variants ship / splitoff /
census / previewclip / arenachurn — twins never ship).

Five items: (1) the arena geometry fix + the layout
re-price, (2) the witness retry ladder + beacon
auto-discovery, (3) the etc= A/B, (4) config write F1,
(5) input G1–G3. The layout was priced six times; the
sixth pricing is the one that ships, and §1 tells the
whole story because the falsifications *are* the finding.

---

## Item 1 — the arena geometry fix and the layout re-price

### The death (hardware-verdict-m5-12.md)

M5B12 died ~3.5 minutes into the yavin1 load, on a
4,194,304 B `TAG_TEMP_WORKSPACE` request (the decode temp
for `gfx/menus/main_background.tga`, whose FILESYS read
FSSLOT had just served at 4,194,349 B). The workspace
arena's failure-branch line read: **free = 5,125,972 B in
2,607 blocks, largest hole 4,098,760 B, livepayload = 0,
peakpayload = 4,194,304** — the arena held more free bytes
than the request, in fragments none of which fit it, with
nothing live at all. The libc fallback failed identically
(12,149,704 B free in 9,445 blocks). The PNG arena and the
hunk arena share the allocator and the disease (the hunk
arena had 971 free blocks at the death). COMMIT at death:
185,815,040 B.

### Verdict vs census — the reconciliation

The verdict and the census (`temp-workspace-census.md`)
agree on the death and disagree on the mechanism; the log
evidence discriminates, and it sides with the verdict on
the death and with the census on the design's fragility.

- Census §3 offers three sub-cases for the decode's
  failure. The M5B12 failure-branch numbers refute two and
  a half of them: **livepayload = 0** at the death instant
  refutes (b) a true overlap at that instant (nothing was
  resident — the split was among 2,607 *free* blocks) and
  refutes (a) as stated (no resident block existed to split
  the free space); **peakpayload = 4,194,304** — not above
  — refutes (c) (an overlap would have pushed the peak
  past the lone decode size; it never occurred in the run).
- Census §0's mechanism list ("the decode misses whenever
  ≳1 MiB is resident, or free space is split by a resident
  block") is therefore **wrong/incomplete for this death**:
  a lone 4,194,304 B request was refused by an *empty but
  shattered* arena. That is pure geometry: carving advances
  by the 8-aligned total, blocks record the smaller stamped
  request total, so `JKArena_Free`'s exact-adjacency merge
  test (`next == this + recorded total`) compares unequal
  at almost every seam and coalescing never fires. Every
  alloc/free stranded its 0–7 B pad (0–31 B on an absorb)
  as a permanent seam. 116,908 B was stranded outright in
  the workspace arena alone.
- **But the census's margin account is correct as a
  vulnerability**, and it is not exonerated by the death
  being geometric: the arena had shrunk 16→8→6→5 MiB across
  rung 2 / M5B5 / M5B7 trades against the proven
  4,194,304 B peak, leaving 1,048,576 B of margin — less
  than the tag's second-largest tenant. The decode
  (4,194,304 B; sites `rd-common/tr_image_jpg.cpp`,
  `tr_image_tga.cpp`) plus the mipmap temp (1,048,576 B,
  `rd-vanilla/tr_image.cpp` `R_MipMap2`, allocated inside
  `GL_Upload32` while its own decode is still live) sum to
  5,242,880 B — the entire 5 MiB backing — so the pair
  could *never* both be arena-served, geometry or no
  geometry. Other tenants on record: cm_grid ≈199,700 B
  (`qcommon/cm_patch.cpp`, map-lifetime pin), facets
  ≈245,760 B, fog 32,768 B, MB-class sound unpacks
  (`client/snd_mem.cpp`). The decode buffers never morph
  (`R_MorphMallocTag`'s only caller is `tr_model.cpp`), so
  the giant is slot-safe.

**Both fixes are therefore justified, on different
evidence: the geometry fix answers the death; the slot
answers the fragility.** Neither substitutes for the
other — a bigger arena with broken coalescing still
fragments across a long session, and a healed 5 MiB arena
still cannot hold the decode pair.

### The geometry fix (z_memman_pc.cpp, arena-private)

Facts of the allocator: `zoneHeader_t` is 20 B in the ship
build (no `DEBUG_ZONE_ALLOCS`), `zoneTail_t` 4 B, so
overhead is 24 B and a request's unaligned total is
`iSize + 24`. `JKArena_Alloc` carves
`iNeed = align8(iRealSize)`; a split records the carved
capacity, an absorb keeps the free block's capacity — and
then Z_Malloc's shared tail unconditionally stamps
`iSize = iSize` (the request), so the recorded total
understates the true extent by the pad (split) or by pad +
remainder (absorb). Two candidate fixes were priced:

- **Stamp the carved capacity into `iSize`** (the
  verdict's first suggestion) — **rejected**: `JKArena_Alloc`
  adds the *request* to `iLivePayload` while `JKArena_Free`
  subtracts the *header's* `iSize`; stamping capacity would
  drift the two apart by every pad, and the zone tag
  statistics would silently change meaning against every
  historical verdict that reads them.
- **Make the extent a pure function of the request**
  (chosen): two small changes, in the allocator only.
  1. **Alloc: absorb → skip.** A block is served only when
     its remainder is 0 (exact fit) or ≥ 24 B (splittable).
     A remainder of 1–23 B leaves the block on the free
     list for a request it fits, and increments a skip
     counter (the `M5B13 ARENAGEOM` line in every zone
     dump). Every carved extent is then *deterministically*
     `align8(request total)`. The miss window is bounded at
     23 B — no real request sits within 23 B of a whole
     arena.
  2. **Free: normalise before insert.** After the existing
     statistics subtraction (which uses the request size —
     order matters, and it is unchanged), the recorded size
     is rewritten to `align8(recorded total) − 24` before
     address-ordered insertion. Every free block's recorded
     total then *equals* its true extent, so the existing
     merge arithmetic (`iSize += JKTempBlockTotal(next)`)
     and exact-adjacency checks — both untouched — become
     exact.

  Edge cases verified against the code: the 4,194,304 B
  decode class is pad-free (4,194,328 is already
  8-aligned), so its recorded size passes through
  unchanged; morphs are tag-only and free routing is by
  pointer (`JKArena_FromPtr`, slots by identity first), so
  a morphed block normalises identically; the `Z_TagFree`
  path is the same `Zone_FreeBlock` route. The rung-1
  design comment that accepted the slivers ("a bounded,
  accounted imperfection, accepted in the design") now
  carries an M5B13 supersession note naming it falsified.

  The fix is in the shared allocator, so **every arena
  (workspace, PNG, hunk, filesystem, music) is healed by
  construction** — the uniformity rule is satisfied by the
  mechanism, not by five patches. In-vivo receipt from the
  gate runs below: after a menu-phase peak of 5,765,718 B
  the workspace arena's dump reads `free=5242880
  largest=5242880 freeblocks=1` — one block, whole backing.

### The layout re-price — six pricings, five falsifications

Budget facts, stated before the story because every
pricing is derived from them:

- **Grant**: the process runs at the APPMEMALLOC cap,
  **186,646,528 B** (the 178 MiB New 3DS application mode —
  already the maximum; there is no larger mode to ask
  for). Boot COMMIT in the M5B13 gates: **185,823,232 B**.
  The process cannot grow its commit; it does not need to:
- **Declared regions**: main (process) heap **96 MiB**
  (100,663,296 B extent), linear heap **48 MiB**. Carves
  inside declared extents do not move COMMIT. All growth
  must be funded inside already-committed extents.
- **Linear budget**: free at zone init (hardware receipt,
  M5B12) **45,442,048 B**. The yavin1 load's post-zone-init
  linear demand, priced from the M5B7 census gate's log, is
  **24,612,480 B of texture-data address span** (2,670
  textures; every C3D texture lives in linear memory; the
  span's start is exactly the 4,889,600 B of pre-zone-init
  consumption, and the span includes the menu phase's own
  textures). **Linear carve ceiling ≈ 20,829,568 B** if the
  load is to keep its measured demand.
- **Process budget**: M5B12's backings total
  **60,817,408 B** and are hardware-proven. The menu/
  creation phase's pool demand is the binding unknown —
  the pricings below measure it.

**Pricing 1 — Nate's steer, taken literally** (census as
floor, not ceiling): workspace arena 16 MiB on linear
(its rung-1 size), MAPGLA 12 MiB, IMAGESLOT 8 MiB linear,
FSSLOT 8 MiB, PNG 8 MiB — 37,748,736 B of linear carves.
It **passed its Azahar menu gate** (boot → menu, zero
allocator failures) — and was then falsified *before
hardware had to be*: 37.7 MB of linear carves overshoots
the 20.8 MB ceiling by ~17 MB. The menu's linear demand
(~7.7 MB span) fit; the load's 24.6 MB would have starved
in the texture phase. The steer was followed; the
console's own numbers refused it.

**Pricings 2–5 — the process pool's death line.** With
linear capped, growth moved to the process heap, and the
Azahar gate (churn twin: ARENACHURN at zone init, then an
unattended boot through the menu/creation asset phase)
falsified four successive totals, every time on the same
class of death that killed M5B12's first gate — a
`TAG_FILESYS` menu read with the pool exhausted:

| Pricing | Change vs M5B12 | Process carves | Gate result |
|---|---|---|---|
| 2 | workspace 8, music 8 | 72,351,744 | died: 524,333 B read; pool fordblks=525,464 in 4,681 blocks |
| 3 | workspace 5, music 8 | 69,206,016 | died: `charmenu_bottom.tga` 524,333 B; fordblks=511,168 in 4,714 |
| 4 | workspace 5, music 5 | 66,060,288 | died further in: 131,117 B read; fordblks=496,344 in 4,700 |
| 5 | workspace 8, music 0 | 63,963,136 | died further in: 160,151 B read; fordblks=558,856 in 2,740 |

**Control**: M5B12's own ship binary, booted in the same
gate rig on the same data, reached the menu clean (MENU
REACHED, zero allocator failures, still running at last
check). The rig is not the variable; the carve total is.
**The death band is (60,817,408, 63,963,136]** — the
menu/creation phase's pool demand funds *no* growth over
M5B12's process total. Each cheaper pricing died *later*
in the phase, which is what a shrinking deficit looks
like; none survived it.

**Pricing 6 — what ships.** M5B12's process layout
byte-for-byte (60,817,408 B — every backing at its proven
size), plus the one addition that costs the pool nothing:
the **IMAGESLOT on the linear heap** beside MAPGLA.
Linear carves total 19,922,944 B ≤ the 20,829,568 B
ceiling; post-carve linear free is **25,519,104 B**
against the measured 24,612,480 B load demand — a margin
of **906,624 B, the layout's thinnest line, stated
openly**. (A `M5B13 LINEAR free=%u` line now rides every
zone dump, so every future log prices this margin as the
load actually spends it.) This is the census's
**slot-only fallback**, adopted in its purest form: the
census designed it for exactly the outcome where the
arena cannot grow.

| Carve | M5B12 | M5B13 | Heap | Why |
|---|---|---|---|---|
| BSPSLOT | 18 MiB | 18 MiB | process | Census-bound: taspir2.bsp requests 18,006,317 B; covers all 57 censused maps. |
| Hunk arena | 13 MiB | 13 MiB | process | Evidence-sized by the M5B7 census gate. Not scarcity-sized. |
| Big-file slot | 12 MiB | 12 MiB | process | Largest claim `_humanoid.gla` 11,802,401 B; single-holder ceiling logic. |
| MAPGLA | 11 MiB | 11 MiB | linear | Census max request 10,464,695 B (`_humanoid_kor2`). **Growth to 12 MiB BLOCKED by the linear load-demand line** (carve ceiling ≈20.8 MB, fully spent by MAPGLA + IMAGESLOT). |
| Workspace arena | 5 MiB | 5 MiB | process | **Growth to 8 MiB (census) and 16 MiB (steer) BLOCKED by the process pool death line** (band above; pricings 2 and 5). The geometry fix + IMAGESLOT carry the decode class instead — the census's own pairing at its fallback size. |
| IMAGESLOT | — | **8 MiB** | linear | NEW: single-holder decode slot, band [1 MiB, 5 MiB). 1.9× the proven 4,194,304 B peak decode. |
| FSSLOT | 5 MiB | 5 MiB | process | **Growth to 8 MiB BLOCKED by the process pool death line**; the pool's room funds no second growth, and the one growth slot went to the (attempted) music arena in pricings 2–4. Largest transient served 4,194,349 B. |
| PNG arena | 5 MiB | 5 MiB | process | **Growth to 8 MiB BLOCKED by the process pool death line** (same line as FSSLOT). Proven size since M5B7. |
| Music arena | — | **0 (built, withheld)** | — | See Item 1c. **BLOCKED on both heaps**: linear by the texture-demand ceiling, process by the pool death line. |
| FS arena | 0 | 0 | — | Retired in M5B7; its return condition is still unmet. |

**On the steer, plainly**: "push the console to its max —
8 MB is not the max of anything it can do" was followed
as far as measurement allows. The grant is already the
maximum mode; COMMIT sits ~0.8 MB under it. Every growth
the steer asked for was built and priced — 16 MiB
workspace, 12 MiB MAPGLA, 8 MiB FSSLOT/PNG/music — and
each one is refused by a *named, measured* budget line,
not by caution: the linear heap's texture demand
(24,612,480 B, from the port's own census gate) and the
process pool's death band (four gate deaths + a control).
The console's max, for this process, is its two heap
extents; both are fully subscribed by the shipped layout.
What the abundance *did* fund is the IMAGESLOT: 8 MiB of
previously unallocated linear space, claimed for the
exact class that killed M5B12.

### IMAGESLOT (new, z_memman_pc.cpp)

A single-holder slot on the BSPSLOT/MAPGLA pattern,
claimed in Z_Malloc's `TAG_TEMP_WORKSPACE` route **before**
the arena, for the census band **[1 MiB, 5 MiB)** verbatim.
Backing 8 MiB, funded from the linear heap with MAPGLA's
exact init shape (linearAlloc, `linearSpaceFree()`
before/after receipts, logged process-heap malloc
fallback, FAILED line), eager in `Com_InitZoneMemory`.
Gate receipts: `MAPGLA init … free before=45442048
after=33907712`, then `IMAGESLOT init OK backing=8388608
(linear heap, free before=33907712 after=25519104)`.

Busy is a **route, not an error**: the one legitimate
concurrent claimant is the mipmap temp arriving during its
own decode's upload (the census overlap pattern). It falls
to the workspace arena by design and the log line says so
(`M5B13 IMAGESLOT busy route size=%d (decode slot held -
arena serves by design)`). Serve/release lines, serves /
busy-routes / oversize-routes / peak counters and a
PrintStats block ride the existing print families.
Oversize (≥ band top or beyond the backing) routes to the
arena, logged. Release routing is by pointer identity in
`Zone_FreeBlock`'s slot group, before `JKArena_FromPtr`.
In the final gate runs the menu phase alone receipted
**68 IMAGESLOT serves** (earlier layout runs showed 65
serves / 49 busy routes at the failure dump — the overlap
pattern is not a load-phase rarity; it fires constantly in
the menus).

Workspace route instrumentation: on an arena serve
≥ 1 MiB, a serve line with live/largest; on an arena miss,
the miss line — `M5B13 workspace arena miss size=%d
live=%d largest=%d - libc fallback` — printed for every
miss while the arena has a backing (if the backing itself
failed, the init FAILED line already named that world and
only band-class misses print, the PNG route's floor
precedent). M5B12's requester had to be convicted by size +
adjacency; the next one arrives pre-diagnosed.

### Item 1c — the music arena: built, backing withheld

The dynamic-music census convicted the unclassified
1,973,547 B request: one compressed MP3 per dynamic-music
state (`swamp_explore.mp3`), loaded per music SET and
resident for the whole level (yavin1's set: 8 allocations
totalling 5,207,548 B; largest shipped set kor 7,006,710 B;
up to 12 coexisting holders; peak coexists with the
in-game phase). Its prescription — a dedicated tag-routed
arena on the TEMP_WORKSPACE pattern, 12 MiB, linear-funded
— was implemented in full: `jkArenaMusic` with the
`TAG_SND_DYNAMICMUSIC` route in Z_Malloc, serve lines
naming size/live/largest, the miss line, PrintStats and
FromPtr coverage, and a churn-gate set pattern (below).
Attribution is by size, and the limit is stated honestly:
the census's one alloc site (`snd_dma.cpp:4141`) lives in
the OpenJK upstream, which is symlinked, not vendored — a
set-label hook would need vendoring it, so the arena
routes on the tag the engine already passes.

**The backing is withheld (size 0) in the shipped
layout.** The arena was priced at 12, 8 and 5 MiB across
pricings 2–4 and every funded variant died in the gate's
menu phase (table above): linear is capped by the texture
demand, the process pool by its death band. At size 0 the
arena inits to no backing (the filesystem arena's M5B7
retirement shape), music allocations take the M5B12 pool
path — **now behind the tag's miss line, so the class is
named in every log instead of convicted by size after a
death**. In the funded twin runs the arena itself worked
exactly as designed (the gate's set pattern: all 8 yavin1
sizes arena-served simultaneously, scrambled-free,
blocks back to 1; in-vivo peak 5,207,548 B — the set
total to the byte).

**Funding this arena is M5B14's layout item #1**: it
requires retiring or shrinking a proven carve, or a
heap-extent rebalance (process 96 / linear 48 are declared
in the exheader; COMMIT headroom under the grant is
~0.8 MB, so a rebalance must take from one heap to give
the other, and the linear side is already the thinnest
line in this layout). The impl record names the problem;
it does not pretend the 0 is a solution.

### The churn gate (build gate, not a hope)

`VARIANT=arenachurn` in `build-m5-13.sh` builds the gate
twin (tag `M5B13G`, `-DJK_GATE_ARENACHURN` on the JKZDEF
channel — the Makefile's z_memman_pc.o define channel;
gate twins never ship). At the end of
`Com_InitZoneMemory` the twin runs a churn proof through
the **real** `Z_Malloc`/`Z_Free` path (the shared tail's
iSize stamp is part of the disease — calling `JKArena_Alloc`
directly would lose fidelity). Service is discriminated by
pointer identity (`JKArena_FromPtr` / `JKImageSlot_FromPtr`):

- **Leg 0** — baseline: the (lazy) workspace arena is woken
  through the real path, then every eager arena's free list
  must be one block spanning its backing.
- **Leg 1** — sequential churn: 300 mixed-size
  TAG_TEMP_WORKSPACE alloc/free cycles (1,973,547 / 262,144 /
  1,048,576 / 524,288 / 333,331 / 65,537 / 245,760 /
  199,700 / 32,768 / 123,457 / 2,097,152 / 99,999 — three
  held slots, scrambled order), plus abbreviated churn for
  the PNG and hunk arenas as uniformity evidence, plus the
  music set pattern (yavin1's 8 sizes held simultaneously,
  freed in scrambled order — runs only when the music arena
  is funded; in the shipped layout it prints SKIPPED). After
  everything is freed, each arena must be back to **one**
  free block and the IMAGESLOT free.
- **Leg 2 — OVERLAP (the census pattern)**: a 4,194,304 B
  request holds the IMAGESLOT; a 1,048,576 B tenant must
  land in the workspace arena while the slot is held; 50
  tenant-class churn cycles run around both residents;
  the churn drains, the tenant frees, and a **second
  4,194,304 B request must be arena-served with the first
  decode still resident in the slot**. (At the shipped
  5 MiB backing, decode + tenant + second-decode cannot
  coexist — 9,437,256 B across slot + arena — and the real
  flow never asks it to: R_LoadImage's decodes are
  sequential; the concurrent pair is decode + its own
  upload temp, which is the slot + tenant shape this leg
  proves. The leg's earlier form, which demanded the
  second decode *with the tenant resident*, was written
  against the census's 8 MiB arena and is corrected here.)
- **Leg 3** — final audit: everything freed; workspace,
  PNG and hunk arenas at one free block, the workspace's
  spanning its full backing.

Each leg prints `M5B13 ARENACHURN legN … PASS/FAIL` and the
run ends with `M5B13 ARENACHURN RESULT …`. **The build
gate fails unless the RESULT reads PASS.**

**Gate result (final layout, Azahar)**: legs 0–3 all PASS,
`M5B13 ARENACHURN RESULT PASS (fails=0 skips=0)` — and the
same boot continued to **MENU REACHED with zero
`Failed to alloc`**, which pricings 2–5 never did.

---

## Item 2 — the witness that can't be silenced

### The death (hardware-verdict-m5-12.md)

M5B12's stream died at birth on hardware: `JKWitnessNetUp()`
made a single boot-time attempt, steps 1–2 proven good
(memalign + socInit succeeded — the log read
`stream=off … socInit=ok`), **`socket()` failed**, and
there was no retry and no errno capture (`W31NETERR`
existed only for sendto failures). NetUp was called once,
from the sampler's first act; Azahar cannot reproduce it
(its soc:U socket creation is unconditional). Sam's client
differs in the two ways that matter: its sampler starts
later in boot, and it treats the socket attempt as the
operative test even when socInit loses to an earlier owner.

### The fix (m4/platform3ds/jk_witness.cpp)

- **Retry ladder.** NetUp is restructured into a
  per-attempt function (`JKWitnessNetTry`) returning up or
  down, with the failing step and its error captured per
  step (memalign / socInit / socket). The sampler attempts
  at start, then re-attempts every 20 wakes (5 s) until the
  stream is up or the sampler stops. **Every failed attempt
  emits one W31NETERR line naming the step and its error**
  — errno + strerror for socket (the convicted step), the
  Result code for socInit. socInit failure no longer aborts
  the attempt: the ladder continues to `socket()`, the
  operative test (Sam's shape); socExit at NetDown is owed
  only when our socInit actually succeeded (`jkWitSocOwned`
  already tracked this). The soc buffer is allocated once
  across attempts. On recovery the sampler re-emits
  W31HEAD + W31NET with `(recovered, attempt N)`. Stream
  defaults ON once a socket exists, as before.
- **Beacon auto-discovery** (LIVE-VIEW-DESIGN §5, JK
  column — items 1–2 only; JK has no shot/video sender, so
  §5 items 3–4 do not apply). At stream-up the witness
  socket `bind()`s the witness port (cfg port, default
  39731, INADDR_ANY). Bind failure → the stream runs
  exactly as M5B12's did (ephemeral, broadcast, discovery
  disabled) and the W31NET line says `bind=failed`. While
  up and bound, **every** sampler wake (before the
  emit-policy cadence check, so discovery never waits for
  a park) drains up to 4 datagrams non-blocking; a
  datagram starting `W2BEACON` adopts its **source
  sockaddr verbatim** as the unicast target — nothing is
  parsed out of the payload — stamps the last-beacon time,
  and logs the adoption once per change
  (`W31NET beacon adopted target=<ip>:<port> (unicast)`).
  W2ACK / W2MODE datagrams are drained and ignored. If
  now − last-beacon > 10 s while beacon-adopted, the
  target reverts to the home destination and the revert is
  logged once. `sdmc:/jka/witness.cfg` stays override-only:
  it sets the home destination; broadcast is the fallback
  until the first beacon. The W31NET line keeps its shape
  (`stream=%s target=%s socInit=%s`) with `bind=` and
  `beacon=` state appended.
- Tiny-client rules hold: sampler thread only, every
  socket non-blocking (the socket already was), the drain
  bounded, drop-don't-block.

Gate evidence: the witness file flowed end to end in both
final gate runs — `W31HEAD … build=JKA3DS-M5B13` /
`JK/13`, `W31NET stream=on target=255.255.255.255:39731
socInit=ok bind=ok beacon=awaiting` (churn twin;
`bind=failed` in the ship run — the just-killed prior
emulator instance still held the host port; the stream
ran regardless, which is the designed behaviour). Azahar
refuses the actual sends (`W31NETERR … sendto errno=13`),
expected — the file channel is authoritative in-gate and
the ladder's retry path cannot be exercised where socket
creation is unconditional. The ladder's proof is
structural (no code path fails silently) plus the
hardware run, where boot timing is the variable that
killed M5B12.

---

## Item 3 — the etc= A/B (texture-corruption-audit2.md §6)

Folded in exactly as §6 specifies; the deferral reason
(the staging race) is spent and the witnesses live in the
menu/creation screens, so the A/B does not need the load
to survive.

- **One binary, boot-selected arm.** The marker file
  `sdmc:/jka/etc-ab-armb` (present = Arm B) is checked
  once, cached in a static, at the first format decision.
  One boot line names the arm: `jkaGL M5B13 ETCAB arm=A
  (shipped ETC1 policy)` / `arm=B (bypass: mipmapped
  RGBA8 textures build uncompressed RGBA8)`. The
  per-texture fmt= lines that already exist in the jkaGL
  log (ETC1/ETC1A4 vs RGBA8) then carry the arm's effect
  texture by texture.
- **The arm acts at exactly one point**: the
  `#if JKA_GL_ETC1` decision in `texBuild`
  (`gl-layer/src/gl_texture.c`) — the condition
  `wantMips && !gpuFmt565 && bpp == 4 && cpuCopy` gains
  one conjunct, `&& !jkaEtcABArmB()`. In Arm B the same
  textures fall through to the existing uncompressed
  RGBA8 mipmap build; deferred build, the maxLevel pin,
  staging, the row flip and the reassert are identical
  byte-for-byte. `JKA_GL_ETC1=0` is explicitly not a
  substitute (compile-time, two binaries, and it removes
  the codec from paths the arm must hold constant). The
  helper is guarded by `#if JKA_GL_ETC1` so host builds
  compile unchanged.
- **Decision rules (§6, for the card):** (1) *Control* —
  the backdrop is RGBA8 in both arms and must look
  **identical**; if it differs, the build leaked a second
  variable, the run is void, and the leak is the finding.
  (2) *Witness* — the pane skins (ETC1A4 in A, RGBA8 in
  B): clean in B + static in A → ETC interpretation on the
  PICA is convicted (next step: block-level diff against a
  reference ETC1A4 producer); static in both → ETC is
  acquitted for the pane and the pane joins the backdrop
  under audit suspects 2–4; clean in both → the static was
  an interaction already dead in the current tree, and the
  ETC question closes.
- **Priced warning (§6's own):** Arm B re-creates
  M5B2-era texture demand — world loads in Arm B will hit
  TexInit failures. Acceptable in a diagnostic; the A/B
  verdict does not depend on the load surviving, because
  its witnesses live in menu/creation, before the load leg.

Gate evidence: `jkaGL M5B13 ETCAB arm=A (shipped ETC1
policy)` in both final gate runs (no marker file present
in the gate data — Arm A is the default path, exercised;
Arm B's proof is Nate's two-boot exercise on the card).

---

## Item 4 — config F1 (save-config-audit.md)

The audit found saves safe by design (temp+rename,
checksums) but `openjk_sp.cfg` rewritten in place — a
power cut mid-write corrupts the config the next boot
reads. F1 makes the config write atomic with the saves'
own pattern, in `Com_WriteConfigToFile`
(`m4/code/qcommon/common.cpp`): derive the temp name from
the target (extension → `.tmp`), `FS_FOpenFileWrite` the
temp, write, close, then `FS_MoveUserGenFile(tmp,
filename)` renames it over the target. ~15 lines.
`FS_CheckFilenameIsMutable` blocks only .dll/.pk3, so the
.tmp name is legal. The audit's F2 (the remove→rename
window inside `FS_MoveUserGenFile` itself) is **not**
folded — it is a shared-path change with a wider blast
radius than this build's mandate; it is named here as the
follow-on.

## Item 5 — input G1–G3 (input-menu-audit.md)

The audit convicted the in-game input seam as the M4-1
menu stub: of 59 SP binds, seven actions were reachable
in-game; attack, Force, weapon select, saber style,
strafe, crouch and quicksave had no physical source.
G1–G3 land in `m4/platform3ds/sys_3ds_input.cpp`, all
seam-local:

- **G1 — shoulders.** `KEY_ZR → A_MOUSE1`, `KEY_ZL →
  A_MOUSE2` join the button map: the attack binds' own
  keynums (+attack / +altattack). In menus a MOUSE1 key
  event is the click the UI already understands.
- **G2 — C-stick look.** `hidCstickRead` every frame,
  queued as SE_MOUSE deltas with the circle pad's
  deadzone/scale shape. Live in every context.
- **IRRST.** ZL/ZR and the C-stick ride the IRRST service,
  which nothing in the harness had ever initialised.
  `IN_Init` now attempts `irrstInit` and logs the outcome
  either way (`M5B13 IN irrstInit rc=0x%08lx …`); failure
  darkens G1/G2 only — the M4-1 surface is untouched.
  `IN_Shutdown` calls `irrstExit` only if our init
  succeeded. Gate receipt: `irrstInit rc=0x00000000 (ok) -
  ZL/ZR + C-stick live (G1/G2)`.
- **G3 — circle pad movement.** Context test via the
  existing cl_probe accessors (`M4_CLSState() == CA_ACTIVE
  && M4_KeyCatchers() == 0` — no client.h in the seam TU).
  In-game, the pad stops being the mouse and becomes
  movement: threshold key emulation (deadzone 48) of the
  binds' own keys — A_CURSOR_UP / A_CURSOR_DOWN
  (+forward/+back, the D-pad's keys) and 'a'/'d'
  (+moveleft/+moveright — strafe, which had no source at
  all). Crossings queue exactly one SE_KEY down/up per
  push; **any context exit releases every emulated key**,
  so a menu opened mid-push never inherits a stuck key.
  Out-of-game the pad is the mouse, byte-for-byte the
  M4-1 behaviour.
- **The joystick path was rejected with evidence**: the
  audit's alternative (SE_JOYSTICK_AXIS + in_joystick)
  runs through `CL_JoystickMove`, which spends AXIS_SIDE
  on *turning* unless +strafe is held — it does not
  deliver strafe-on-stick. Key emulation delivers the
  binds' exact semantics; the analog axis feed remains
  the later refinement (audit G3's own note).
- Out of scope (the audit's G4–G13): Force keys, weapon
  select, saber style, crouch/walk, quicksave, SE_CHAR
  text entry, touch-as-mouse. They ride the next input
  build; G1–G3 are the minimum that makes in-game time
  playable (move, strafe, look, attack, alt-attack).

---

## Relabels

Instrument print strings relabelled M5B12 → M5B13
(printf/HLog/jkaGL literals only — historical comments
keep M5B12) in: `m4/code/client/cl_main.cpp`,
`m4/code/qcommon/z_memman_pc.cpp`,
`m4/platform3ds/{client_boot,sys_3ds,sys_3ds_sound,
jk_witness}.cpp`, `m4/platform3ds/sys_3ds_window.cpp`
(include comment only — the file carries no instrument
strings), `m2/rd-vanilla/tr_ghoul2.cpp` (the
SKINCHK/SKINFRAME/SKINSPLIT family; `m4/rd-vanilla/
tr_ghoul2.cpp` is a symlink to it),
`gl-layer/src/{gl_texture,gl_core}.c`. The build tag
remains the single source for the log filename, the
bottom-screen tag and the witness tag (JK/13 derives from
`M5B13` in `jk_witness.cpp`).

## Gate evidence (Azahar, final layout)

- **Churn twin** (`jka3ds-M5B13G.cia`): ARENACHURN legs
  0–3 PASS, RESULT PASS (fails=0 skips=0), music pattern
  SKIPPED (unfunded, by design); boot continued to MENU
  REACHED; zero `Failed to alloc`.
- **Ship CIA** (`jka3ds-M5B13.cia`): boot → MENU REACHED;
  zero `Failed to alloc`; MAPGLA + IMAGESLOT init receipts
  (linear free 45,442,048 → 33,907,712 → 25,519,104);
  ETCAB arm=A; irrstInit ok; witness file flowing
  (W31HEAD JK/13, W31NET stream=on). Boot COMMIT
  185,823,232 B.
- **Control**: M5B12's ship binary in the same rig —
  MENU REACHED, zero failures (the layout comparison
  above rests on it).
- **Census twin** (`jka3ds-M5B13C.cia`, boots +map yavin1):
  the load ran in-emulator and **passed every M5B12 death
  point** — MAPGLA serve (2,178,413 B), BSPSLOT serve
  (8,153,500 B), **88 IMAGESLOT serves** including the
  4,194,304 B class, zero workspace misses, zero
  TEMP_WORKSPACE failures. It died later and differently:
  at texture #2382 of ~2670, with **LINEAR free = 572,544
  B** — the texture phase's true demand in the emulator
  exceeds the priced 24,612,480 B span, and the 906,624 B
  margin (§1) is too thin *in Azahar*. The fatal allocs
  were the two un-containered classes — a 65,581 B
  TAG_FILESYS read and the 1,973,547 B music request —
  failing on pool fragmentation (fordblks=4,376,496 in
  8,576 blocks) during the error cascade. Two honest
  readings: (a) Azahar's linear packing is not hardware's,
  and M5B12's hardware run is the only hardware datapoint —
  Nate's run is the discriminating measurement, and the
  card asks for the LINEAR free receipt by name; (b) if
  hardware agrees with the emulator, the priced follow-on
  is IMAGESLOT 8 → 5 MiB (its band maximum is 5,242,880 B
  by construction), returning ~3 MiB to the texture phase —
  priced here, not taken blind, because the slot's
  headroom was the steer's explicit ask. The music
  failure in this run is Item 1c's case made by the run
  itself: the class the withheld arena exists for is the
  class that failed.
- Character creation was not driven in the emulator (the
  standing lossy key-delivery limit of the gate rig, same
  as M5B10–M5B12) — creation and the load leg are Nate's
  hardware gate, as ever.

## Version verification

TMD parse-back from the shipped CIA
(`builds/jka3ds-M5B13.cia`, 2,553,280 B): title_id
**0x0004000004A4C200**, version_raw **18432 = 18.0.0** —
the build number rides the MAJOR field, verified from
the artifact itself, not the build log.
