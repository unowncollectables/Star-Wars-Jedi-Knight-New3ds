# JK M5B12 — implementation record

Base: M5B11 whole (FSSLOT, BSPSLOT, hunk region, BIGSLOT, NDSP
sound, the preview fold, the skinning split — all hardware-proven;
undisturbed). Scoped by `hardware-verdict-m5-11.md` §6 (Item 1) and
the Witness adoption order (Item 2 — Star Wars adopts THE WITNESS
second, after Sam). Ship binary: `builds/jka3ds-M5B12.cia`, title
0x0004000004A4C200, **version 17.0.0 verified by TMD parse-back
from the shipped CIA** (raw 17408; TAG/VER in `build-m5-12.sh` are
the single source for the log name `m5b12.log`, the bottom-screen
tag, and the witness tag `JK/12`).

## Item 1 — MAPGLA: the per-map humanoid GLA container

### The death it answers

M5B11 cleared every containered wall and died ~9 s into the load,
in Game Initialization, on
`models/players/_humanoid_yavin1/_humanoid_yavin1.gla`
(2,178,413 B, TAG_FILESYS). FSSLOT refused it by name (pin-class —
a rule written for the SESSION humanoid's morph class, which
cannot distinguish the per-map file), BIGSLOT was held by the
session GLA, the FS arena's backing is 0, and libc failed it with
20,041,104 B free in 8,470 blocks.

### Census (assets0–3.pk3, Dec 6 2026, python zipfile)

**32 per-map humanoid GLAs, all in assets1.pk3, no name in more
than one pk3** (so no override question). On-disk sizes; an
FS_ReadFile request is size+1.

| Size (B) | Member |
|---|---|
| 10,464,694 | _humanoid_kor2 (max → 10,464,695 B request) |
| 6,627,092 | _humanoid_taspir2 |
| 5,755,776 | _humanoid_vjun3 |
| 5,395,360 | _humanoid_yavin1b |
| 2,178,412 | _humanoid_yavin1 (the M5B11 killer) |
| 1,785,606 | _humanoid_yavin2 |
| 1,513,092 | _humanoid_t1_sour |
| 1,461,168 | _humanoid_vjun2 |
| 1,379,344 | _humanoid_t2_rogue |
| 1,284,124 | _humanoid_t3_bounty |
| 1,088,234 | _humanoid_hoth3 |
| 1,017,198 | _humanoid_t2_trip |
| 846,698 | _humanoid_t1_danger |
| 733,764 | _humanoid_kor1 |
| 606,228 | _humanoid_t2_rancor |
| 590,758 | _humanoid_t1_surprise |
| 572,814 | _humanoid_academy5 |
| 523,546 | _humanoid_academy2 |
| 438,750 | _humanoid_hoth2 |
| 420,198 | _humanoid_t3_stamp |
| 403,086 | _humanoid_academy1 |
| 362,002 | _humanoid_academy3 |
| 333,812 | _humanoid_academy4 |
| 333,812 | _humanoid_academy6 |
| 204,762 | _humanoid_t2_dpred |
| 171,356 | _humanoid_t1_inter |
| 171,010 | _humanoid_t1_fatal |
| 150,040 | _humanoid_t1_rail |
| 150,040 | _humanoid_vjun1 |
| 90,024 | _humanoid_t3_byss |
| 63,472 | _humanoid_taspir1 |
| 53,124 | _humanoid_t3_hevil |

Reference (excluded class): the session file
`models/players/_humanoid/_humanoid.gla` = 11,802,400 B — BIGSLOT's
tenant, claimed by size.

### Lifetime (from source)

The name is built in `code/game/NPC_stats.cpp:1129`
(`Com_sprintf(skeletonMapName, "_humanoid_%s", mapName)`) and
precached at `:1137` via `gi.G2API_PrecacheGhoul2Model` during
`G_ParseAnimFileSet` at SP Game Initialization (the session GLA is
precached first, `:1130`). `G2API_PrecacheGhoul2Model`
(`rd-vanilla/G2_API.cpp:765`) is `RE_RegisterModel`; the load path
(`rd-vanilla/tr_ghoul2.cpp:4653`) calls
`RE_RegisterModels_Malloc(size, buffer, mod_name, &bAlreadyFound,
TAG_MODEL_GLA)` — the FS_ReadFile buffer (TAG_FILESYS, read-name
window active) is **morphed in place** and kept as the model's GLA
data in the model cache. It is freed through `Z_Free` when the
cache purges the model. The purge's exact shape matters for the
single-holder design: eviction runs from
`RE_RegisterModels_LevelLoadEnd` at the NEXT map's first
snapshot, and only for entries over the model-pool budget
(`r_modelpoolmegs`, default 20 MB) — so a predecessor map's GLA
can still be resident when the successor's precache runs, and
per-map GLAs are co-resident across a transition by design (the
session GLA is co-resident always). So: the claim happens at
the FS_ReadFile Z_Malloc, before the morph; release is by
pointer identity in Zone_FreeBlock, which covers every lifetime
including session-long. Exactly one per-map GLA is read per map
init (name-cached afterwards). If a successor map's GLA is read
while a predecessor still holds the slot, the claim takes the
loud busy fallback (the pre-M5B12 route) — never blocks, and
the fallback line in the log is the receipt that the purge
ordering bit.

### Design (z_memman_pc.cpp, the BSPSLOT pattern verbatim)

- **Backing 11 MiB (11,534,336 B)** — census max request
  10,464,695 B + header/tail + ~1.07 MB slack (BSPSLOT carries
  ~868 KB over its tenant, BIGSLOT ~780 KB; same shape).
- **Claim predicate** `JK_FS_IsPerMapHumanoidRead()`: the current
  FS_ReadFile name's basename starts with `_humanoid_`
  (case-insensitive) and ends `.gla`. The session file's basename
  is `_humanoid.gla` — it does **not** match (no trailing
  underscore), so BIGSLOT keeps it with no special case.
- **Placement**: inside Z_Malloc's TAG_FILESYS branch, BEFORE the
  FSSLOT band test and before the pin-class refusal (the refusal
  is what killed M5B11; the per-map class is its named
  exception). Size floor JK_FS_ARENA_MIN (256 KiB), the tree's
  band floor: the 24 members ≥256 KiB are containered; the 8
  sub-floor members (53–205 KB) ride the pool like all sub-band
  traffic — no sub-256 KiB FILESYS serve has failed on hardware
  in the M5 line. A declined claim (busy/oversize/unbacked, each
  logged loudly by the slot) suppresses the now-redundant
  pin-class line for that read and continues down the pre-M5B12
  routes. The BIGSLOT `else if` gained a `pMemory == NULL` guard
  so a MAPGLA serve can never be overwritten by a second serve.
- **Release**: pointer-identity branch in Zone_FreeBlock (the
  block's tag was morphed to TAG_MODEL_GLA — routing is by
  pointer, not tag, like every slot).
- **Accounting**: `M5B12 MAPGLA serve/release` lines per event +
  a stats line in JKArena_PrintStats in the family shape
  (size/state/held/serves/busyfallbacks/oversizefallbacks/
  peakpayload), printed in every zone dump.

### Funding — revised by this build's own first gate

The design started with an 11 MiB carve from the declared 96 MiB
process heap (backings 60,817,408 → 72,351,744 B). **The first
gate run killed that funding with evidence**: the run died during
the menu-asset phase on `gfx/menus/menu_boxes_left.tga`
(524,333 B, TAG_FILESYS, libc fallback — a read M5B11 served),
and the failure dump's M5ZMALLINFO reads
`arena=100249600 uordblks=99724136 fordblks=525464 ordblks=4681`
— at menu time the process heap is **full**; the eager carve came
out of the exact tail the menu's libc-fallback reads live in.
There is no 11 MiB of slack in that heap at boot; the earlier
containers were funded when there was.

**The backing now comes from the linear heap** (the separate
48 MiB `__ctru_linear_heap`), via `linearAlloc`, with a
process-heap malloc as the logged fallback if the linear carve
ever fails. The linear heap's consumers are bounded and small
(the GL ring ~2.3 MiB, the 1 MiB texture staging pool, the DSP
wave buffer, citro3d's command buffer), and the init line
receipts the room on every run — in the passing gate:
`M5B12 MAPGLA init OK backing=11534336 (linear heap, free
before=45442048 after=33907712)`. Process-heap backings stay
M5B11's 60,817,408 B exactly; neither heap's commit moves (both
are declared regions). A linear-heap block is ordinary
CPU-addressable RAM for the zone layer's purposes (parsed in
place, freed by pointer identity); the backing is never freed,
like every other slot's, so no `linearFree` is owed.

## Item 2 — THE WITNESS client (JK adoption)

Per `~/workspace/the-witness/client/INTEGRATION.md` and the
protocol spec (`~/workspace/programme-support/witness-protocol.md`
§2/§5: same W31* tokens, same fields, own tag).

- **RSF/soc finding**: `phase2/m4/jka-178.rsf` **already grants
  `soc:U`** (ServiceAccessControl, line 238; the `socket:` module
  is also in the Dependency list, line 282). **No RSF change was
  needed or made.** The witness is the tree's first socInit
  caller; the engine's own networking stays stubbed fail-closed,
  untouched.
- **Files**: `gl-layer/include/jka_witness.h` (waypoints, gates,
  entry points) + `m4/platform3ds/jk_witness.cpp` (cell, sampler,
  both channels). The m4 Makefile wildcards `platform3ds/*.cpp` —
  no Makefile change. Tag `JK/12` is parsed from `g_m4BuildTag`
  at init, so TAG in `build-m5-12.sh` remains the single source;
  the fallback file is `sdmc:/jka/m5b12-witness.log` (derived from
  the same tag, lowercased, like the engine log).
- **Waypoints** (JK numbering mirrors Sam's): engine 1
  FRAME_BEGIN (Com_Frame entry, `code/qcommon/common.cpp`), 2
  RENDER_START / 3 RENDER_END (around `CL_Frame`), 4 SWAP_CALL /
  5 SWAP_RET (around `jkaGL_PlatformPresent` in
  `WIN_Present`); backend 6 BEGINFRAME
  (`jkaGL_PlatformBeginFrame`), 7 SUBMIT (`jkaSubmitInternal`
  entry — the layer's single submit choke point), 8 UPLOAD
  (after both `C3D_TexLoadImage` call sites in gl_texture.c), 9
  REWIND (ringFlush entry), 10 FENCE_IN / 11 FENCE_OUT (around
  ringFlush's fence, both branches), 12 ENDFRAME
  (`jkaBackend_Present`).
- **Sampler**: dedicated `threadCreate` thread (256 KiB stack,
  creator's priority), created at the top of `M4_RunClient`
  before Com_Init, stopped only at the two client-loop-over
  teardown points (recovery-branch return, post-loop
  fallthrough). Never joined across a load — nothing in any load
  path touches it. Core: 2 first from the boot census
  (`g_jkCoreGranted`, main.cpp's raw svcCreateThread probes —
  probe-verified at boot), core 1 next, its own probe as
  fallback, ideal core last. Emission is sampler-thread only,
  through its own FILE*/socket — **never through CL_RefPrintf**
  (the M5B7 crash site).
- **Channels**: UDP stream, target from `sdmc:/jka/witness.cfg`
  (`ip=`/`port=`), default broadcast 255.255.255.255:39731,
  non-blocking, socInit on the sampler thread (logging only);
  private per-line-flushed SD file. Identical lines, identical
  sequence numbers. Emission policy is the protocol's: 5 s
  heartbeat while flowing, every 250 ms once the engine layer
  has dwelled ≥1 s, the 32-entry ring dumped once per episode
  at ≥2 s.
- **Field mapping** (documented in jk_witness.cpp's header):
  engframes = FRAME_BEGIN stamps; frames =
  `jkaGL_PlatformFrameCount()`; draws = SUBMIT stamps; staged /
  ringoff / gxq from the new `jkaGLDebugWitnessRing` getter in
  gl_core.c (current ring cursors + flush count as gxsub);
  cmdbuf = 0 and trace = 0 — JK exposes no citro3d
  command-buffer or staging-trace counter; the fields ride as
  documented constants so the record shape stays Sam's.
- **Release strip**: `-DJK_WITNESS=0` compiles the TU to empty
  entry points and every call site still links;
  `-DJK_WITNESS_NET=0` keeps the file channel only. The ship
  build passes neither.

## Gate evidence (Azahar, CIA route, ship binary)

Route note: the .3dsx route (`azahar-jk.sh`) panics at ~3 s for
BOTH M5B12 and M5B11 (bisected — the route is broken for the
current tree, not an M5B12 regression; the 178 MB grant lives in
the CIA's exheader). The gate therefore ran the M5B10/M5B11
route: CIA installed into an isolated Azahar user dir
(`scratch/azahar-m5b12`, display :93), booted, driven with
`gate-step-m5b12.sh`. Evidence dir:
`phase2/scratch/azahar-m5b12/evidence-20261207-034824/`
(`gate-m5b12.log`, `gate-m5b12-witness.log`, screenshots).

First gate (process-heap funding): died in the menu-asset phase
on the 524,333 B font read — the funding evidence above. The
binary was rebuilt with linear-heap funding; everything below is
the rebuilt ship binary (the shipped CIA).

- **Boot → menu**: `M4 MENU REACHED state=CA_DISCONNECTED
  frames=300 fps=15.2`. Bottom screen reads "Jedi Knight M5B12 -
  menu" (screenshot `creation-1.png`).
- **Containers**: BSPSLOT/BIGSLOT/FSSLOT init lines unchanged;
  `M5B12 MAPGLA init OK backing=11534336 (linear heap, free
  before=45442048 after=33907712)`. FSSLOT served the menu TGA
  transients (serve/release pairs) exactly as M5B11. **Zero
  `Failed to alloc` lines in the whole gate log.**
- **Witness (file channel)**: `JK/12 W31HEAD file=sdmc:/jka/
  m5b12-witness.log core=2 … build=JKA3DS-M5B12`, then
  `W31NET stream=on target=255.255.255.255:39731 socInit=ok`,
  and the expected gate limit named by the client itself:
  `W31NETERR first sendto failed errno=13 (Permission denied) -
  stream dead this run, file channel authoritative` (Azahar's
  soc:U refuses sends; every datagram failed and was counted —
  final `net=0/334`). **288 W31 sample lines**: heartbeats while
  flowing, 250 ms cadence in parks, a W31RING dump on the boot
  park; engframes advanced 0 → 7,600 across the session, draws
  to 209,359, staged/ringoff/gxq carrying live ring values.
  `W31END … seq=265450 net=0/334` at shutdown.
- **Sound**: `M5B12 SNDINIT ok …`, SNDSTAT lines with
  dmaPos = 2 × dspFramePos (300/600 submits sampled) — the
  M5B10 contract intact.
- **FUNNEL**: 64 lines, no printf crash, no Z_Malloc failure.
- **Creation drive — attempted, not certified** (stated
  plainly, same as the M5B10 and M5B11 gates): NEW → the
  difficulty screen was reached and photographed; the Tab
  focus ring + lossy key delivery then walked focus into the
  SETUP menu instead of NEXT, and creation was not driven.
  Creation's distinct paths (SKINCHK, preview) are untouched by
  this build except the frame-loop stamps; their receipts stay
  hardware's, as they were for M5B11.
- **Exit**: START → `M4 EXIT: client loop returned —
  trigger=START (voluntary)`, `JKA3DS tag=M5B12 EXIT clean`.

The load leg was not attempted in-gate (hardware-first, per the
standing rule). The MAPGLA serve receipt — the load's seventh
asking — is the hardware run's to give (see the test card).

## What would change my mind

- A hardware run whose zone dump shows MAPGLA serves=0 after a
  completed Game Init: the claim predicate or its placement is
  wrong (the name window or the branch order), and the yavin1
  read took another route.
- A busy-fallback line on the FIRST map load: the single-holder
  assumption about purge ordering is wrong and the slot needs a
  second holder or an eviction claim.
- linearSpaceFree at MAPGLA init materially below the gate's
  45,442,048 B on hardware: the linear heap has a consumer the
  gate didn't exercise, and the funding needs re-pricing.
