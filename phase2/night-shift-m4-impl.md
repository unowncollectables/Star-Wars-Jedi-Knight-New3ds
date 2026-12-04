# M4-1 Implementation — Real OpenJK Client Boot (night shift, Dec 4, 2026)

Lane: M4-1 implementation. Scope: `night-shift-m4-scope.md` §3 (M4-1
milestone). Error bridge: `night-shift-m4-errorbridge.md` (host-proven
design, implemented as designed). Tag: **M4BOOT**, title slot
UniqueId **0x4A4C0** (after JK16's 0x4A4BF). Log on target:
`sdmc:/jka/m4boot.log`.

## Tree (phase2/m4/)

- `source/` — host reused from the M2 harness: `main.cpp` (worker
  thread 1 MiB stack, apt pump, 178 MB profile check, GL layer up
  first), `harness_log.*` (flush-per-line SD log), `loadscreen.cpp`
  (the Build 15/16 LoadScreen incl. the F2 tex2d save/restore fix,
  re-pointed at client boot stages), `m4_prefix.h` (m2 prefix
  generalised).
- `platform3ds/` — the new platform file set:
  - `error_bridge.{h,cpp}` + `error_bridge_dispatch.cpp` — the R1
    bridge exactly per the design doc: `EB_RendererError` in the
    refimport Error slot (patched `cl_main.cpp`), record + log-first
    + longjmp to `EB_PAD_TRY()` pads inside `Com_Init`/`Com_Frame`
    try scopes (patched `common.cpp`), re-dispatch through the real
    `Com_Error` in an exceptions TU. `g_ebDispatching` cleared in
    both catch bodies (rule R6).
  - `sys_3ds.cpp` — M1 sys core (time via osGetTime, Sys_Error/
    Sys_Quit → logged recovery longjmp to the boot loop, paths
    rooted at sdmc:/jka), M3 FS OS layer (Sys_ListFiles over
    dirent/stat, Sys_Mkdir, Sys_FileTime), M6 console backend
    (CON_* → SD log + bottom console; Sys_Print with the LOADSTAGE
    engine-line watcher), M2 static dispatch (Sys_LoadDll accepts
    any *-vanilla name per R9; game/cgame = logged stubs returning
    NULL, map-path only), M10 net stubs (fail-closed, logged).
  - `sys_3ds_window.cpp` — WIN_* over the GL layer (harness ri.cpp
    semantics; WIN_Present owns the frame pairing: present, then
    open the next frame — with a second in-frame BeginFrame, the
    cadence fix from the Azahar present-freeze hunt below). Calls
    IN_Init from WIN_Init, as sdl_window.cpp did.
  - `sys_3ds_input.cpp` — M4: HID → Sys_QueEvent (D-pad = cursor
    keys, A = A_ENTER, B = A_ESCAPE, X/Y = space/tab, circle pad →
    SE_MOUSE, START → host exit). Touch = logged stub (M4-2).
  - `sys_3ds_sound.cpp` — M5 at M4-1 depth: null SNDDMA_* (Init
    returns qfalse, logged) + baked `s_initsound 0`. OpenAL/EAX
    needed NO excision: `USE_OPENAL` is MSVC-only in snd_local.h.
  - `sys_3ds_dispatch.cpp` — &GetRefAPI for the static dispatch.
  - `cl_probe.cpp` — cls.state + `Key_GetCatcher()` for the watchdog
    (cls has no keyCatchers member in this tree; the accessor in
    cl_keys.cpp is the honest probe).
  - `client_boot.cpp` — the boot loop replacing sys_main's main():
    recovery setjmp, STACK watermarks bracketing Com_Init, baked
    command line, Com_Frame loop, ≥300-frame menu watchdog.
  - `include/sys/sys_loadlib.h` — patched shadow of the upstream
    header (SDL_LoadFunction branch replaced by static dispatch;
    wins via include-path order).
- Engine sources: per-file symlinks to upstream SPEngineFiles
  (client/qcommon/server/ui/game-genericparser2/mp3code) + upstream
  portable shared/sys files (sys_event, con_log, snapvector) +
  shared qcommon C + safe/ + bundled minizip. Only two upstream
  files are vendored copies with patches: `code/qcommon/common.cpp`
  (EB pads) and `code/client/cl_main.cpp` (rit.Error = bridge).
  rd-vanilla/rd-common: the M2 vendored tree, unchanged.
- Flags: engine TUs WITH exceptions (stock Com_Error throws);
  rd-vanilla/rd-common + error_bridge.o with -fno-exceptions
  -fno-rtti (Makefile target-specific) — the R1 boundary.
- `generated/qcommon/q_version.h` — stand-in for the cmake file.

Baked command line: `+set fs_basepath sdmc:/jka +set fs_homepath
sdmc:/jka +set com_bootlogo 0 +set s_initsound 0 +set r_picmip 1`.

## Boot iterations (plain Azahar 2127.0.1, CIA-install route)

All runs in the isolated dir `phase2/scratch/azahar-m4/` (own display
:96, own `--out`) — runs 1–2 in the shared `scratch/azahar-run` dir
picked up spurious START presses from another lane's XTEST injector
on display :97 and exited early; that was test-rig cross-talk, not a
client bug. Evidence dirs under `scratch/azahar-m4/evidence-*`.

- **Run 1–2** — client boots: full Com_Init on the worker thread,
  LOADSTAGE 8→24→40 (FS_Startup watcher)→72 (renderer DLL dispatch:
  `Sys_LoadDll("rdsp-vanilla_armv6k.dll")` accepted per R9,
  `Sys_LoadFunction("GetRefAPI")` resolved)→88→`--- Common
  Initialization Complete ---`. Sound stays off per the baked
  `s_initsound 0` ("...Sound initialization skipped" path: the
  engine prints its own "not initializing" line). Exits were the
  cross-talk START presses above.
- **Run 3** (evidence-20261204-091612) — the milestone line lands:
  `M4 MENU REACHED state=CA_DISCONNECTED frames=300 fps=25.8
  keyCatchers=0x2`. The loop then ran to **13,300 frames** at a
  steady ~34 fps in CA_DISCONNECTED with KEYCATCH_UI held. Input
  proven end-to-end: log shows `IN: DPAD-DOWN down -> key 171`,
  `IN: A down -> key 10`, `IN: START pressed -> exit requested`,
  clean loop exit. One defect: the exit path then broke inside GL
  shutdown (`svcBreak`, PC=svcBreak LR=C3D_RenderTargetDelete) —
  a begun citro3d frame was still dangling when the host shut the
  layer down. Fixed in the host: `main.cpp` now presents once after
  `M4_RunClient` returns, closing the dangling frame before
  `jkaGL_PlatformShutdown()`; LoadScreen re-opens a frame after its
  own present for the same discipline.
- **Runs 4–5** — draw-activity instrumentation added to the 10 s
  report (layer submit counters): steady ~17 submits/frame, ~264
  verts/frame in the menu state — the backend IS drawing every
  frame. But the screenshots showed a frozen composite: the JKA
  logo RoQ frame (texture 2056, uploaded once via TexImage2D) plus
  the gold LoadScreen bar, never changing.
- **Runs 6–7** — transient then persistent LoadScreen probes drawn
  from the watchdog never appeared on screen, while their log lines
  did. Pixel measurement: the on-screen bar was always exactly the
  LAST LoadScreen stage presented (282 px = 88% in the build whose
  last stage was Com_Init's 88; 320 px = 100% when the watchdog's
  frame-300 stage drew). Conclusion forming: only LoadScreen
  presents ever reached Azahar's display.
- **Run 8–9** — in-loop LoadScreen drawing removed (stage 100
  log-only): display still froze at the Com_Init-era 88% composite.
  Layer frame counter added to the report: `layerFrames` advances
  1:1 with client frames (252/606/931 vs 246/600/925) — C3D_FrameEnd
  fires every frame; the transfers just never landed on the
  displayed framebuffer in Azahar.
- **Run 10** — ALL LoadScreen drawing disabled (log-only stages):
  top screen stayed black for the whole run while the guest ran
  perfectly (MENU REACHED, 3,044 frames, layerFrames 1:1) and the
  bottom-screen console stayed live. Decisive: renderer presents
  alone never display in Azahar; LoadScreen presents do. The one
  mechanical difference: LoadScreen calls BeginFrame *inside* an
  already-begun frame — a redundant `C3D_FrameDrawOn` + state
  re-emit mid-frame.
- **Run 11** — cadence fix: WIN_Present now issues a second
  `jkaGL_PlatformBeginFrame()` after opening the next frame,
  mirroring the LoadScreen interleave. That run's mid screenshot
  showed a live client-presented frame (logo, no load bar — the
  frame came from the renderer, not a LoadScreen). Exit via START
  at frame 167 was clean end-to-end: `M4 host: GL layer shutdown
  done` + `JKA3DS tag=M4BOOT EXIT clean` — the run-3 shutdown break
  is fixed and verified.
- **Run 12** — same build, 4,615 frames, MENU REACHED, clean START
  exit. Screenshot caveat discovered mid-run: five orphaned Azahar
  processes from earlier runs were stacked on display :96, so
  several runs' grabs may have caught a stale window. After
  killing the orphans, run 12's own late screenshots (console live,
  frame reports current) STILL showed the top screen holding the
  Com_Init-era composite (logo + 88% bar). Verdict on the Azahar
  display path: **non-deterministic** — run 11's grab showed live
  renderer frames, runs 3–9/12 stuck at the last LoadScreen
  composite, run 10 proved renderer presents alone never land.
  The cadence fix stays in (it is the only configuration that ever
  produced a live renderer frame, and it is bookkeeping-harmless),
  but the Azahar top-screen path is not a reliable oracle for this
  milestone. The guest-side evidence (logs) is identical in every
  run. Hardware — where the harness's identical present path
  already displayed correctly through Builds 4–16 — is the
  deciding check; the test card asks for exactly that. (Run 12's
  injected D-pad keys didn't land — window focus after the orphan
  cleanup; D-pad/A input remains proven by run 3's log.)
- **Run 13** — confirmation boot of the final shipped CIA (built
  by `phase2/build-m4-1.sh` from a clean tree): `--- Common
  Initialization Complete ---`, `M4 MENU REACHED
  state=CA_DISCONNECTED frames=300 fps=25.9 keyCatchers=0x2`,
  6,431 frames, START exit, `M4 host: GL layer shutdown done`,
  `JKA3DS tag=M4BOOT EXIT clean`. The deliverable artifact itself
  is verified end-to-end (evidence-20261204-105429).

### Visual state at delivery (honest)

- In Azahar, the top screen shows the main menu's background (the
  STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo frame) — usually as
  the frozen Com_Init-era composite described above, once (run 11)
  as a live renderer-presented frame. The frame is the RoQ
  cinematic's texture; because the GL layer's TexSubImage2D is a
  logged stub, the video stays on its first uploaded frame, and
  the frame appears **rotated 180°** (mirrored + upside down). The
  LoadScreen — drawn by the host through the same layer and
  present path — is upright, so the rotation lives in the
  renderer's 2D/cinematic texture path, not the present path. Not
  yet isolated; first M4-2 candidate.
- Menu item labels are not visibly rendered in the Azahar shots
  even though `ui/main.menu` loads (`UI menu load time = 9794
  milli seconds`, only warnings are precache-sound lookups with
  sound off) and the watchdog confirms KEYCATCH_UI with the client
  in CA_DISCONNECTED. Whether the labels draw rotated-in-place
  with the texture path or the UI paint is deferred behind the
  cinematic is open — second M4-2 candidate. Azahar runs at ~30%
  speed and its display path proved unreliable here, so
  on-hardware behaviour is the deciding check (test card asks for
  exactly this).

## Seam status (from scope §2; updated at delivery)

| Seam | Status at M4-1 delivery |
|---|---|
| M1 sys platform set | implemented (sys_3ds.cpp) |
| M2 static dispatch ×3 | renderer live; game/cgame logged stubs (map-path only, M4-3) |
| M3 real FS OS layer | implemented under unmodified files.cpp |
| M4 HID input | implemented at M4-1 depth (menu nav); touch stubbed-logged |
| M5 sound | null SNDDMA + s_initsound 0 (NDSP = M4-4) |
| M6 console | implemented (SD log + bottom console) |
| M7 UI first proof | watchdog-proven (CA_DISCONNECTED + KEYCATCH_UI, 13,300-frame run); Azahar top-screen path unreliable — hardware verdict pending via test card |
| M8 StringEd | real stringed_interface.cpp linked (not a stub) |
| M9 saved-game/persistence | real ojk_saved_game + persistence.cpp linked over real FS |
| M10 net syscalls | fail-closed logged stubs |
| M11 cinematics | suppressed via com_bootlogo 0; cl_cin linked, never invoked |
