# JK M5 rung 1 — implementation record (M5B1)

**Verdict: Gate 1 FAILED at the gate's own budget rule — the academy5
load dies on a 16 MiB `Z_Malloc` (TAG_TEMP_WORKSPACE) before CA_ACTIVE.
No hardware card was written.** The rung's engineering (static jagame
link, dispatch wiring, collision resolutions, watchdog, sound census
counter, quiet screens) is built, linked, packaged and
emulator-verified up to the failure point, and the failure is
convicted to a single function with a named next diagnostic. Per
azahar-gate-m5-1.md, a Z_Malloc failure is "a budget finding, not a
retry cue": the dump was recorded and the gate stopped there.

Baseline: rung 0 (m5-0-impl.md) — zone peak 41,245,184 B (39.33 MB)
under menu+CM load, CM-probe build, academy5 CM resident pattern
proven. Tree: phase2/m4 (shared; M4-5 shipped from it earlier).

## What shipped in the build

- **(a) jagame static link.** Full SP game set in the monolith:
  code/game (113 TUs — see the g_vehicleLoad note), code/cgame (42),
  code/icarus (5: BlockStream, IcarusImplementation, Sequence,
  Sequencer, TaskManager), code/Ratl (1), code/Ravl (2), code/Rufl
  (2); 166 jagame objects, 302 objects total at link.
  `-DSP_GAME` is applied target-specifically to jagame objects only
  (Makefile GAME_CPPFLAGS), never to the engine/renderer sets.
  INCLUDES extended with the six jagame dirs (cgame includes
  game headers; upstream's own jagame include set is the model).
- **(b) Dispatch seams.** `Sys_LoadSPGameDll("jagame")` → the static
  jagame, returning the game handle (M4_HANDLE_GAME). `Sys_LoadFunction`
  resolves `dllEntry`/`vmMain` ONLY on the game handle, each with a
  DISPATCH log line; Sys_LoadGameDll and the legacy paths stay stubs.
  Gate evidence (run 2): dllEntry → 0x2c8880, vmMain → 0x2b74b8 —
  both match the shipped ELF's symbols exactly, and vmMain binds
  **cgame's** entry (renamed cg_vmMain, §collisions), never the UI
  module's.
- **(c) Collisions** — the deliverable list is §Collisions below:
  exactly 9 multiple-definition errors at first full link, 0
  undefined references.
- **(d) Baked `+map academy5`** + the M5 MAP REACHED / NOT REACHED
  watchdog (frame budget 9000) with post-load zone dump
  (zone_details), stack watermark and the sound census line — all
  wired; none fired, because CA_ACTIVE was never reached.
- **(e) CG_S_REGISTERSOUND counter** (plan B5): vendored
  code/client/cl_cgame.cpp counts CG_S_REGISTERSOUND calls into
  `s_m5CGRegisterSoundCalls`, read back via
  `M5_CGRegisterSoundCount()` (declared in m4_platform.h), printed
  by the watchdog's M5 SOUND CENSUS line. Untested live — it sits
  behind MAP REACHED.
- **Save contact:** only the plan's two incidental layout-independent
  touches (autosave-slot wipe on SV_Map_; no .sav read or written).
  Nate's saves untouched; the fixture-save load remains a later rung.
- **Identity/rules:** frozen title 0x0004000004A4C200 / CTR-P-JKM4,
  full-hardware 178 MB exheader as rung 0 shipped it, native
  400×240 1:1, no config swapping. CIA: builds/jka3ds-M5B1.cia
  (2,521,024 B), icon = the programme JK icon (md5
  3d0f668118f6b46dd620a92ceb17c84e, matches
  programme-support/icons/smdh/jk.icn). **TMD parse-back reads
  version 5.0.0, not 5.1.0**: this makerom drops the minor/micro of
  `-ver 5136` (proven across M4-5, M5CM0 and M5B1 — all read 5.0.0).
  Same collision M4-5 flagged; the frozen-identity version scheme
  needs a parent-level answer (build number in the MAJOR field is
  the Sam line's workaround).
- **ELF size:** M5B1.elf 59,267,572 B vs M4-3's 21,979,192 B
  (+37,288,380 B) and rung 0's 22,008,880 B — the jagame+cgame+
  icarus static link, DWARF included.

## Collisions (9 — all resolved by renaming the jagame side only)

Mechanism: Makefile GAME_RENAMES (-D defines applied to jagame
objects only, each entry commented in the Makefile). Engine symbols
are never renamed. dllEntry and GetGameAPI did NOT collide.

| # | Symbol | jagame side | engine/other side | Rename |
|---|--------|-------------|-------------------|--------|
| 1 | TranslateSaberColor | game NPC_stats.cpp | UI ui_saber.cpp (byte-identical Raven-copied helper) | G_TranslateSaberColor |
| 2 | Com_Error | game g_main.cpp (trap forwarder → gi.Error) | engine common.cpp | G_Com_Error |
| 3 | Com_Printf | game g_main.cpp (trap forwarder → gi.Printf) | engine common.cpp | G_Com_Printf |
| 4 | com_buildScript | game's own cvar_t* (g_main.cpp) | engine common.cpp (renderer keeps a third, r_com_buildScript) | g_com_buildScript |
| 5 | SaberParms | game wp_saberLoad.cpp, 1 MiB parse buffer | ui_saber.cpp, 512 KiB buffer (sizes differ by design — separate buffers) | G_SaberParms |
| 6 | vmMain | cgame cg_main.cpp | UI module ui_main.cpp | cg_vmMain |
| 7 | animTable | cgame animtable.h header table | same header via ui_shared.cpp | cg_animTable |
| 8 | trap_CIN_PlayCinematic | cgame cg_syscalls.cpp | UI ui_syscalls.cpp | cg_trap_CIN_PlayCinematic |
| 9 | trap_CIN_StopCinematic | cgame cg_syscalls.cpp | UI ui_syscalls.cpp | cg_trap_CIN_StopCinematic |

Collision #6 is the load-bearing one (plan §2.1): exactly one
vmMain answers to the name — the UI's — and the game dispatch
declares `cg_vmMain` by that name, so it can never bind to the UI
entry by accident. Post-link symbol audit on the shipped ELF:
GetGameAPI, cg_vmMain, dllEntry, cg_animTable present; both
SaberParms and G_SaberParms present; engine Com_Error/Com_Printf
coexist with G_Com_Error/G_Com_Printf; three com_buildScript
copies (engine / g_ / r_). DWARF spot-check on jagame objects:
enumeration types all DW_AT_byte_size 4 (the enum flag-day holds).

Two source-level fixes the link required (not collisions):
- **FxSystem.cpp vendored** (code/cgame): FxSystem.h declares
  PlaySound/PlayLocalSound with `sfxHandle_t` (= int32_t = `long`
  on ARM EABI); the upstream definitions said plain `int` —
  distinct C++ types on this target, invisible on desktop. Both
  definitions patched to sfxHandle_t (M5 PATCH comment in-tree).
- **g_vehicleLoad.cpp excluded** (both Makefile file lists, reason
  commented): upstream's SPGameGameFiles has 113 game TUs; this
  snapshot's code/game carries g_vehicleLoad.cpp as a stale 114th
  whose vehFields table predates the current g_vehicles.h
  (references VEH_PARM_MAX, gunswivelBone, exhaustFX — none exist
  in the header; gunswivelBone appears nowhere else in the tree).
  Upstream's live loader is bg_vehicleLoad.cpp. Verified by exact
  list-vs-disk comparison of all six jagame sets — game is the
  ONLY set with an extra file (cgame 42/42, icarus 5/5, Ratl 1/1,
  Ravl 2/2, Rufl 2/2). Also: code/game/g_headers.h is absent from
  this snapshot's JKA tree (only the JK2 tree has it); it is
  carried as a real file copied verbatim from codeJK2 — a symlink
  fails because GCC resolves its "../game/..." relative includes
  against the physical directory and drags in the JK2 header chain.

## Gate 1 — per run

Gate spec: phase2/advance/m5-plan/azahar-gate-m5-1.md. Gate 1B
(bad-map probe, build-m5-1b.sh) was NOT run: with 1A failed on the
gate's record-and-stop budget rule, 1B cannot change the verdict.

**Run 1 (Dec 4, 2026 21:04 UTC, scratch/azahar-m4) — CONTAMINATED,
discarded.** A sibling crew (M4-5 build tree) launched its own run
into the same azahar-m4 user dir at 21:06 UTC; both guests shared
one virtual SD and their boot truncated this run's m4boot.log.
Salvage from a pre-contamination peek (~2 min in): genuine M5B1
lines — Common Initialization Complete, Server: academy5, all
three DISPATCH lines with the ELF-exact addresses above. Process
lesson recorded: M5 gate runs use the isolated scratch/azahar-m5
dir only; azahar-m4 is shared.

**Run 2 (Dec 4, 2026 ~21:14 UTC, isolated azahar-m5) — FAIL
(budget finding).** Proven sequence: boot → Common Initialization
Complete → Server Initialization → Server: academy5 → DISPATCH
Sys_LoadSPGameDll("jagame") + dllEntry/vmMain lines → server spawn
→ renderer re-init → ~18 s load → ingame.menu parse (precache
step) → **`Z_Malloc(): Failed to alloc 16777216 bytes
(TAG_TEMP_WORKSPACE)`** → engine failure dump → Sys_Error
recovery → clean host shutdown → `JKA3DS tag=M5B1 EXIT clean`.
Died at the cgame-precache step of the plan's §1.2 sequence,
BEFORE renderer LoadWorld completion and BEFORE CA_ACTIVE: no MAP
REACHED, no post-load zone dump, no CA_ACTIVE frames.
Failure dump (the gate's required record): **zone live
19,502,706 B (18.60 MB) in 1,206 blocks; zone peak 41,245,184 B
(39.33 MB)**. Tag table: MODEL_GLA 12,375,510 (3 blocks),
HUNKALLOC 2,900,934, MODEL_GLM 2,090,525, FILESYS 1,414,576,
GHOUL2 262,144, CLIENTS 237,672, BSP 57,468, ANIMATION_CFG 52,969,
G_ALLOC 37,083, NEWDEL 32,784, SMALL 17,392, ICARUS 15,649,
IMAGE_T 7,040, MINIZIP 960; TEMP_WORKSPACE live = 0 (no row).
Log: scratch/m5b1/gate1a-run2-m4boot.log.

**Run 3 (diagnostic, tag M5B1Z) — failure reproduced exactly;
requester convicted to the function.** z_memman_pc.cpp was
temporarily vendored with a ZM-TRACE breadcrumb (size + return
addresses for TEMP_WORKSPACE allocs ≥ 1 MiB). addr2line against
the diagnostic ELF: the failing 16 MiB request comes from
**LoadJPG (rd-common/tr_image_jpg.cpp:172)** — LoadTGA is the
other traced caller. LoadJPG computes its workspace as
output_width × output_height × 4, so 16 MiB = a 2048×2048-class
decode. Many 2 MiB and 16 MiB LoadJPG requests SUCCEED before the
failing one. The ZM-TRACE instrumentation was scaffolding only:
z_memman_pc.cpp is restored to pristine upstream in the shipped
build (the diagnostic CIA builds/jka3ds-M5B1Z.cia is kept as
evidence, clearly named).

**The paradox the next step must resolve:** no asset in Nate's
pk3s explains a 2048×2048 decode. Exhaustive host-side scans
(validated JPG scanner, 4,271 JPGs parsed across assets0+assets1,
zero unparsed): largest JPG is 1024×1024 = 4 MiB (textures/yavin/*);
assets2+assets3 contain zero JPG-magic files; no TGA ≥ 15M pixels;
no sound file > 8 MB; academy5.bsp totals 1,601,176 B. So the
failing decode is either a generated/fallback image, a mis-sized
header read, or a texture requested at a size the data doesn't
carry. **Next diagnostic (named, not run):** print the filename
inside LoadJPG when the computed workspace ≥ 8 MiB, plus a
mallinfo snapshot at the Z_Malloc failure — one Azahar run names
the file and the true heap state together.

**Why the alloc fails at all (what's known):** z_memman_pc's
Z_Malloc wraps libc malloc per block — there is no fixed zone
arena to enlarge; on failure it already tries CM_DeleteCachedMap
+ sound freeups and retries before erroring. So the C heap could
not produce a contiguous 16 MiB at that moment. Heap budget
(main.cpp): __ctru_heap_size 96 MiB + __ctru_linear_heap_size
48 MiB = 144 MB of the 178 MB grant. Zone live at death accounts
for 18.60 MB of the heap; the rest of the heap's consumption at
that instant is unmeasured (renderer/GL-layer/image-churn) —
hence the mallinfo half of the next diagnostic. Note
M5_CMPROBE is defined nowhere in the rung-1 build (confirmed in
build-m4-5.sh): the CM probe never ran here, and the zone peak
came out byte-identical to rung 0's anyway — the peak is a
deterministic property of this load path, not probe residue.

## Zone findings vs plan §2.2

- Full-map-load zone peak: **NOT MEASURED** — the load never
  completed. Anyone quoting a number here would be inventing it.
- Zone peak observed in the failure dump: 41,245,184 B (39.33 MB)
  — byte-identical to rung 0's baseline, reached during the
  partial load (boot + menu + map load up to the precache step).
- Zone live at death: 19,502,706 B (18.60 MB), 1,206 blocks.
- The §2.2 headroom question (~147 MB vs the grant) stays open
  until a build reaches CA_ACTIVE and the watchdog's post-load
  dump exists.

## Quiet screens (Nate's rule, Dec 4, 2026 — binds from rung 1)

JK's bottom screen no longer mirrors the log. Implementation:

- **source/harness_log.cpp — HLog lost its printf.** HLog was the
  single choke point for every writer (engine via Sys_Print, GL
  layer via HLogLayer, harness direct); removing the console half
  severs the whole firehose at one point. The SD write + fflush is
  byte-identical to before. New `HStatus()`: the bottom screen's
  ONE live status line — consoleClear + a single printf, redrawn
  only when the text changes (deduped under the log mutex).
- **source/main.cpp:** the two-line banner printf →
  HStatus("Jedi Knight - starting"); the tag line still lands in
  the SD log via the HLog beside it.
- **platform3ds/client_boot.cpp:** status transitions wired —
  "Menu" at MENU REACHED; "Loading academy5..." on the first
  CA_LOADING/CA_PRIMED/CA_CINEMATIC sighting in the MAP watchdog;
  "In game - academy5" at MAP REACHED. (During loads, the
  loadscreen's pre-existing positioned LOAD line at row 12 —
  `LOAD 72% renderer init (...)` — coexists under the status line:
  status + load-stage, the shared layout the rule's refinement
  describes. That line was already compliant and is unchanged.)
- **platform3ds/sys_3ds.cpp:** CON_Print's stray fputs dropped
  (it was called by nothing on the boot path; now it can never
  resurrect the mirror). CON_Init's log text updated for accuracy.
  Note: CON_Init is never actually called on this boot path (0
  hits in both the pre- and post-change logs) — the text is
  correct-but-inert. The engine's own ConsoleLogAppend buffer
  (top-screen game console) is a different sink and untouched.

**Perf plumbing (the saving):** every HLog line used to cost a
libctru console printf — glyph rendering into the bottom console
and, once the 30-row console filled, a full-screen scroll blit
(320×240 CPU copy) per line, on the worker thread's critical
path, for thousands of lines per load — plus the console
framebuffer/texture RAM the mirror kept live. All of that is
gone; the only per-line cost left is the SD fprintf+fflush, which
is the evidence path and stays by design. HStatus redraws cost
one consoleClear + one short printf per stage CHANGE (dozens per
session, not thousands).

**Verification (Azahar, final M5B1 build):** (1) Log census —
every line class in the post-change SD log matches the pre-change
run-2 log exactly: LOADSTAGE 5/5, DISPATCH 7/7, STACK 3/3, zone
dump 1/1 with byte-identical numbers (19,502,706 live /
41,245,184 peak), Z_Malloc 3/3, EXIT clean 1/1, Server: academy5
1/1, Common Initialization Complete 1/1. The quiet-screens change
did not harm the evidence path, and the budget failure reproduces
identically (evidence: scratch/m5b1/gate1a-verify-m4boot.log).
(2) Screenshot mid-load (scratch/azahar-m5/evidence-20261204-215440/
shot-mid.png): top screen shows the Jedi Academy splash; the
bottom screen shows exactly two quiet elements — "Jedi Knight -
starting" and "LOAD 72% renderer init (CL_InitRef -> rd-vanilla
on GL layer)" — and no scrolling text anywhere.

## Incidents

- **Run-1 contamination** (above): sibling crew, shared Azahar
  dir. M5 gates now run only in scratch/azahar-m5.
- **tr_image_jpg.cpp deletion + restoration:** during the run-3
  diagnostic work, an `rm` on m4/rd-common/tr_image_jpg.cpp —
  believed to be a symlink — deleted a real file, and with it the
  upstream snapshot copy it traced to. The compiled .o was never
  harmed. Recovered the same evening from the repo-push staging
  copy (~/workspace/repo-push/jk/phase2/m2/rd-common/
  tr_image_jpg.cpp). Verification: md5 2d1d7bb471393197dc9bf93e7193e78f
  identical across the m4 tree, the repo-push staging and the
  restored upstream snapshot; build10 recompiled tr_image_jpg.o
  from the restored source, and the resulting binary reproduced
  the gate failure byte-identically (zone numbers above). Closed.

## What remains for the parent

1. The budget finding is the rung's headline: Gate 1 cannot pass
   until the 16 MiB TEMP_WORKSPACE request is explained (filename
   diagnostic) and the heap question answered with data
   (mallinfo at failure). Candidate directions once named: the
   request may be bogus (mis-sized decode → fix the requester),
   or legitimate-but-fragmented (heap layout: 96 MiB libc heap is
   the app's own declaration — the RSF/exheader grant is not the
   constraint). No fix was attempted: the gate spec forbids
   treating this as a retry cue.
2. Gate 1B still owed after any 1A pass (build-m5-1b.sh ready).
3. The TMD 5.0.0-vs-5.1.0 makerom behaviour (§What shipped) —
   same open question M4-5 flagged.
4. No test card: the card's payload is MAP REACHED on hardware,
   and MAP REACHED has never happened. The packaged CIA
   (builds/jka3ds-M5B1.cia) exists for the record; it is NOT a
   hardware candidate until Gate 1 passes.

Build script: phase2/build-m5-1.sh (tag M5B1, makerom -ver 5136).
Evidence: phase2/scratch/m5b1/ (build logs build3–build10,
gate1a-run2-m4boot.log, gate1a-diag-m4boot.log,
gate1a-verify-m4boot.log) and phase2/scratch/azahar-m5/evidence-*.
