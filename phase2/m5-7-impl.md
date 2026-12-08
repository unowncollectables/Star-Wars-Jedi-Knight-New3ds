# JK M5B7 — implementation notes (the second-core build)

Date: Dec 6, 2026. Base: M5B6 whole (BSP slot, arenas, ETC1 + deferred
texture build, ring staging, single-level textures, copy release,
instruments). Steer: Nate — "if star wars is same way fix that shit"
(the way = gameplay running on one core; Sam's port had just been
caught doing the same).

Deliverables: `builds/jka3ds-M5B7.cia` (TMD parse-back: title
0x0004000004a4c200, version_raw 12288 = **12.0.0**, verified from the
shipped CIA) + `builds/test-card-m5-7.md`. Diagnostic twins
`jka3ds-M5B7S.cia` (jk_skin_split forced 0) and `jka3ds-M5B7C.cia`
(census: jk_skin_verify 1 + `+map yavin1`) are gate-only, never shipped
to Nate.

---

## Item 1 — Core census + proof of grant

Pattern copied from Sam's port (raw svcCreateThread probes,
`ParallelPreload.cpp` B22 pattern): a core counts as granted only when
svcCreateThread succeeds AND the probe thread actually runs.
`svcGetProcessAffinityMask` readback is logged record-only and never
interpreted (Sam B21 lesson; in Azahar it stubs: rc=0x08121d64, mask
bytes [0,0,0,0], ideal=-32767).

**Gate result (Azahar, ship + census binaries): cores 1 AND 2 both
GRANTED** (rc=0x00000000, probe ran; `proven workers=2`). No RSF change
was needed — the frozen RSF already carries SystemModeExt 178 MB,
CpuSpeed 804 MHz, CanAccessCore2 true.

`JKLogThreadCensus(when)` prints at boot, at menu, and at MAP REACHED:
main thread (core 0), the Ghoul2 skin worker (its core + state), and
worker tick totals once it exists. Gate logs carry `CENSUS at boot`
and `CENSUS at menu` (skin thread "not-created" at menu — correct, see
the alternateTex note under Item 2); the in-game census line is a
hardware-run receipt.

## Item 2 — Second-core Ghoul2 skinning (Phase 1 A5, built)

Location: `phase2/m2/rd-vanilla/tr_ghoul2.cpp` (~470 lines, `#ifdef
__3DS__`), hook at the top of the skinning block in RB_SurfaceGhoul;
drain at the very top of RB_EndSurface (`tr_shade.cpp`) — the single
drain point covering all tess consumers.

Shape:
- The M3 PATCH 04 optimised loop was factored verbatim into
  `JKA_SkinLoopOpt` — the worker and the serial path run the SAME
  function, which is what makes byte-identical output achievable by
  construction rather than by hope.
- Per-surface jobs: the main thread snapshots the surface's evaluated
  bone palette (≤64 bones, EvalRender pointers resolved at snapshot
  time) into a job slot, then enqueues {source verts, texcoords,
  tess output range}. A worker thread (256 KiB stack, core 1 if
  granted else core 2 else split disabled + logged) runs
  JKA_SkinLoopOpt into the job's tess range.
- Two 72 KB scratch sets back the SKINCHK dual-compute and the
  jk_skin_verify path. Job ring: 64 jobs, LightEvent signalling.
- Ordering contract: records are appended in submission order and the
  FNV-1a checksum stream (SKINFRAME) is pumped strictly in submission
  order at drain; tess ranges are disjoint per surface, so the worker
  never races another surface's range. Job-ring overflow =
  backpressure drain on the main thread, NOT a silent fallback.
- Gore-chain surfaces stay serial (`_G2_GORE` is defined; the gore
  block reads the surface's tess range itself).

Cvars: `jk_skin_split` (default 1), `jk_skin_verify` (default 0).

Proof machinery (all in the ship binary):
- **SKINCHK** — the first 4 eligible surfaces are dual-computed
  (serial into scratch vs worker into scratch) and memcmp'd:
  `M5B7 SKINCHK verts=%d serial=%08x split=%08x MATCH/DIFF`. Runs
  under BOTH cvar settings.
- **SKINFRAME** — FNV-1a over skinned output (xyz+normal+texcoords),
  logged every 600 surfaces with mode=split/serial and the
  verify counters.
- **SKINVERIFY** — under jk_skin_verify, serial surfaces are
  additionally proven against a worker job into scratch.

### A5 reconciliation (deviations from the Phase 1 spec, with reasons)

1. **Granularity is per-SURFACE, not per-character.** The spec assumed
   a crowd-LOD batching layer that never landed; surfaces arrive one
   at a time in shader order (~19 surfaces/character, ≤12 bones per
   surface by census). Per-surface jobs are the strongest workable
   split against the tree as it stands.
2. **Overflow policy is backpressure-drain, not degrade-to-LOD.**
   Tess submission order must stay byte-exact for the checksum
   contract; draining preserves it. This is strictly stronger than
   the spec's contract.
3. **Skeleton evaluation stays on the main thread**, per A5 itself
   (≈0.01 ms/frame measured in the audit era — not the bottleneck).
   What moved is the vertex blend: the 52–55 ms of the ~80 ms
   character frame named in the Dec 4 utilization audit.
4. Spike B (GPU skinning) remains gated/unbuilt, as the spec left it.

### Why the gate could not produce the checksum (alternateTex finding)

The Azahar gate drove the ship binary menu → difficulty → character
creation through the real menu path (see Gate outcome). In creation,
7,188 Ghoul2-class submits flowed (host report `submits w/g=30549/
7188`; class set from the JKA_FT_GHOUL2 framet section in
tr_backend.cpp) with ~7.0M preview verts — yet zero SKIN lines.
Root cause, from source: RB_SurfaceGhoul's early path at
tr_ghoul2.cpp:3425 — surfaces whose `alternateTex` carries a baked
data block have their xyz/normal memcpy'd straight into tess and the
function returns BEFORE the skinning block. The creation preview's
surfaces are generated in that baked-pose form (the UI preview path),
so no backend skinning runs anywhere in the menu path. In-world
Ghoul2 instances (the gameplay case the audit measured) take the
skinning block and will exercise the split. **The checksum proof is
therefore hardware-first**: the M5B7 card's in-game minute is its
receipt (SKINCHK MATCH ×4, SKINFRAME mode=split, CENSUS in game with
worker ticks). The splitoff twin's serial-mode gate comparison was
skipped for the same reason — it could only have re-proven boot/menu.

## Item 4 — Hunk-class relief (as corrected by verdict Part II)

### The two deaths (same tag, same disease)

- M5B5-binary run (verdict Part I): past the FILESYS wall on luck,
  died late on Z_Malloc **4,869,520 B TAG_HUNKALLOC** (heap 91,129,928
  used / 9,492,408 free in 7,826 blocks). Requester convicted by exact
  arithmetic: R_LoadPlanes, yavin1 planes lump 121,738 × 2 × 20 B =
  4,869,520.
- M5B6 proper (verdict Part II): died in model PRECACHE on Z_Malloc
  **1,142,214 B TAG_HUNKALLOC with 25,441,048 B free in 6,507
  blocks** — fragmentation, not exhaustion. BSP read never reached
  (slot serves=0). M5B6's FILESYS shrink (13→5 MiB) exported churn to
  the main heap (13 arena misses vs 6 in the M5B5 run) while the
  slot's 18 MiB sat untouched.

### Census method + the six-run gate relay (census twin, cold +map)

Per-serve accounting on TAG_HUNKALLOC (HUNKCENSUS serve/free ≥256
KiB, HUNKREGION aggregate), then iterative cold-load runs; each run's
death bought one fact:

1. Hunk region served the Part II fatal request (1,142,214 B) — the
   precache cure works. Run died on the humanoid GLA: Z_Malloc
   11,802,401 B TAG_FILESYS (pool 27,163,344 free in 4,799 blocks).
   → big-file slot.
2. `BIGSLOT serve size=11802401` ✓. Died on CM's cached disk image:
   Z_Malloc 8,153,500 B TAG_BSP_DISKIMAGE (pool 19,160,640 free in
   4,745 blocks). Source read found the designed hand-off the M5B6
   note had scoped out: cm_load.cpp retains the image "for the
   renderer's disk-load"; tr_bsp.cpp consumes
   `gpvCachedMapDiskImage` directly and deliberately keeps it as a
   respawn cache (its free is commented out upstream). → CM route
   into the BSP slot.
3. `BSPSLOT serve size=8153500 (CM disk image)` ✓. Died in the
   texture phase on 524,307 B TAG_FILESYS, below the FS band floor.
   → band floor lowered to 256 KiB.
4. Died on 1,048,621 B TAG_FILESYS — FS arena exhausted by churn
   (live 10,272,385 / peak 10,534,548 B, largest hole 262,187).
   → priced the trade: hunk 16→13 MiB, workspace/PNG 6→5 MiB.
5. Died on 4,194,349 B TAG_FILESYS (arena miss again). → FS arena
   backing retired (below).
6. Final layout: deepest run (3,489 log lines, texture builds past
   #2402), died on 262,189 B TAG_FILESYS with the heap genuinely full
   (uordblks 97,251,768 of 100,470,784). HUNKREGION: 1,707 serves,
   **0 fallbacks, peak 2,946,406 B**. Iteration stopped here: the
   cold +map path precaches more than the menu path and last survived
   in M5B3's much lighter layout; the menu path is the deliverable's
   test and remains hardware-first, as in every rung M5B4–B6.

### Final allocator layout (total backings 55.6 MB of the 96 MiB heap)

| Container | Size | Tenant / bound |
|---|---|---|
| BSP slot (M5B6, kept) | 18 MiB | Census-bound by taspir2.bsp 18,006,317 B (largest of all 57 .bsp in Nate's pk3s). Now claimed FIRST by CM's disk image (TAG_BSP_DISKIMAGE, claimant "CM disk image"); renderer's hinted read is the no-cache fallback ("renderer BSP read"). |
| Hunk region (new) | 13 MiB | ALL TAG_HUNKALLOC serves from Com_Init onward (menu → precache → BSP read → map load). Measured precache peak 2,915,782 B (relay) / 2,946,406 B (run 6); the world-era tail (planes 4,869,520 B) is statically sized inside the same region. Overflow → loud libc fallback. Taspir-class maps are the named limit. |
| Big-file slot (new) | 12 MiB | Unhinted TAG_FILESYS ≥10 MiB claims it — the tenant is _humanoid.gla, 11,802,401 B. Released by pointer identity; busy/oversize → loud libc fallback. |
| FILESYS arena | **backing retired to 0** | Accounting retained (band [256 KiB, 10 MiB)); every in-band serve logs its miss. |
| Workspace arena | 5 MiB | Census worst case 4,194,304 B still covered (~0.8 MB margin). |
| PNG arena | 5 MiB | Same census bound. |

### The arena trade, priced (§II.11)

Every hardware load death in the M5 line was a NAMED GIANT — the BSP
read (8,153,500), the GLA (11,802,401), the hunk requests (1,142,214 /
4,869,520) — never the churn. The churn deaths appear only under
reservation-heavy layouts (relay runs 4–5), where reserved-but-idle
containers starve the shared pool. So M5B7 gives each giant its own
container (slot/region/slot above) and returns the FILESYS churn to
the one big shared pool by retiring the FS arena's backing. The hunk
region is sized from the measured precache peak (~2.9 MB) plus the
statically convicted world tail (~4.9 MB planes + drawverts/lightmap
class serves), not from either death alone — one mechanism covers
both deaths, per the corrected scope.

### GLM pins, classified

The Part II pins (1,436,573 + 1,342,993 B held menu→death, never
freed; 1,264,357 B frees late) are FILESYS serves that morphed to
MODEL_GLM/GLA: session-lifetime character residency from character
creation (the 1,436,573 serve = the pk3 census's largest .glm,
1,436,572 B, + FS_ReadFile's +1). They are residency, not leaks, and
not hunk traffic; they stay on the libc heap under the final layout.

## Item 5 — Self-identifying build

- Log file is tag-named: `sdmc:/jka/m5b7.log` (path built from the
  tag in main.cpp; harness_log.h comment updated).
- Log header line 1 keeps the tag (`JKA3DS tag=M5B7 ...`).
- Bottom-screen status shows the tag at boot and at menu:
  `Jedi Knight M5B7 - starting` / `Jedi Knight M5B7 - menu` —
  visible in the gate screenshots.
- Single source of truth: TAG and VER live once in build-m5-7.sh
  (TAG=M5B7, VER=12288) and feed both the compile-time BUILD_TAG and
  makerom -ver; twins derive their tags from the same block.
- Labelling debt from verdict Part II §II.1 cleared: GL instrument
  strings relabelled M5B5 → M5B7 (TEXSUBCHK, PREVIEWDRAW).

## Gate outcome (Azahar, ship binary, Dec 6 2026)

- Boot → MENU REACHED; COREPROBE granted cores 1+2; CENSUS at boot
  and at menu.
- Real menu path driven end-to-end: NEW → difficulty (pulse-diff
  focus tracking; focus order is file order, one TAB at a time) →
  NEXT → **character creation reached** (SPECIES Twi'lek Female,
  COLOR, APPEARANCE thumbnails rendering; TEXSUBCHK MATCH;
  PREVIEWDRAW flowing). The preview PANE still presents empty — the
  pre-existing sub-rect-viewport emission gap (M5B5 §7b), unchanged
  by this build and not in its scope.
- Voluntary clean exit from creation (START): `JKA3DS tag=M5B7 EXIT
  clean`. (An earlier session exited at frames=130 with no key sent —
  Azahar's documented phantom-START HID flicker at boot; relaunch
  cured it.)
- Census twin relay: six runs as Item 4 above; precache hunk cure
  proven in every run (the 1,142,214 B request served from the
  region), GLA and CM hand-off found and routed, arena trade priced
  by three deaths.
- Hardware-first legs (stated plainly): the menu-initiated load
  (BEGIN) and everything past it — BSPSLOT/BIGSLOT/HUNKCENSUS
  witnesses in load order, MAP REACHED, CENSUS in game, SKINCHK
  MATCH, SKINFRAME mode=split. Azahar cannot activate menu BEGIN
  (documented M5B4–B6 limitation); the card carries the receipts in
  load order: tag line → SKINCHK + worker-up (creation is baked-pose,
  so these land in-game) → HUNKCENSUS/HUNKREGION fallbacks=0 →
  BIGSLOT serve 11802401 → BSPSLOT serve 8153500 (CM disk image) →
  MAP REACHED → CENSUS in game.
