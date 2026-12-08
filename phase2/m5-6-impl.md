# JK M5B6 — implementation (the BSP slot + per-serve arena accounting)

**Build:** `builds/jka3ds-M5B6.cia` (2,529,216 B), title `0x0004000004a4c200`,
**version 11.0.0** (raw 11264, TMD parse-back verified from the shipped CIA —
installs over M5B5's 10.0.0, no delete-first). Scope:
`hardware-verdict-m5-5.md` §10. Build script: `phase2/build-m5-6.sh`.

## Why

M5B5's FILESYS arena died the death it was built to prevent: at the fatal
moment it carried 8,031,646 B live with its largest hole at 1,048,645 B, so
yavin1.bsp's 8,153,501 B read missed the arena and died on the fragmented
libc fallback — the same request that killed M5B4 on the zone. The holders
were unnameable because serves under 4 MiB were never logged. M5B6 closes
the instrument gap first, then removes the fatal tenant class structurally.

## Item 1 — per-serve arena accounting (z_memman_pc.cpp)

- Every filesystem-arena serve now logs, unconditionally (the band is
  [1 MiB, 10 MiB) so volume is bounded by the load's large reads):
  `M5ZARENA filesystem serve size=%d live=%d largest=%d`
  (live/largest sampled after the carve). This replaces the old ≥4 MiB-only
  "(BSP-class read)" line — it is gone from the binary.
- Every filesystem-arena free logs the same triple:
  `M5ZARENA filesystem free size=%d live=%d largest=%d`
  (in `JKArena_Free`, filesystem arena only; freed size captured
  pre-coalesce). A shared free-list walk (`JKArena_Measure`) backs both
  lines and `JKArena_PrintStats`, which also appends the BSP-slot state
  line (item 2).
- Misses and the ≥10 MiB band fallback keep their existing lines.

## Item 2 — the BSP slot

The renderer's whole-BSP read (`files.cpp` FS_ReadFile →
`rd-vanilla/tr_bsp.cpp` `RE_LoadWorldMap_Actual`, freed via FS_FreeFile at
the end of the same function) leaves every allocator. It gets a dedicated
static slot: one contiguous 18 MiB backing, allocated once, owned solely by
that read path.

**Census** (fresh, Dec 5–6 2026 — every `.bsp` entry in `assets0–3.pk3` in
Nate's set; 57 entries):

| map | bytes | | map | bytes |
|---|---|---|---|---|
| taspir2 | 18,006,316 | | vjun1 | 14,290,148 |
| t2_rancor | 16,977,060 | | kor1 | 12,565,400 |
| t3_bounty | 15,817,700 | | yavin1 | 8,153,500 |
| taspir1 | 15,512,472 | | (49 more, all smaller) | |
| yavin2 | 14,463,500 | | | |
| t1_rail | 14,293,596 | | | |

Max request = 18,006,317 (taspir2 + NUL); real block 18,006,341.
**Slot = 18 MiB backing (18,874,368 B) → all 57 maps fit; the ≥10 MiB libc
fallback disappears entirely for this path.** No map remains on a fallback.

**Claim discipline — a one-shot hint, never size alone.** Size-only claiming
was rejected on the M5B5 evidence: `_humanoid.gla` (11,802,400 B) is also a
TAG_FILESYS FS_ReadFile, and it gets morphed into a session pin — it would
seize a size-claimed slot at boot and hold it forever. Instead,
`tr_bsp.cpp` raises `JK_BSP_HintBegin()`/`JK_BSP_HintEnd()` (exported from
z_memman_pc.cpp) around exactly its FS_ReadFile call; Z_Malloc's TAG_FILESYS
route attempts the slot first for a hinted request ≥ 256 KiB and consumes
the hint either way. The slot block is an ordinary zone block (the shared
Z_Malloc tail stamps/links/accounts it); `Zone_FreeBlock` routes it back by
pointer identity. Busy (a second concurrent read), oversize, or init
failure → a loud `M5B6 BSPSLOT busy fallback / oversize fallback / init
FAILED` line and fall-through to the pre-M5B6 routes — never silent.
Witnesses: `M5B6 BSPSLOT init OK backing=18874368`,
`M5B6 BSPSLOT serve size=%d (renderer BSP read)`,
`M5B6 BSPSLOT release size=%d`, and the stats line
`M5B6 BSPSLOT size=%d state=%s held=%d serves=%d busyfallbacks=%d oversizefallbacks=%d peakpayload=%d`.

Deliberately NOT routed to the slot: CM's cached disk image
(TAG_BSP_DISKIMAGE — a map-lifetime pin, different lifetime; provably not
resident at either the M5B4 or M5B5 death). The `_humanoid.gla` morph-pin
stays out of every movable scheme, as before.

**Funding.** The slot lives inside the declared 96 MiB main heap like the
arenas; the declared 96/48 split and the commit structure do not move. The
FILESYS arena shrinks **13 MiB → 5 MiB** (frees 8,388,608 B); the balance
comes from the headroom the M5B5 verdict measured (main heap in-use
83,253,944 of 100,663,296 declared at the death instant). Slot +
filesystem-arena backings are taken eagerly in `Com_InitZoneMemory`, slot
first, at the heap's youngest moment. Gate confirmation: exit COMMIT
185,393,152 B vs M5B5's 185,389,056 — the reshuffle is commit-neutral
(+4,096 B).

## Item 3 — M5B5 carried whole

ETC1 + deferred build, ring staging, single-level textures, copy release,
TEXSUBCHK + PREVIEWDRAW instruments unchanged, the parachute-release
LOAD STARTED rider. No other code moved. (`files.cpp` itself was not
edited — in this tree it is a symlink to the upstream OpenJK checkout; the
hint lives at the renderer call site, which is a real file.)

## Gate (Azahar, ship binary, two runs)

Proven on the gate:
- `M5B6 BSPSLOT init OK backing=18874368` in both runs; MENU REACHED in
  both runs.
- **Character creation REACHED through the real menu path** (run 1:
  main → NEW → difficulty → character creation; species/colour/appearance
  rendering, PREVIEWDRAW flowing — #69,000 submits by exit at vp=222,29,
  the character pane, matching the hardware instrument's shape).
- **Arena accounting tells the story M5B5's log couldn't** (run 1):
  arena init 5,242,880; three GLM-class serves (1,436,573 / 1,342,993 /
  1,264,357) pin live to **4,043,923 and never free — the morphed
  model pins, now attributable by size class**; `_humanoid.gla`
  11,802,401 takes the band fallback as designed; during character
  creation the next GLM-class serves (1,346,945 / 1,303,181 / 1,337,597)
  **miss** — largest hole 1,198,872 against ~4.04 MB of pins in the 5 MiB
  arena — and fall to libc; the 1,048,621 menu-texture serve→free pair
  cycles cleanly (live returns to 4,043,923, largest 1,048,645); later
  same-class reads miss to libc. No miss failed in the gate. Reading: at
  5 MiB the arena saturates with pins during character creation and later
  in-band reads fall back — acceptable by design, because the only
  fatal-sized tenant (the BSP read) now belongs to the slot.
- TEXSUBCHK: 49 MATCH, 0 DIFF (tex 2056 subs counted into the thousands).
- Voluntary exit clean in both runs (`EXIT clean`, class-44 path);
  COMMIT identical across runs.

**Hardware-first leg, stated plainly:** BEGIN was not activated in the
gate. Azahar's synthetic-key focus walk reached character creation (run 1)
and the load menu (run 2) but — as in the M5B4 and M5B5 gates — the final
BEGIN activation defeated the available input methods (TAB walks are
stateful across menu re-opens; no mouse control exists in the harness).
No `+map`/autoexec bypass was used (that is what let the M5B4 death
ship). The load leg — BSPSLOT serve/release on yavin1, LOAD STARTED,
MAP REACHED, the load-phase accounting — is therefore **hardware-first**
on Nate's run, exactly as the M5B4/M5B5 load verdicts were. The card
(`builds/test-card-m5-6.md`) carries the witnesses to read back.
