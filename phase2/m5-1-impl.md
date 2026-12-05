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

---

# Follow-up session (Dec 4–5, 2026) — diagnostic, two convictions, arena fix, COMBINED BUILD, both gates PASS

This section supersedes "What remains for the parent" items 1, 2
and 4 above. All work in the isolated azahar-m5 dir only. Evidence
under phase2/scratch/m5b1diag/.

## Step 1 — the named diagnostic (decisive)

LoadJPG instrumented to print file + header dims + computed
workspace whenever workspace ≥ 8 MiB; mallinfo vendored at the
Z_Malloc failure branch. One run (log
scratch/m5b1diag/gate1a-diag2-m4boot.log, 1,885 lines, EXIT clean)
printed **9 M5JPGDIAG lines, EVERY one with out = exactly 2× hdr
in BOTH dimensions**, all legitimate JFIF files:

- menu/splash.jpg 1024×1024 → out 2048×2048 (16 MiB)
- gfx/interface/console_jediacademy.jpg 1024×512 → 2048×1024
- menu/art/unknownmap.jpg 1024×1024 → 2048×2048
- gfx/menus/charmenu.jpg 1024×1024 → 2048×2048
- gfx/menus/sabermenu_back.jpg 1024×1024 → 2048×2048
- models/players/luke/torso.jpg 1024×512 → 2048×1024
- models/players/jedi_tf/torso_01.jpg 1024×512 → 2048×1024
- models/players/kyle/kyle_torso.jpg 1024×512 → 2048×1024
- gfx/menus/mission_back.jpg 1024×1024 → 2048×2048 (last print
  before the failure — plausibly the failing request itself)

Host SOF verification: the header values are ground truth (the
files really are 1024-class; the host scan of all 4,271 JPGs
stands). M5ZMALLINFO at the failure: arena=85,573,632,
uordblks=49,621,336, **fordblks=35,952,296 scattered across
ordblks=8,852 blocks** — 34.3 MB free, no contiguous 16 MiB.
Fragmentation was the proximate failure mode; the 4×-oversized
requests were the root cause.

## The mechanism — branch (a), an enum-ABI collision (CONVICTED)

Isolated probe (scratch/m5b1diag/probe/: jpgprobe.3dsx built both
ways, driving portlibs libjpeg exactly as LoadJPG does):

**The portlibs libjpeg.a was built with the toolchain's default
SHORT enums; the engine compiles tr_image_jpg.cpp with
`-fno-short-enums` (the M4-3 flag-day).** In jpeg_decompress_struct
the first enum field is out_color_space: library offset **41**
(1-byte), engine offset **44** (4-byte). LoadJPG's write
`cinfo.out_color_space = JCS_RGB` (value 2) at engine offset 44
lands on the LIBRARY's **scale_num** field (offset 44; library had
written scale_num=1/scale_denom=1 at 44/48). jpeg_start_decompress
then computes output = image × 2/1 — a genuine 2× upscale decode:
2048×2048 for a 1024×1024 file, pixelcount×4 = the 16 MiB
workspace. Fields before the first enum (image_width/height at
28/32) agree in both layouts — which is why "hdr" always read
true — and output_width/height/components/scanline/sizeof
(112/116/124/140/464) are IDENTICAL in both layouts (padding
absorbs the growth), so the ONLY poisoned field is the scale pair.

Probe proof, both directions, on an embedded 512×512 JPG:
short-enum build → output 512×512, scale 1/1, djb32 decode
checksum **1607399597 — byte-identical to the host PIL (libjpeg)
reference decode**. -fno-short-enums build → output 1024×1024,
engine-view scale 1/0, checksum differs. Mechanism reproduced in
isolation, arithmetic exact. Desktop never hits this: desktop
OpenJK builds without -fno-short-enums, so layouts match the
system libjpeg. The menus "worked" in M4 builds because a 2×
nearest upscale still looks right after the GL layer's downscale.

**FIX:** compile tr_image_jpg.cpp ONLY with `-fshort-enums`
(phase2/m4/Makefile lines 111–112, target-specific CXXFLAGS/CFLAGS
appended after the global -fno-short-enums, with the full story in
the comment). Everything else keeps -fno-short-enums (the savegame
ABI depends on it). tr_image_jpg.cpp is the only engine TU that
includes jpeglib.h (grep-verified); its compress side
(jpeg_compress_struct) gets the same correction. DWARF in the
built object: J_COLOR_SPACE byte_size **1** in tr_image_jpg.o,
**4** in a control TU. Byte-compare requirement satisfied by the
probe evidence: the fix changes no decode code, only the TU's
enum ABI, and the matched-ABI decode is byte-identical to the
reference decoder.

## The second failure — branch (c), interleave fragmentation

With the JPEG fix + linear policy at heap 96/48, Gate 1A got PAST
the original death and died LATER on a **4,194,304 B (4 MiB)**
TEMP_WORKSPACE request — a true-size 1024×1024 decode — during
renderer LoadWorld (log gate1a-fix-m4boot.log, 3,701 lines). The
LoadJPG buffer IS the image (R_Malloc → *pic → R_CreateImage →
R_Free): it cannot be shrunk or row-streamed, and a raw reusable
pool pointer is impossible because callers Z_Free it (zone magic
validation). Heap experiments, all gated:

- 112 main + 48 linear (160 total): **crt0 PANIC** before the
  harness log existed (guest svcBreak; R3=0x07000000,
  R4=&__ctru_heap_size, R1=0x03000000 — evidence
  gate-ship112-azaharlog.txt). Azahar's application region fits
  144 total, not 160; treated as binding until hardware says
  otherwise. In-guest APPMEMALLOC read 186,646,528 throughout.
- 112 + 32 (144 total): boots, but **C3D_TexInitMipmap FAILED at
  tex 2406/2407** during LoadWorld (linear 32 too small) and the
  same 4 MiB death arrived EARLIER with a **byte-identical zone
  dump** (22.24 MB live / 32.62 MB peak — the request point is
  deterministic). Heap size in the 96–112 range is NOT the binding
  constraint. Diag2 mallinfo at that failure: arena=96,829,440,
  uordblks=73,384,008, **fordblks=23,445,432 in ordblks=8,943
  blocks (avg ≈2.6 KB)** — fragmentation again, convicted twice.

**FIX — a dedicated TAG_TEMP_WORKSPACE arena.** z_memman_pc.cpp
is now a VENDORED REAL FILE at phase2/m4/code/qcommon/
z_memman_pc.cpp (md5 716fcd67b044c041f0dcd09b00dd60c6; pristine
upstream 9d5fb186c10123b0e11d2534ba4cb25e; the build script's
`[ -e ] || ln -s` step preserves it). Delta: 182 diff lines, all
additions except the one `free(pMemory)` line that became a
branch. TEMP_WORKSPACE allocations are served first from a 16 MiB
arena (one backing malloc, lazy init) with its own
address-ordered, coalescing free list; blocks keep the exact
zoneHeader_t/zoneTail_t layout and join the zone list/stats
through Z_Malloc's unmodified tail (Z_Validate, Z_Details_f, tag
accounting stay truthful). Zone_FreeBlock — the single free
funnel — routes by pointer range. Fallback to the original libc
loop (with its freeup retries) is unchanged. Tag audit: TEMP
users are only renderer transients (jpg/tga decode, resample,
fog, draw, init, stencil) — no long-lived holders, no
Z_FreeTag(TEMP) call sites; worst concurrent pair (decode 4 MiB
+ resample 4 MiB) fits with 2× slack. Documented imperfection:
carved size can exceed stamped iSize by <8 B (rounding) or <32 B
(absorbed sub-header remainder); those slivers strand inside the
arena, never corrupt.

Heap in the shipped build: **96 MiB main + 48 MiB linear**
(the original split; total 144 MiB — the Azahar-proven ceiling).
How the split was settled is the "Final shipping configuration"
note at the end of this section: 112/32 also passed both gates
but with 233 failed texture inits; an 80/64 split hung
deterministically in the staged-upload path; 96/48 is the layout
in which uploads demonstrably flow, and the arena — not heap
size — is the branch-(c) fix.

## The combined build (Nate's convergence instruction)

The shipped tree carries all three parts plus the arena:

1. **M4-7 clamp** — phase2/m4-7-clamp.patch applied cleanly to
   all 5 files; the patch's base predated the linear policy, so
   the linear edits were re-applied on top (header allocation
   sentence, texBuild else-branch → C3D_TexInit only, storage
   string, and an M5 header note recording that clamp and
   destination policy are orthogonal). Clamp formula live at
   gl_texture.c:476 (`filterIsMipmap`); demote branch,
   DEMOTECHK, sentinel, promote rebuild, A/B switch all deleted;
   retire list retained for upload-path staging.
2. **Linear texture destinations as the default policy** — no
   live C3D_TexInitVRAM call remains in the layer. Gate-log
   accounting (shipping Gate 1A log): **storage=VRAM builds: 0**
   (M4-6's run: 29 VRAM); every texture build is linear or
   linear-mipmap. No VRAM route remains, so no destination
   witness is owed.
3. **JPEG fix** (Makefile -fshort-enums on tr_image_jpg.o) +
   **TEMP_WORKSPACE arena** (vendored z_memman_pc.cpp).

Quiet screens from rung 1 unchanged. Shipped CIA:
builds/jka3ds-M5B1.cia, 2,521,024 B, md5
d6a9865e5563d9911da55fe80d3539a7. **TMD parse-back of the
shipped CIA itself: version 5.0.0 (raw 5120), title
0x0004000004A4C200** — the makerom minor-drop, stated plainly on
the card (builds/test-card-m5-1.md).

## Gates — BOTH PASS (on the shipping binary)

**Gate 1A** (isolated azahar-m5; shipping evidence log
scratch/m5b1diag/gate1a-ship-m4boot.log, 4,955 lines):
- Common Initialization Complete; DISPATCH
  Sys_LoadSPGameDll("jagame") + dllEntry/vmMain; Server
  Initialization + Server: academy5
- **M5 MAP REACHED state=7 (CA_ACTIVE)** (4896); STACK watermark
  (4897); post-load zone dump: **21,255,888 B (20.27 MB) in
  4,277 blocks; zone peak 34,239,151 B (32.65 MB)** (4939–4941)
- **M5 SOUND CENSUS = 936** CG_S_REGISTERSOUND calls (4942)
- Voluntary START exit → EXIT clean (4951–4955)
- FORBIDDEN: zero Z_Malloc / EB-ERROR / FATAL lines
- Renderer census in-log: 168 CLAMP lines, zero demote/rebuild
  traffic, 0 VRAM builds; **100 C3D_TexInitMipmap failures**
  (the linear-48 shortfall — see the final-configuration note)
- Plan §2.2 headroom: the completed-load zone peak is **32.65
  MB** (vs the CM-probe-only 39.33 MB of rung 0) — the plan's
  question is answered by measurement: a full load peaks LOWER
  than the probe suggested.
- History: the same gate also passed twice on the 112/32 arena
  build (identical zone numbers — the load is deterministic;
  logs gate1a-final-m4boot.log + the run-1 record) and Gate 1B
  passed on that build too. The shipping binary was re-gated in
  full (1A + 1B) after the heap split was settled.

**Gate 1B** (builds/jka3ds-M5B1BAD.cia rebuilt from the final
tree; log scratch/m5b1diag/gate1b-ship-m4boot.log, 1,233 lines):
`Can't find map maps/no_such_map_xyz.bsp` (1067) → M4 MENU
REACHED (1079) → 2,611 frames alive → voluntary START exit →
EXIT clean (1229–1233). No EB-ERROR/FATAL.

## Final shipping configuration — how the heap split was settled

Three arena-carrying configurations were gated:

- **112 main / 32 linear:** both gates PASS, but **233**
  C3D_TexInitMipmap failures — linear 32 MiB starves academy5's
  texture set (span saturated; failures are per-texture
  degradations, not load deaths). Rejected: too degraded.
- **80 main / 64 linear:** Gate 1A **HUNG deterministically**
  (two consecutive runs): log frozen at texture 2211's
  staged-upload sequence (line 2,330), Azahar at 0% CPU — the
  guest blocked inside the upload interlock in that layout
  (hang log preserved: gate1a-ship-hang1-m4boot.log). The same
  texture uploads fine at 96/48. Rejected: does not pass.
- **96 main / 48 linear (SHIPPED):** both gates PASS (above).
  Residual defect, disclosed on the card: **100 texture inits
  fail** — measured live linear demand is ~60+ MiB (at 48 the
  span saturated at exactly 0x16ffff00 with ~14.5 MiB of unmet
  demand, mostly small textures; the heap was full, not
  fragmented). Within Azahar's 144 MiB total ceiling there is
  no split that both flows and fits; closing the gap needs the
  hardware grant (APPMEMALLOC 186,646,528 B — a 96/64-class
  build is a hardware-first experiment the emulator cannot
  gate) or a texture-policy change (mip-chain trimming /
  demand reduction in the GL layer). Both are next-rung
  decisions for the parent; this build does not hide the 100.

## Addendum (Dec 4, 2026, hardware): version-collision install refusal + standing rule
M5B1's first install attempt failed in FBI: the installed title was M4-6 at version 6.0.0 and M5B1 stamps 5.0.0, so AM treated the install as a downgrade of title 0x0004000004A4C200 and refused. Nate deleted the title and installed clean; data/saves unaffected (they live in sdmc:/jka/). STANDING RULE for the M5 line: version stamps ride the MAJOR field only (this makerom drops minor/micro), monotonically increasing, and must clear BOTH 5.0.0 (M5B1/M5CM0/M4-5) and 6.0.0 (M4-6). Next M5 build stamps 7.0.0 (raw 7168) or higher. Verify by TMD parse-back of the shipped CIA before delivery, every time.
