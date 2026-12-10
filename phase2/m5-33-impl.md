# M5B33 — implementation record (Ghost's build, night-shift fix-forward, third iteration)

**Base:** M5B32 whole — the LIVE tree rooted at `phase2/`
(`gl-layer/`, `m4/`; the `m45-build-tree/` stale snapshot
was not touched). M5B33 changes exactly ONE functional
thing: the BSPSLOT's release semantics. Everything else —
B32's hunk size (18 MiB), B31's texture ladder and format
rungs, the deferred MUSIC (full 12 MiB) / MAPGLA carves,
the music reserve, SNDSLOT, the lane-8 panel fix, T1
accounting, FAILEDCOPY, WSMUSIC / FSMOVE / LOGBATCH — is
byte-identical to M5B32. The only other edits are
comments documenting the supersession, and the
arenachurn gate leg-7 assertions updated to the new
release semantics (gate-only twin code, never shipped).

**Version:** 38.0.0 (build script `phase2/build-m5-33.sh`,
TAG=M5B33, VER=38912). SD unchanged.

## (a) CONVICTION — the BSPSLOT release is normal engine behaviour; its timing varies run to run

**Answer: the mid-load release + renderer re-read is a
normal engine behaviour whose timing varies run to run.
B31 did not "avoid" it by design — B31 died inside the
renderer parse before the release could matter, with the
cache still held. B32's carve pressure did not cause the
release: the same release fires in the B30 hardware run,
which had the 13 MiB hunk. Every surviving load must be
able to serve the re-read — or, as this build arranges,
never need a fresh carve for it.**

The mechanism, from the code:

- CM loads the BSP disk image into the BSPSLOT
  (`cm_load.cpp`, `CM_LoadMap_Actual`: `gpvCachedMapDiskImage
  = Z_Malloc(iBSPLen, TAG_BSP_DISKIMAGE)` — 8,153,500 B for
  yavin1) and deliberately keeps it "long enough to save
  the renderer re-loading it" (its own comment).
  `Sys_LowPhysicalMemory()` returns `qfalse` in this port
  (`sys_3ds.cpp:177`), so CM does not free it at load.
- The renderer (`tr_bsp.cpp`, `RE_LoadWorldMap_Actual`)
  consumes the cached image directly when the names match
  — no second read, no second claim — and deliberately
  retains it afterwards as a respawn cache (its free is
  commented out upstream).
- The image is freed by exactly one mid-load route:
  `CM_DeleteCachedMap()` → `Z_Free(gpvCachedMapDiskImage)`
  → `Zone_FreeBlock` → `JKBSPSlot_Release`. Its callers:
  (i) `RE_RegisterMedia_LevelLoadBegin` with
  `eForceReload_BSP/_ALL` (`tr_model.cpp`), invoked from
  `SV_SpawnServer` BEFORE `CM_LoadMap` runs — so on a
  first load it fires against an empty cache and cannot
  be the mid-load release; and (ii) **Z_Malloc's own
  failure-recovery purge** (`z_memman_pc.cpp`, the libc
  loop: on a failed malloc, "ditch the BSP cache…" —
  `CM_DeleteCachedMap(qfalse)`, then retry). The purge is
  silent when the retry succeeds: no log line names it.
  It is also guarded — `CM_DeleteCachedMap(qfalse)`
  refuses while `gbUsingCachedMapDataRightNow` is set,
  i.e. inside the `CM_LoadMap` / `RE_LoadWorldMap`
  wrappers.
- Once the cache is ditched, the renderer's next load
  finds `buffer == NULL` and does the hinted
  `FS_ReadFile` re-read: 8,153,501 B (the file + 1),
  TAG_FILESYS — the claim that died in B32.

The three runs, on that mechanism:

| Run | Release? | Where | Consequence |
|---|---|---|---|
| B30 hardware (13 MiB hunk) | YES — log line 6652, `BSPSLOT release size=8153500` + backing returned | AFTER the renderer parse (the planes fallback is its line 4045; release at tex≈2714, during post-parse asset work) | Harmless: the renderer had already consumed the cache; no re-read was ever needed; load completed, MAP REACHED, zero Z_Malloc failures |
| B31 gate | NO release line anywhere; every death dump reads `BSPSLOT state=held held=8153500` | — | The fatal planes failure occurred INSIDE `RE_LoadWorldMap`, where the purge guard (`gbUsingCachedMapDataRightNow`) forbids ditching the cache — so the cache survived to the death, and the renderer never re-read |
| B32 gate | YES — log line 5597, at tex≈2444, mid texture burst | BEFORE the renderer's read (which arrives at line 6123, after tex=2482) | Fatal: the re-read needed a fresh 8,388,608 B carve; the returned backing had been spent/fragmented by the intervening traffic (between lines 5597–6123 the ENG side makes no ≥1 MB pool claim — the block was consumed by the load's ordinary small-claim churn and arena growth, 72,073,216 → 98,816,000); at the death, top left 1,847,296 B, fordblks 21,171,112 in 7,942 blocks, no fitting hole; the libc route failed identically |

So the release is upstream engine behaviour (the
Z_Malloc purge has been in the engine since before this
port), its trigger is "some libc malloc fails while the
cache is ditchable and the retry then succeeds" — an
event whose position in the load is fragmentation- and
timing-dependent — and B32's +5 MiB hunk carve is at
most one of many pressures that can move that event
earlier or later. It is not the cause: B30 proves the
release fires without it. The gate doc's open question
is answered: **timing, not carve pressure — and because
the timing is not controllable, the serve path for the
re-read must not depend on it.**

## (b) ENUMERATION — the load's large claims (≥1 MB), and each one's serve path

From the B30 hardware log (`~/workspace/user/files/m5b30.log`,
the only completed load) cross-checked against both
gates' logs. "Container" = a dedicated backing whose
serve does not consult the process pool's hole structure
at claim time.

| # | Claim | Size (B) | Tag / route | Container & backing | Serve path verdict |
|---|---|---|---|---|---|
| 1 | CM BSP disk image, `maps/yavin1.bsp` | 8,153,500 | TAG_BSP_DISKIMAGE → BSPSLOT | BSPSLOT, claim-sized take 8,388,608, process malloc at the load boundary (young heap, right after the boundary reset returns the workspace backing) | **SERVED in all 3 runs** (carve taken at BEGIN in B31/B32 gates and B30). First-carve timing is the boundary — the heap's least fragmented post-menu point. Kept. |
| 2 | Renderer BSP re-read, `maps/yavin1.bsp` | 8,153,501 | TAG_FILESYS, hinted → BSPSLOT | Same slot, same take (the +1 B sibling shape the 256 KiB quantum absorbs) | **CONVICTED (B32's death).** Under return-at-release, if the cache was ditched first (see (a)), this claim needed a fresh 8,388,608 B malloc at the load's most fragmented point. **FIXED in B33:** the backing is retained at release, so this claim re-serves from it with no malloc, whenever it arrives. If the cache was never ditched, the claim never happens (renderer uses the cache). Both orders now serve. |
| 3 | Session humanoid GLA, `_humanoid.gla` (morphed to a session pin) | 11,802,401 | TAG_FILESYS ≥ band → BIGSLOT | BIGSLOT, 12,582,912, process malloc at first claim (menu precache, young heap) | Served in all 3 runs (serves=2 per run — menu + load — its release already retains the backing). Kept. |
| 4 | Per-map humanoid GLA, `_humanoid_yavin1.gla` | 2,178,413 | TAG_FILESYS, name-matched → MAPGLA | MAPGLA, 11,534,336, LINEAR, deferred carve | Landed at first serve, attempt 1, in both gates (free before=24,787,712, byte-identical). Backing retained across releases. Kept. Census max (kor2, 10,464,695) fits the backing. |
| 5 | Image decode buffers (workspace band) | 1,048,576 / 2,097,152 / 4,194,304 | TAG_TEMP_WORKSPACE band → IMAGESLOT | IMAGESLOT, 8,388,608, LINEAR, eager at boot | Served in all 3 runs (B32: serves=88, peak 4,194,304). Backing retained. The one concurrent second claimant (mipmap temp, 1,048,576) routes to the workspace arena by design. Kept. |
| 6 | Transient whole-file reads (largest: `main_background.tga`) | up to 4,194,349 | TAG_FILESYS band → FSSLOT | FSSLOT, 5,242,880, process malloc at first claim (early menu) | Served in all 3 runs (B32: serves=44, peak 4,194,349). Backing retained across releases. Kept. (The B32 death chain's `FSSLOT oversize fallback size=8153501` is claim #2 passing through the fallback cascade after the slot refused — not an FSSLOT claim.) |
| 7 | R_LoadPlanes (yavin1 planes lump, map-lifetime) | 4,869,520 | TAG_HUNKALLOC → hunk region | Hunk region, 18,874,368 (B32 resize), process malloc, eager, first in the eager set | **B31's death; B32's fix, held in B32's gate** (fallbacks=0, live 11,341,504 at the death dump, free largest 7,513,144 — the planes claim would have served with ~2.64 MB to spare had the run reached it). Whole-path need 11,314,068 + 4,869,520 = 16,183,588 ≤ backing. Kept at 18 MiB. |
| 8 | GLM model disk images (×10 on the yavin1 path, 1,264,357–1,745,956 each; hunklive peak 11,314,068 shared with #7's population) | 1,142,214–1,745,956 | TAG_FILESYS → GLMHUNK (hunk region, capped) | Same hunk region as #7 | Served in all 3 runs (GLMHUNK serves=15 per gate). Their live total is inside #7's whole-path accounting. Kept. |
| 9 | Post-planes hunk serve (B30) | 862,868 | TAG_HUNKALLOC → hunk region | Same hunk region | Served from the region in B30; inside the 18 MiB sizing headroom. Kept. |
| 10 | Dynamic music set, 9 claims (two ≥1 MB: 1,973,547 and 2,047,732; set total 5,270,751) | ≤2,047,732 each | TAG_SND_DYNAMICMUSIC → MUSIC arena | MUSIC arena, 12,582,912, LINEAR, deferred carve (full size kept — no shrink, per ruling) | **Named residual, not a B33 code change.** In every surviving run the set is a post-parse / map-entry event (B30: serves at its lines 7200–7216, beside MAP REACHED). The carve retries per claim; its funding window is the map-entry linear release, which neither Azahar gate has ever reached (both died earlier, and met the set only in the Sys_Error unwind — where B32's pool in fact served both ≥1 MB claims and B31's served the first and failed the second, as a cascade of its planes death). No honest in-load fix exists within the standing rules (a 12 MiB process carve is lane-6-ruled-out; shrinking is ruled out). The re-gate checklist (§d / gate note item 4) receipts it explicitly. |
| 11 | Cinematic SND claim (the B29 killer) | 3,578,112 | TAG_SND_RAWDATA → SNDSLOT | SNDSLOT, 25,165,824, LINEAR, deferred carve | Post-map-entry by engine order (B30: served from the slot at its line 7266, one second before MAP REACHED, the carve having landed at attempt 43 in the post-release window). In-load SND claims are transient and small (live 4,096 B at B32's death). Kept; receipted by the gate note. |
| 12 | WSMUSIC cinematic workspace borrow (`cinematic_1.mp3` decode scratch) | 7,158,538 | TAG_TEMP_WORKSPACE → MUSIC arena borrow | MUSIC arena (guard: `jkArenaMusic.pBase`) | Served from the arena in both hardware runs (B29/B30: set 5,270,751 + borrow 7,158,538 = 12,429,289 ≤ 12,582,912). Depends on #10's carve having landed — same map-entry window, same re-gate receipt. Not touched. |
| 13 | Workspace arena re-carve after the boundary reset | 5,242,880 (backing) | TAG_TEMP_WORKSPACE arena | Workspace arena, process malloc, lazy re-carve on next claim after the one-shot boundary release | Re-carve landed in all 3 runs (B31/B32 death dumps and B30 all read the workspace arena backed, free=5,242,880). If it ever failed, the arena disables loudly and its claims take the original libc route, with the ≥1 MB decode band still covered by IMAGESLOT (#5). The boundary release itself is M5B19's corrected scope and is not re-opened. Kept, named. |
| 14 | Sub-BSP disk image (transient, inside CM_LoadMap_Actual) | map-dependent | TAG_BSP_DISKIMAGE → BSPSLOT busy fallback → pool | — | No sub-BSP claim appears on the yavin1 SP path in any of the 3 runs (BSPSLOT busyfallbacks=0 in both gates). Named residual for other maps, unchanged from M5B7's scoping. |

**The bar, applied:** every ≥1 MB claim that the yavin1
load itself makes now has a serve path that is either
(a) a container whose backing is carved at a young-heap
or funded-window point and **retained** thereafter
(#1–#9, #13), or (b) a post-map-entry event whose
funding window is the map-entry release, hardware-proven
in B30 and explicitly receipted in the re-gate (#10–#12).
The one claim that depended on a mid-load re-carve
against a fragmented pool (#2) is the one this build
fixes. No claim's serve path depends on heap luck or
run timing any more — #2 was the last one that did.

**Checked and cleared:** the linear-move option for the
BSPSLOT backing was priced and rejected on arithmetic,
not preference: linear carves already total
57,671,680 B of deferred demand against 44,131,328 B of
usable linear free, textures live in linear, and B32's
death dump reads LINEAR free=6,241,920 with the slot on
the process heap — an 8,388,608 B linear take for the
slot does not fit at any point in the load after the
menu. The process heap, with the backing retained, is
the honest home: the carve is paid once, at the
boundary, where all three runs prove it lands.

## (c) THE FIX — persistent BSPSLOT backing

`phase2/m4/code/qcommon/z_memman_pc.cpp`, one function:

- **`JKBSPSlot_Release` no longer frees `jkBspSlotBase`.**
  It clears `jkBspSlotBlock` (the contents) and prints
  the new receipt: `M5B33 BSPSLOT backing retained
  (%d bytes) - next claim re-serves from the retained
  backing, no re-carve`. The release line itself
  (`M5B19 BSPSLOT release size=%d`) is unchanged, so the
  release event stays comparable across logs.
- Consequences by construction: `JKBSPSlot_EnsureBacking`
  returns 1 immediately for any later claim ≤ the
  retained take (8,388,608 B covers both yavin1 claims,
  8,153,500 and 8,153,501); growth past the take still
  mallocs the new take first and frees the old backing
  only on success (taspir2's 18,087,936 B take is the
  census case — not on this load's path); the census
  line after a release now reads `size=8388608 …
  state=free held=0` instead of the "released" line.
- This is the port's proven instrument, not a new one:
  BIGSLOT, FSSLOT, MAPGLA and IMAGESLOT have always
  released this way (block cleared, backing kept). The
  BSP slot was the only slot that returned its carve —
  an M5B18 SS2 decision taken against a different death
  (a 65,581 B contiguity failure beside an idle backing)
  that the M5B32 gate superseded with a larger, later
  one. The M5B33 note at `JKBSPSlot_Release` records
  the supersession in the code.
- The arenachurn leg-7 assertions (gate-twin only) are
  updated to match: release retains the take; taspir2
  grows it; a smaller claim re-serves from the retained
  backing and the take does not shrink.

**Pool arithmetic, stated honestly:** retention costs
the pool nothing it had not already paid — the take is
carved once at the boundary in every run. What changes
is that the 8,388,608 B is not returned mid-load to be
fragmented and then demanded back whole. B32's death
dump is the proof that the return bought the pool
nothing usable: with the block returned, the pool still
refused an 8,388,608 B take with 21,171,112 B free.
Under retention, the intervening small-claim traffic
keeps the ~12.8 MB of fordblks it had in B31's shape —
ample for the sub-band churn, which has never failed a
serve on record below 1 MiB.

**Kept intact, explicitly:** B32's hunk size (18 MiB —
not convicted; it held at fallbacks=0); B31's texture
ladder/carves (0 failures in both gates — not
negotiable in either direction); music at the full
12,582,912 B (no shrink); FAILEDCOPY byte-identical;
the boundary reset's workspace-only scope; WSMUSIC /
FSMOVE / LOGBATCH behaviour.

## (d) BUILD

`phase2/build-m5-33.sh` (log: `build-m5-33-ship.log`) —
SUCCEEDED, exit 0, ship config JK_CTRU_LINEAR_HEAP_MB=48.

**Shipped CIA:** `builds/jka3ds-M5B33.cia`,
2,573,248 B, SHA1
`95d45cd56b8b6deb099e6631ff0fcd07d6ff276c`. TMD
parse-back (`phase2/scratch/tmd_parse.py`): title
0x0004000004a4c200, version_raw 38912 = **38.0.0** —
installs over 37.0.0. ELF self-identifies M5B33 and
carries the `M5B33 BSPSLOT backing retained` receipt
string (strings-verified); the old
`backing returned to the pool … next claim re-carves`
receipt string no longer exists in the binary.
Warnings in the ship log are the pre-existing B30–B32
set (the untouched `sum` in z_memman, the line-standard
ld enum notes). No SD changes.

## (e) What the re-gate must show

See `phase2/m5b33-gate-note.md` — in one line: zero
Z_Malloc failures; the BSPSLOT release + re-carve
sequence either served from the retained backing
(release → `backing retained` → renderer-read serve,
serves=2) or proven absent-by-design (no release, cache
consumed, serves=1, backing held at every dump); the
planes claim served from the hunk region; MAP REACHED
or the standing park, not a Sys_Error exit; texture
census at ~0; music accounted.
