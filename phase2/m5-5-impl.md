# JK M5B5 — implementation record (rung 5)

Scoped by `phase2/hardware-verdict-m5-4.md` §9. Three items plus the
verdict's small rider, carried on M5B4 whole (geometry ring,
single-level pinning, CPU-copy release, staging pool, parachute,
96/48 heap split). Frozen identity: title `0x0004000004a4c200`,
stamp **10.0.0** (makerom `-ver 10240`, major field per the standing
M5-line rule), **TMD parse-back verified from the shipped CIA**
(`title=0x0004000004a4c200 version_raw=10240`). CIA:
`builds/jka3ds-M5B5.cia`, 2,528,704 B.

## Item 1 — the FILESYS arena (third per-tag arena)

**The fatal request, convicted by exact size.** M5B4 died on
`Z_Malloc(): Failed to alloc 8153501 bytes (TAG_FILESYS)` with
18,154,536 B free in 8,022 blocks. 8,153,501 = `FS_ReadFile`'s
`Z_Malloc(len+1, TAG_FILESYS)` (`m4/code/qcommon/files.cpp:1782`)
for `maps/yavin1.bsp` (8,153,500 B, assets0.pk3) — the SP
campaign's BEGIN starts yavin1 (the M5B4 log carries
"Server: yavin1"). The caller is the renderer's
`rd-vanilla/tr_bsp.cpp:1409` whole-BSP read; the buffer is
transient (`FS_FreeFile`, tr_bsp.cpp:1475). CM_LoadMap does NOT
use this path (it streams). The created character's ~24 MB of
MODEL_GLM/GLA residency is legitimate game data and is not
touched; the arena exists so that residency's neighbours cannot
fragment an 8 MB request to death.

**Routing constraint found in the trace.**
`RE_RegisterModels_GetDiskFile` (tr_model.cpp:166) also reads via
FS_ReadFile, and `R_MorphMallocTag` (tr_model.cpp:202) stores the
SAME pointer in the model cache — a morphed block's pointer cannot
move, so evacuation-on-morph is impossible without changing the
shared caller. The arena therefore keeps session-lifetime giants
OUT by size band (below); in-band morphed blocks are safe because
freeing already routes by pointer range.

**Host census** (Nate's `assets0–3.pk3`, 23,744 files), band
[1 MiB, 10 MiB): .mp3 45 (max 4,294,940), .tga 36 (max 4,194,348),
.png 34 (max 3,237,185), .bsp 31 in-band (largest in-band
t3_hevil.bsp 10,431,564 — just over the top), .gla 12 (max
10,464,694), .glm 6 (max 1,436,572). Out-of-band giants:
taspir2.bsp 18,006,316; yavin2.bsp 14,463,500; kor1.bsp
12,579,718; `_humanoid.gla` 11,802,400 (the session pin that must
stay out). Yavin1-path in-band pins ≈ 3.6 MB
(`_humanoid_yavin1.gla` 2,178,412 + player GLM ≤ 1,436,572). MP3
buffers load after the BSP buffer is freed, so they never contend
with it inside the arena. (.roq files are streamed by cl_cin.cpp,
never whole-file reads — out of class.)

**Design (as shipped in `z_memman_pc.cpp`).** Threshold 1 MiB
(1,048,576 — also captures the historical 1,048,621 B menu-TGA
failure from the M5B4 gate). Band [1 MiB, 10 MiB). Arena 13 MiB
(13,631,488 B) = the fatal transient 8.15 MB + bounded pins
~3.7 MB + ~1.1 MB slack. Same coalescing free-list discipline and
accounting as rungs 1–2; freeing routes by pointer range, so
morphed in-band blocks free correctly. Log lines: in-band miss →
`M5ZARENA filesystem arena miss size=%d - libc fallback`; serves
≥ 4 MiB → `M5ZARENA filesystem serve size=%d (BSP-class read)`;
≥ band top → `M5ZARENA filesystem band fallback size=%d (>= %d
band top) - libc path`. Arena state prints with every zone dump
(`JKArena_PrintStats`, arenas[3]).

**Funding arithmetic.** The commit ceiling is 186,646,528 B and
M5B4's exit commit was 185,384,960 (≈1.26 MB headroom) — a new
arena cannot grow the heap, and the linear heap is not a source
(M5B4 texture addresses reach ≈46.7 MB into the 48 MiB span on
the yavin1 path). Funded by: workspace arena 8 → 6 MiB and PNG
arena 8 → 6 MiB (each still ≥ 1.43× its proven peak — workspace
proven peak payload 4,194,304 B across two full loads; PNG census
worst 4,194,304 B + row array, hardware peak 2,099,200 B) plus
displacement of the in-band class out of the fragmented general
pool. Net backing change +9 MiB; the general pool keeps ~9 MB of
fragments at the M5B4 death workload.

**Documented limit.** Reads ≥ 10 MiB stay on the libc path
(logged): the yavin2 / kor1 / taspir2 BSPs remain exposed to the
same fragmentation class. The structural follow-on is a streamed
renderer BSP read (CM already streams its copy) — named, NOT
built in M5B5.

**Gate-found addition (same build).** The first gate boot showed
four boot-phase arena misses with no way to tell a dead arena
from a full one: `JKArena_Init` tried once, lazily, and failed
silently. Two changes: (1) every arena now logs its init outcome
once (`M5ZARENA %s arena init OK backing=%d` / `init FAILED …`);
(2) the FILESYS backing is taken eagerly in
`Com_InitZoneMemory`, while the heap is at its youngest (the
workspace/PNG backings keep their proven lazy timing). The
verification boot (below) proved `filesystem arena init OK
backing=13631488` — and the same four boot-phase misses still
occurred with the arena live, so they are genuine concurrent-
holder pressure during menu-art precache (several 1–4 MB TGA
buffers in flight at once), served by the libc fallback with no
failure. The decisive witness is the load-start serve of
8,153,501 on Nate's run.

## Item 2 — backdrop witness (TEXSUBCHK)

The M5B4 menu backdrop (rainbow static in Nate's photo) is the
cinematic-fed texture: 78 TexSub updates applied, 0 dropped, the
freeze window cycled clean — the log could not reach whether the
copies land. M5B5 adds the DEMOTECHK discipline to
`gl_texture.c`: the first 4 sub-updates of a texture and every
60th are snapshotted into a 4-slot round-robin (name, C3D_Tex
pointer, staged FNV-1a of level 0, byte count); two frames later
(`JKA_RETIRE_AGE`, in `jkaTexFrameTick`) the destination is read
back through the recorded pointer (verified unchanged) and the
checksums compared:
`jkaGL M5B5 TEXSUBCHK tex=%u sub=%u staged=%08x readback=%08x
MATCH/DIFF bytes=%u superseded=%u` (GONE/NOREAD variants logged
likewise). Written caveat, in the code: a CPU-side readback
cannot see a missing GPU cache flush (the Sam B34 lesson) — but
the sub path already calls `C3D_TexFlush` per upload, and the
M4-6 failure class (the copy never landing at the recorded
address) is exactly what a readback sees.

**Gate evidence.** Run 1: **11/11 MATCH** (tex 2056, subs 1, 2, 3,
60, 120, …, 480; bytes=1048576; superseded=0). Run 3: 5/5 MATCH.
Final-binary verification boot: MATCH-only, 0 DIFF. In Azahar the
copies land byte-exact — and the backdrop still renders as static
in emulator screenshots, so in-emulator the corruption sits in
what is staged or how it is sampled, not in the copy. The
hardware run is the verdict; its log's TEXSUBCHK lines are the
witness either way.

## Item 3 — character preview: instrument shipped, gap convicted to the layer's presentation

Host trace: the preview widget is `ITEM_TYPE_MODEL`
(OpenJK `code/ui/menudef.h:30`); `Item_Model_Paint`
(ui_shared.cpp ~7130) builds a refdef with
`rdflags = RDF_NOWORLDMODEL`, `ent.ghoul2 = &item->ghoul2`,
`ent.radius = 1000`, a custom skin; `DC->renderScene` →
`trap_R_RenderScene` → `RE_RenderScene` (tr_scene.cpp:271) →
`R_AddEntitySurfaces` routes the hModel=0 + ghoul2 entity via
`R_AddGhoulSurfaces` (tr_main.cpp:1351). The Ghoul2 instance is
created at item setup (ui_shared.cpp:3211-3228). The viewport
path is SHARED with the working in-game view. No small convicted
gap was found host-side, so per the brief's fallback the build
ships the named instrument: **PREVIEWDRAW** (`gl_core.c`) counts
any submit whose viewport is not the full frame (the preview is
the only sub-rect-viewport scene in the menu phase) and logs
`jkaGL M5B5 PREVIEWDRAW #%u vp=%d,%d %dx%d class=%d verts=%d`
(first 8, then every 500th); the 10-s report carries
`previewDraws=%u(%u verts)`.

**Gate evidence — the instrument convicted the layer, not the
UI.** At character creation: 12 submits / 11,658 verts,
vp=222,29 186×169, class=1 (ghoul2) — the draws DO reach the
layer, with the model resident (M5B4's zone proof). On the saber
screen the preview-class counter ran past #155000 (the saber
preview pane, vp=8,-27 383×306, submits every frame). The pane
still renders empty in Azahar, exactly as on Nate's hardware.
**Conclusion: the gap is in the layer's emission/presentation of
sub-rect-viewport submits, not upstream** — UI/G2 generate and
submit them. No fix is shipped (unproven mechanism); the named
next suspect is `emitState` under a sub-rect viewport (the
layer's `C3D_SetViewport` axes-swap mapping in gl_matrix.c /
gl_core.c).

## Rider — verdict §9 item 4

`M5 LOAD STARTED (menu-initiated)` now also fires at the
parachute-release condition (same block in client_boot.cpp), so
the witness no longer depends on the load reaching a
CA_LOADING/PRIMED/CINEMATIC frame — M5B4's load died before that
witness could fire. The NOT REACHED budget counts from there too.

## Gate (Azahar, isolated user dir, display :96)

Ship-binary evidence in
`phase2/scratch/azahar-m5b5/evidence-20261205-194744/` (runs 1–3)
and `evidence-20261205-210741/` (final binary).

- **Menu leg — the traversal M5B4's gate never achieved:**
  boot → MENU REACHED → NEW → difficulty (JEDI) → **character
  creation** (species, swatches, HEAD/TORSO/LEGS coherent; the
  preview pane empty — Nate's hardware observation reproduced)
  → **saber menu** (hilt, blade colours, combat style, BEGIN
  GAME). The character precache ran in full.
- **The load leg is NOT gate-proven, stated plainly.** BEGIN
  GAME could not be activated in Azahar (TAB focus walks, the
  proven nudge recipe, a 6-point A grid-probe over BEGIN's rect,
  and stepping all three itemDefs sharing that rect — no load
  ever started, no error logged). The sanctioned fallback (a
  pre-made save created through the PC menu flow,
  `auto_yavin1.sav`) reached the LOAD screen with the save
  listed, but the LOAD GAME button's activation was defeated by
  the same emulator input fidelity — focus mechanics were proven
  working (a probe press landed on DELETE GAME and wiped the
  gate-SD copy, since re-copied; the original in user-data was
  never touched). This is the documented Azahar UI limitation
  (the M5B4 gate hit the same wall), not a build defect: Nate's
  M5B4 hardware log shows clean D-pad traversal of these exact
  menus. The load leg — BEGIN → the arena's BSP serve → MAP
  REACHED — transfers to his hardware run, which is this build's
  test card.
- **Final-binary verification boot** (after the arena-init
  addition): `filesystem arena init OK backing=13631488`,
  workspace/PNG init OK, band fallback for the 11,802,401 B
  `_humanoid.gla` exactly as designed, MENU REACHED, TEXSUBCHK
  MATCH-only, voluntary START → `EXIT clean`.
- Ring in the menu phase (run 1): vHigh 176 → 3,397, iHigh
  264 → 12,660, flushes=0 — same shape as M5B4; the at-reach and
  in-game ring numbers remain hardware-owed.

## What Nate's run answers (test-card-m5-5.md)

1. Does the menu-first load complete? — `M5ZARENA filesystem
   serve size=8153501 (BSP-class read)` + `M5 LOAD STARTED
   (menu-initiated) … (parachute-release witness, M5B5)` +
   MAP REACHED.
2. The spawn-view photo — streaks gone? yellow gone? (the
   ring + single-level picture verdict, owed since M5B3).
3. TEXSUBCHK MATCH/DIFF totals for the backdrop texture.
4. The character-preview pane: `previewDraws=` in the periodic
   reports (draws reaching the layer on hardware too?).
