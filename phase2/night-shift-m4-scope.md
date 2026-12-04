# M4 Scope — From the M2/M3 Renderer Harness to the Real OpenJK Client

Night-shift lane M4, Dec 4, 2026. Question: what does it take to go from
`phase2/m2/` — a hand-driven harness that fills `refimport_t` itself and
drives unmodified rd-vanilla through `GetRefAPI → BeginRegistration →
LoadWorld → RenderScene` on academy5 with 3 Ghoul2 characters — to the
**real OpenJK SP client** (`openjk_sp`, JKA mode) booting on the same
clean-room GL layer (`phase2/gl-layer/`) far enough to run its own main
loop and show its own main menu?

Trees cited: OpenJK at
`~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK`
(paths below are relative to it, `code/` unless noted); harness at
`~/workspace/jedi-knight-3ds-port/phase2/m2/` (paths prefixed `m2/`).

**Headline:** the renderer seam — historically the hard part — is the
*least* of M4. The client reaches rd-vanilla through exactly the
`GetRefAPI` call the harness already performs. What M4 actually is:
**a `shared/sys` + `shared/sdl` replacement** (one new platform file
set), **three DLL seams converted to static-link dispatch**, **the real
`files.cpp` retargeted to SD instead of the harness's read-only pk3fs**,
and **sound + input backends**. Counted below: 23 platform seams total —
9 satisfied by existing work, 3 partially satisfied, **11 missing**.

---

## 1. The client's boot sequence and every platform seam it needs

### 1.1 `main()` → `Com_Init` → `CL_Init` → menu

```
shared/sys/sys_main.cpp:745   int main(argc, argv)
  Sys_PlatformInit(argc, argv)            [sys seam]
  CON_Init()                              [console seam]
  Sys_Milliseconds()  (time base)         [timer seam]
  Sys_SetBinaryPath / Sys_SetDefaultInstallPath(DEFAULT_BASEDIR)
  Com_Init(commandLine)                   code/qcommon/common.cpp:1080
  SDL version print (ifndef DEDICATED)    [SDL assumption, cosmetic]
  while (1) Com_Frame();                  common.cpp:1386
```

`Com_Init` (`common.cpp:1080–1210`), in order, with the seam each step
touches:

| Step | Call site | Seam |
|---|---|---|
| Zone memory init | `Com_InitZoneMemory()` :1086 | memory (z_memman) |
| Cvar/Cbuf init, command-line parse | :1088–1096 | none (pure) |
| `CL_InitKeyCommands()` | :1104 | input (key names) |
| `NET_Init()` | :1113 | **no-op**: `qcommon.h:134` is `static inline void NET_Init(void) {}` in the SP tree — networking costs nothing at boot |
| `FS_InitFilesystem()` | :1115 | **filesystem** (§1.2) |
| `Com_ExecuteCfg()` — reads `jasp.cfg`-class configs via FS | :1117 | filesystem (write path later: `Com_WriteConfiguration` per frame) |
| `Com_InitHunkMemory()` | :1125 | memory (hunk sizing under the 178 MB profile) |
| `SE_Init()` (StringEd, JKA mode) | :1180 | string tables via FS |
| `Sys_Init()` + `Sys_SetProcessorAffinity()` | :1183–1185 | **sys** (CPU detect; affinity is a no-op-shaped function upstream on unix) |
| `Netchan_Init(Com_Milliseconds() & 0xffff)` | :1187 | timers |
| `SV_Init()` | :1189 | server linked in-binary (cheap until a map loads) |
| `CL_Init()` | :1191 | §1.3 — pulls renderer, sound, UI |
| Default action if no `+commands`: **`Cbuf_AddText("cinematic openinglogos\n")`** if `com_bootlogo` (default 1) | :1199–1206 | **cinematics — the first trap** (§4) |
| `CL_StartHunkUsers()` (again) + `com_fullyInitialized = qtrue`, prints `--- Common Initialization Complete ---` | :1208–1210 | |

`Com_Frame` (`common.cpp:1386ff.`) per iteration: `Com_WriteConfiguration`
(config write-back via FS), timing via `Sys_Milliseconds`/`Sys_Sleep`
(the frame-cap wait loop, `Sys_Sleep(0)` busy-wait when `com_busyWait`
or <1 ms remains), `IN_Frame()` (input seam), `Com_EventLoop()` →
`Sys_GetEvent()` (`shared/sys/sys_event.cpp:150`-line file; upstream it
drains the SDL event queue filled by `shared/sdl/sdl_input.cpp`),
`Cbuf_Execute()`, `SV_Frame(msec)`, a second event loop, `CL_Frame(msec)`
(`code/client/cl_main.cpp:764`).

### 1.2 The menu is reached without any map, server game, or cgame

This is the fact that makes a small first milestone possible:

- `CL_Init` (`cl_main.cpp:1216`) ends with `CL_InitRef()` (:1320-ish in
  the call sequence; body at :1084) and `CL_StartHunkUsers()` — it does
  **not** load game or cgame modules.
- `CL_StartHunkUsers` (`cl_main.cpp:953`) starts, in order: renderer
  (`CL_InitRenderer` → `re.BeginRegistration` … the same calls the
  harness makes by hand), **sound** (`S_Init()`, :965), and **UI**
  (`CL_InitUI()`, :977). CGame starts only when `cls.state >
  CA_CONNECTED` — i.e. after a map connection exists.
- In `CL_Frame`, when `cls.state == CA_DISCONNECTED` and UI isn't
  already catching keys, the client itself calls
  `UI_SetActiveMenu("mainMenu", NULL)` (`cl_main.cpp:764+17`). The
  menu then renders every frame through `SCR_UpdateScreen` →
  `SCR_DrawScreenField` (`cl_scrn.cpp:414`) → `_UI_Refresh(cls.realtime)`
  (:463) → the UI module drawing via `re.DrawStretchPic` /
  `re.RenderScene` — all entry points rd-vanilla already exports and
  the harness already links.
- **UI is statically linked into the SP engine**, not a DLL:
  `code/CMakeLists.txt:302–316` (`SPEngineUIFiles`: `ui_main.cpp`,
  `ui_shared.cpp`, `ui_atoms.cpp`, `ui_saber.cpp`, `ui_connect.cpp`,
  `ui_syscalls.cpp`) is part of `SPEngineFiles`, and `CL_InitUI`
  (`cl_ui.cpp:204`) fills a `uiimport_t` with direct function pointers
  and calls `UI_Init(UI_API_VERSION, &uii, …)` at `cl_ui.cpp:312`.
  No loadlib seam for UI. (JK2-mode UI differences don't apply; JKA
  mode only for M4.)

### 1.3 `CL_InitRef` — the DLL seam that is already solved in shape

`CL_InitRef` (`cl_main.cpp:1084–1200`):

1. Builds `dllName = "%s_" ARCH_STRING DLL_EXT` from cvar `cl_renderer`
   (default `"rdsp-vanilla"`, :1093) and calls
   `Sys_LoadDll(dllName, qfalse)` (:1098), falling back to the default
   name once, else `Com_Error(ERR_FATAL, "Failed to load renderer")`.
2. `Sys_LoadFunction(rendererLib, "GetRefAPI")` (:1110).
3. Fills `refimport_t rit` field-by-field (`#define RIT(y)`, :1116ff.) —
   the **same 65-member struct** the harness fills in
   `m2/source/ri.cpp` (`M2_FillRefImport`, ri.cpp:640ff.), except the
   client's values are the real subsystems: `Malloc = CL_Malloc`,
   `Error = Com_Error`, `Printf = CL_RefPrintf`,
   `Milliseconds = Sys_Milliseconds2`, `FS_*` = real `files.cpp`,
   `CM_*` = real collision model, `SV_Trace`/`SV_PointContents` = real
   server, `GetG2VertSpaceServer` = the real `G2VertSpaceServer` heap
   (cl_main.cpp:1075; the harness returns NULL), `PD_*` = real
   persistence, `SE_GetString = String_GetStringValue` (the harness
   returns the reference string itself), `saved_game =
   &ojk::SavedGame::get_instance()` (the harness leaves this unset),
   and `WIN_*`/`GL_*` from the SDL window layer (below).
4. `ret = GetRefAPI(REF_API_VERSION, &rit)` (:1192); `re = *ret`.

So the client's renderer bring-up is *identical in shape* to
`m2/source/main.cpp:330–345` (`M2_FillRefImport` → `GetRefAPI` →
`BeginRegistration`). M4 replaces step 1–2 (dynamic load) with a direct
extern call — the harness is the proof of pattern.

### 1.4 The full seam inventory

**(a) sys / platform core** — `shared/sys/sys_public.h` declares the
surface (~40 functions, :90–157): `Sys_Init`, `Sys_Error`, `Sys_Quit`,
`Sys_Print`, `Sys_Milliseconds`/`Sys_Milliseconds2`, `Sys_Sleep`,
`Sys_GetEvent`, `Sys_LoadDll`/`Sys_LoadFunction`/`Sys_LoadSPGameDll`/
`Sys_LoadGameDll`/`Sys_UnloadDll` (+ `Sys_LibraryError`),
`Sys_GetClipboardData`, `Sys_GetCurrentUser`, `Sys_RandomBytes`,
`Sys_SendPacket`/`Sys_StringToAdr`/`Sys_IsLANAddress`/`Sys_ShowIP`,
`Sys_Mkdir`, `Sys_Cwd`, `Sys_SetDefaultInstallPath`/
`Sys_DefaultInstallPath`/`Sys_DefaultAppPath`/`Sys_DefaultHomePath`,
`Sys_Dirname`/`Sys_Basename`/`Sys_PathCmp`, `Sys_ListFiles`/
`Sys_FreeFileList`, `Sys_FileTime`, `Sys_LowPhysicalMemory`,
`Sys_SetProcessorAffinity`, `Sys_SnapVector`. Upstream implementations:
`sys_main.cpp` (824 lines, shared logic incl. `main` and the DLL
loader), `sys_unix.cpp` (644) / `sys_win32.cpp` (613), `sys_event.cpp`,
`con_log.cpp`/`con_passive.cpp`/`con_tty.cpp`. **None of this has a 3DS
implementation.** `q_platform.h` likewise has no arm-none-eabi branch
(`DLL_EXT` is `.dll`/`.dylib`/`.so` only, shared/qcommon/q_platform.h:
59–253) — the harness dodged this for renderer TUs only via the
force-included `m2/source/m2_prefix.h`.

**(b) Filesystem / basepath** — `FS_InitFilesystem`
(`code/qcommon/files.cpp:2886ff.`): `fs_basepath =
Sys_DefaultInstallPath()`, `fs_homepath = Sys_DefaultHomePath()`
(falling back to basepath), `FS_AddGameDirectory(basepath, "base")`,
then a directory scan (`Sys_ListFiles`, files.cpp:2314) and pk3 indexing
with the engine's own zip reader (minizip). Semantics the client relies
on that pk3fs does **not** have: loose files on disk override pk3
contents; multiple search paths (homepath before basepath for reads,
homepath for all writes); write modes (`FS_FOpenFileByMode`,
savegames, screenshots, `jasp.cfg` write-back every frame via
`Com_WriteConfiguration`); directory listing for menus (save/load
lists, `FS_GetFileList` for UI). Data root for M4:
`sdmc:/jka/base/` — the harness's `BASE_DIR` (`m2/source/main.cpp:164`)
with Nate's `assets0..3.pk3` (verified present in
`~/workspace/user-data/jka/base/`).

**(c) SDL assumptions** — exactly three SDL files are in the SP engine
build (`code/CMakeLists.txt:336–349`, `SPEngineSysFiles`):
`sdl_window.cpp` (window + GL context + the `WIN_*` refimport entries),
`sdl_input.cpp` (`IN_*` + event generation), `sdl_sound.cpp`
(`SNDDMA_*` backend). Plus `SDL_GetVersion` printed in `main`
(sys_main.cpp:~790) and SDL types leaking into `sdl_qgl.h`. There is no
SDL2 for this target in the project (the harness links only
`-ljkagl -lcitro3d -lctru -lpng -ljpeg -lz -lm`,
`m2/Makefile:32`). All three files are replaced, not ported.

**(d) Window/GL (the `WIN_*` quarter of refimport)** —
`sdl_window.cpp`: `WIN_Init` (:730; `SDL_CreateWindow` :574,
`SDL_GL_CreateContext` :608), `WIN_Present` (:145), `WIN_SetGamma`,
`WIN_Shutdown`, `WIN_GL_GetProcAddress` (:892),
`WIN_GL_ExtensionSupported` (:897).

**(e) Input** — `sdl_input.cpp`: `IN_Init(void *windowData)` (:610),
`IN_Frame` (:1153), `IN_ProcessEvents` (:816) pumping `SDL_PollEvent`
(:825) into `Sys_QueueEvent` (→ `Sys_GetEvent` → `Com_EventLoop` →
`CL` key handling via `cl_keys.cpp`), mouse motion/buttons, joystick
(:542). The client's key universe is Q3 keynums (`code/client/keys.h`,
`keycodes.h`); `CL_InitKeyCommands` (called from Com_Init) binds names
to them. The harness's entire input is `hidScanInput()` +
`KEY_START`-to-quit (`m2/source/main.cpp:430–431`) driving a scripted
camera — there is no event queue to reuse.

**(f) Sound** — two layers, both absent on target:
1. `SNDDMA_*` backend contract (`snd_local.h` / `snd_public.h`):
   upstream impl is SDL audio (`sdl_sound.cpp`: `SNDDMA_Init` :151,
   `SDL_OpenAudioDevice` :212, callback :51, `SNDDMA_Submit`,
   `SNDDMA_GetDMAPos`, `SNDDMA_BeginPainting`).
2. The mixer above it is in-engine (`snd_dma.cpp`, `snd_mix.cpp`,
   `snd_mem.cpp`, `snd_music.cpp`, `cl_mp3.cpp` + `code/mp3code/`) and
   portable C — **except** the OpenAL/EAX branch compiled into
   `snd_dma.cpp` (EAX types, `HINSTANCE`, GUIDs at :280–319), gated by
   `s_UseOpenAL` cvar (default 0, :238) and `USE_OPENAL` ifdef at
   `S_Init` (`snd_dma.cpp:446ff.`). `S_Init` is called from
   `CL_StartHunkUsers` (soundStarted) — so sound init is on the
   *menu* path, not just the map path. Setting `s_initsound 0` makes
   `S_Init` return early after cvar registration (snd_dma.cpp:475ff.)
   — the sanctioned stub for milestone 1.
   The NDSP backend (24 voices, plan §3.4) is the real replacement and
   is **Phase-1 scope in the full plan** — M4 milestone 1 does not
   need it, it needs `SNDDMA_*` silent or absent.

**(g) Timers** — `Sys_Milliseconds(bool baseTime)` is the engine's
clock for `Com_Frame` pacing, `com_frameTime`, netchan seeding, UI
`realtime`. The harness already proves the 3DS source:
`RiMilliseconds` = `osGetTime()` (`m2/source/ri.cpp:75`).

**(h) Threads** — upstream SP engine is effectively single-threaded
(no engine worker threads in the boot path). The threading seam is
*ours*: the Build 11 lesson (work-log, crash-analysis-build10.md) —
`R_LoadLightmaps` alone carries a 65,636-byte stack frame
(`tr_bsp.cpp`, `image[LIGHTMAP_SIZE*LIGHTMAP_SIZE*4]` local), the
load-path nested worst case is ≈425 KB, and the RSF `StackSize:
0x40000` demonstrably does **not** govern the main thread's usable
stack. The client's own load path (`FS` + `CM_LoadMap` + renderer
`LoadWorld` + game init) has the same class of frames. Therefore the
whole `Com_Init` + `Com_Frame` loop must run on the harness's worker
thread: `threadCreate(…, 1024*1024, …)` with the main thread pumping
`aptMainLoop()` and forwarding quit via `g_exitRequested`
(`m2/source/main.cpp:185–190, 602–672`). One new wrinkle vs the
harness: `Com_Frame`'s frame-cap wait calls `Sys_Sleep` in a loop —
`Sys_Sleep` on the worker thread must be a plain `svcSleepThread`
(never an apt pump; apt lives on the main thread), and exit latency is
bounded by one frame because `g_exitRequested` can only be polled
between `Com_Frame` iterations (§4).

**(i) Dynamic loading — three seams, all must become static dispatch**
1. Renderer: `Sys_LoadDll("rdsp-vanilla_" ARCH_STRING DLL_EXT)` →
   `GetRefAPI` (cl_main.cpp:1098–1112). Harness pattern applies.
2. Game: `SV_InitGameProgs` → `Sys_LoadSPGameDll("jagame",
   &GetGameAPI)` → `GetGameAPI(&import)` (`code/server/sv_game.cpp:
   1055–1062`). Needed only at first map load, **not** for the menu.
   (Plan §1.3 already decided: SP game logic compiles natively and
   links in — this seam is where that decision lands.)
3. CGame: `CL_InitCGameVM` → `Sys_LoadFunction(gameLibrary,
   "dllEntry")` + `"vmMain"` (`cl_cgame.cpp:61–85`), invoked from
   `CL_InitCGame` when a connection primes. Also map-path only.

**(j) Console** — `CON_Init()` before `Com_Init` (sys_main.cpp:749);
upstream console backends are tty/win32/passive + `con_log.cpp`.
On target the console is the SD log file + bottom-screen console —
the harness's `HLog` (`m2/source/harness_log.cpp`, flush-per-line to
`sdmc:/jka/buildNN.log`) is the seed of this.

**(k) Cinematics** — `CIN_PlayCinematic`/`CIN_RunCinematic`/
`CIN_UploadCinematic` are engine code (`cl_cin.cpp`, RoQ decoder,
portable C) fed to the renderer through refimport; the *client-side*
cost is that `Com_Init` auto-queues `cinematic openinglogos` (§1.1)
and `SCR_RunCinematic` runs from `CL_Frame`. RoQ decode itself is
1999-class CPU work (plan §6.1) — not a boot blocker if suppressed,
a real work item if honoured.

**(l) Saved games / persistence** — `ojk::SavedGame` singleton
(`code/qcommon/ojk_saved_game.*`) is handed to the renderer at
CL_InitRef and backs `SG_*` UI imports (cl_ui.cpp:256ff.);
`PD_Load`/`PD_Store` (persistence.cpp) back refimport. Menu path
touches these only lightly (save-list enumeration is a load-menu
action), but they must exist and be FS-backed, not stubs that lie.

**(m) Memory profile** — RSF `SystemModeExt: 178MB`, 804 MHz, L2 on,
core-2 access (`m2/jka-178.rsf`) carries over unchanged. What changes
is the *consumer*: harness peak was one BSP + renderer hunk; the
client adds qcommon hunk/zone for UI + client state now, and game +
cgame + sound cache later. `Com_InitHunkMemory` sizing becomes a
budget decision under the plan's §6.2 table (170 MB subtotal) instead
of the harness's unbounded tag-accounted `memalign` pool
(ri.cpp:88–145).

---

## 2. Satisfied vs missing — with evidence

### 2.1 Satisfied by the harness / GL layer (reuse as-is)

| # | Seam | Evidence |
|---|---|---|
| S1 | GL layer under rd-vanilla (all 102 `jkaGL*` entry points, citro3d backend, present-with-eye seam) | `gl-layer/include/jka_gl.h`, `jka_gl_platform.h` (`jkaGL_PlatformInit/Present/BeginFrame`); Builds 4–15 on hardware |
| S2 | `WIN_Init`/`WIN_Present`/`WIN_SetGamma`/`WIN_Shutdown` semantics for the layer (400×240, RGBA8, depth24/stencil8) | `m2/source/ri.cpp:569–595` (`RiWINInit` :569, log-only gamma :592, present bridging to `jkaGL_Platform*`) |
| S3 | `GL_GetProcAddress`/`GL_ExtensionSupported` capability story (multitexture + CVA real, NV/ARB-program dead) | `m2/source/ri.cpp:698–699`; M2 PATCH 01/03 history in work-log |
| S4 | `GetRefAPI` direct-call bring-up sequence (`BeginRegistration` → media registration → `LoadWorld` → `EndRegistration`) | `m2/source/main.cpp:330–385` — the same sequence `CL_InitRenderer` performs |
| S5 | Timers (`osGetTime` → ms) | `m2/source/ri.cpp:75` |
| S6 | Worker-thread host: 1 MiB stack, main-thread apt pump, exit forwarding, setjmp recovery from `ri.Error` | `m2/source/main.cpp:185–190, 602–672`; Build 11 verdict (work-log) |
| S7 | Load-bar stage hooks through the GL layer (`LoadScreen(pct, stage)` at real stage boundaries 16/24/32/40/48/88/94/100, `LOADSTAGE` log lines) | `m2/source/main.cpp:256–399` — M4 re-points these at Com_Init/CL_Init/LoadWorld stage boundaries (§3) |
| S8 | 178 MB RSF + CIA packaging + numbered-build/log conventions | `m2/jka-178.rsf`; Builds 7–15 |
| S9 | SD log infrastructure (flush-per-line, crash-surviving) | `m2/source/harness_log.cpp`; `LOG_PATH sdmc:/jka/build15.log` (main.cpp:162) |

### 2.2 Partially satisfied (pattern proven, client needs the real thing)

| # | Seam | Harness state | Gap |
|---|---|---|---|
| P1 | refimport FS over pk3s | `pk3fs` (ri.cpp:301ff., pk3fs.cpp): central-directory index over exactly `assets0..3.pk3`, later pak wins, read-only + a write escape to `sdmc:/jka/` (ri.cpp:366–433) | Client needs `files.cpp` semantics (§1.4b): loose files, homepath, write modes, listing, >4 paks, mod dirs. **Do not stretch pk3fs** — retarget `files.cpp`'s OS layer instead; pk3fs stays as the reference for zip indexing behaviour |
| P2 | Cvar/cmd stores | ri.cpp:149–298: a working but renderer-scoped store (single static 1024-char tokenize buffer, no Cbuf queue, no archive/latch/cheat flags semantics) | Client brings the real `cvar.cpp`/`cmd.cpp`/`common.cpp` Cbuf — these are portable and come for free with qcommon; the harness store is *not* reused, it is discarded. What carries over is only the preseed trick (`M2_PreseedCvar`, ri.cpp:227) → becomes `+set` args on the Com_Init command line |
| P3 | Memory (Malloc/Z_Free) | ri.cpp:88–145: tag-accounted `memalign` pool, unbounded | Client uses real zone/hunk (`z_memman_pc.cpp`, `Com_InitHunkMemory`) — portable code, but its size defaults were tuned for desktop RAM and must be re-budgeted to the 178 MB profile (§1.4m) |

### 2.3 Missing (no 3DS implementation exists anywhere in the tree)

| # | Seam | Upstream surface to replace/retarget |
|---|---|---|
| M1 | `main()` + `shared/sys` platform set (~40 `Sys_*` functions) | `shared/sys/sys_main.cpp:745`, `sys_public.h:90–157`, `sys_unix.cpp`/`sys_win32.cpp`, `sys_event.cpp`, `con_log.cpp`; plus a 3DS branch (or prefix-header equivalent) for `q_platform.h` (`ARCH_STRING`, `DLL_EXT`, endianness) |
| M2 | Static-link dispatch for the 3 DLL seams | renderer (cl_main.cpp:1098), game (sv_game.cpp:1058), cgame (cl_cgame.cpp:66–71) |
| M3 | Real filesystem OS layer under `files.cpp` | `Sys_ListFiles` (files.cpp:2314), `Sys_DefaultInstallPath`/`Sys_DefaultHomePath` (files.cpp:2886–2892), mkdir/filetime, loose-file + write support rooted at `sdmc:/jka/` |
| M4 | Input: `IN_*` + event queue → libctru HID | `shared/sdl/sdl_input.cpp` (1217 lines) replaced by a `sys_3ds_input.cpp`: hid (buttons → Q3 keynums), circle pad/C-stick (→ mouse-look deltas / `IN` axes), touch (→ mouse pos + button for menus), gyro deferred. Must feed `Sys_QueueEvent` so `Com_EventLoop` is untouched |
| M5 | Sound backend | `SNDDMA_*` contract (sdl_sound.cpp) → NDSP; milestone 1 may substitute a null `SNDDMA_*` + `s_initsound 0`. OpenAL/EAX block in `snd_dma.cpp:238–319` must be excised/ifdeffed out of the build (Windows types) |
| M6 | Console backend | `CON_Init` + `Sys_Print` → SD log + bottom-screen console (seed: harness_log) |
| M7 | UI bring-up on the real renderer | No code missing (UI is in-engine, §1.2) — what's missing is *proof*: fonts (`tr_font` via `re.RegisterFont`), `.menu` files from pk3 via real FS, and the UI's 640×480 virtual coordinate scaling against `glconfig 400×240`. Classified missing because nothing has ever drawn a UI frame on this stack |
| M8 | StringEd (`SE_Init`, `SE_GetString`) | Harness stub returns the reference unchanged (ri.cpp, `RiSEGetString`) — menus would render raw string references. Real `stringed_interface.cpp` + FS is required for readable menus |
| M9 | Saved-game + persistence backing | `ojk_saved_game` singleton + `PD_Load/PD_Store` over real FS (harness: PD stubs return false/NULL, ri.cpp `RiPDStore/RiPDLoad`; `saved_game` never set) |
| M10 | Networking syscalls | `Sys_SendPacket`/`Sys_StringToAdr`/etc. SP boot doesn't need them (`NET_Init` is a no-op, qcommon.h:134) but `net_chan.cpp` links against them — honest stubs (fail-closed) suffice for all of M4; real sockets (`soc:U` is already in the RSF service list) are a Phase-4 question |
| M11 | Cinematics decision | Suppress for milestone 1 (`+set com_bootlogo 0` — Com_Init's default action at common.cpp:1199–1206 is the only forced cinematic); real RoQ (`cl_cin.cpp`) is later scope |

**Count: 11 missing seams (M1–M11), 3 partial (P1–P3), 9 satisfied
(S1–S9) — 23 total.**

---

## 3. Staged build plan

Numbering continues the phase-2 series (next free build number at
writing time is 16; the M4 lane takes its number from the coordinator
at build time). All M4 builds: worker-thread host (S6), 178 MB RSF
(S8), log at `sdmc:/jka/buildNN.log`, load bar (S7) re-pointed per
stage. One static binary: engine + qcommon + client + server + UI +
rd-vanilla + Ghoul2 + GL layer, all linked — no DLLs exist on target.

### Stage M4-0 — port tree + compile bring-up (no hardware ask)

- New tree `phase2/m4/` beside `m2/`: Makefile modelled on
  `m2/Makefile` (same GL layer link, same prefix-header trick —
  `m2_prefix.h` generalised to the full tree: `OS_STRING "3ds"`,
  `ARCH_STRING "armv6k"`, `Q3_LITTLE_ENDIAN`).
- Source set: `code/CMakeLists.txt`'s `SPEngineFiles` **minus**
  `SPEngineSysFiles`' SDL trio and sys unix/win32 files, **minus**
  OpenAL/EAX translation units, **plus** new `platform3ds/` files
  (M1, M3, M4, M6). rd-vanilla enters with the harness's existing
  patches (M2 PATCH 01–04) unchanged.
- Exceptions decision made here, not discovered later (§4, R1):
  qcommon/client are built **with** exceptions (stock `Com_Error`
  throws `int`, common.cpp:326, caught in `Com_Init`/`Com_Frame`);
  renderer TUs keep the harness flags. The `ri.Error = Com_Error`
  throw crossing `-fno-exceptions` renderer frames is the known
  hazard — mitigation: in `CL_InitRef`'s 3DS variant, `rit.Error`
  points at a bridge that records the error and `longjmp`s to the
  worker thread's recovery point (the harness's existing RiError
  pattern, ri.cpp:56–71) for renderer-originated fatals, while
  engine-internal `Com_Error` keeps its native throw. This is the
  single most delicate joint in M4; it gets its own host-side test.
- Exit criteria: full link clean for ARM11; ELF contains
  `Com_Init`, `CL_InitUI`, `GetRefAPI`, `GetGameAPI` symbols.

### Stage M4-1 — FIRST BOOT ATTEMPT (the milestone)

**Definition of the milestone build.** One CIA whose entire job is:
*the real client boots itself to its own main menu and stays alive in
its own main loop.*

- Command line baked in (no config file, per Nate's no-config-swap
  rule): `+set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka
  +set com_bootlogo 0 +set s_initsound 0 +set r_picmip 1`.
  (`fs_basegame` default "" → game dir `base` → `sdmc:/jka/base`.)
- **What it must print** (log, in order — each line is a named seam
  falling):
  1. Build number line + `STACK worker entry … 1 MiB` (S6)
  2. `LOADSTAGE` lines at: 8% platform/FS, 24% `Com_Init` entered,
     40% FS census done (pk3 count + file count from the real
     `FS_InitFilesystem`), 56% `--- Common Initialization Complete ---`
     (the engine's own line, common.cpp:1210), 72% renderer init
     (real `CL_InitRef` output incl. the GL layer's CAPABILITY lines
     through `WIN_Init`), 88% `S_Init` early-return (sound stubbed),
     100% UI init complete / first menu frame presented.
  3. `M4 MENU REACHED state=CA_DISCONNECTED frames=<n> fps=<x>` —
     a harness-side watchdog line printed once the worker has run
     ≥300 `Com_Frame` iterations with `cls.state == CA_DISCONNECTED`
     and the UI catcher active.
  4. Clean `EXIT` on START (harness-polled) or HOME (apt), with the
     engine's own shutdown lines if `Com_Quit` path is taken.
- **What it must show:** top screen = the JKA main menu drawn by the
  game's own UI (background art + menu items from the retail pk3s,
  via rd-vanilla on the GL layer) — expected ugly: 640×480-virtual UI
  scaled to 400×240, fonts possibly coarse. Bottom screen = load bar
  during boot, then a small status console (last log lines + frame
  counter). A recognisable menu — even a mis-scaled one — is PASS;
  a black screen with a complete log is a *diagnosable* fail, not a
  pass.
- **Stubbed in this build (all named, all honest):** sound (null
  `SNDDMA_*`, `s_initsound 0`), cinematics (`com_bootlogo 0`; `CIN_*`
  engine code linked but never invoked), network syscalls
  (fail-closed stubs, M10), clipboard (empty string), game + cgame
  modules (linked, never loaded — no map is started), saves
  (FS-backed enumeration only; no save is written), input beyond
  START-to-quit + a minimal button→key mapping sufficient to move a
  menu highlight (D-pad → arrow keys, A → Enter) — full §3.2 control
  scheme is *not* in this build.
- **Subsystems in order:** (1) sys_3ds core (time, print, error,
  paths, listfiles) → (2) real FS over SD → (3) qcommon boot to
  `SV_Init` → (4) `CL_InitRef` static dispatch → renderer on GL layer
  → (5) UI init + menu frames. Each step is gated by its LOADSTAGE
  line; a hang names its own subsystem.
- **Nate's test (~2 min):** install, launch, watch the load bar walk,
  see the menu, move the highlight once with D-pad, press A on
  something harmless (e.g. Setup), START/HOME out. Return the log.

### Stage M4-2 — menu-complete

Real input (full menu navigation + console via touch keyboard or
key-bind), config write-back working (`jasp.cfg` persists cvars to
SD — proves the FS write path), `SE_GetString` real (readable menu
text verified against M4-1's output), save-list enumeration in the
Load menu, screenshot command working through `FS_WriteFile`.
Exit: every main-menu item opens its submenu and backs out cleanly.

### Stage M4-3 — first map from the real client

Static `jagame` (M2 seam 2) + static cgame (seam 3) come alive:
console/menu `map academy5` (the harness's proven map) runs the full
`SV_InitGame` → `CL_InitCGame` → renderer `LoadWorld` path inside the
real client, with load-bar stages re-pointed at
`RegisterMedia_LevelLoadBegin/End` + `CM_LoadMap` + game init.
Sound still null. Exit: academy5 playable-standing-in-world on the
real client at harness-comparable frame times (FRAMET counters
carried over), G2 characters present via the game's own NPC spawns —
the harness's hand-placed trio (g2chars.cpp) is retired here.

### Stage M4-4 — sound + cinematics decisions

NDSP `SNDDMA_*` backend (plan §3.4 voice model; this is where the
full plan's Phase-1 audio work item lands), RoQ verdict from the
plan §6.1 inventory (enable `cl_cin` + bootlogo, or keep cinematics
stubbed with the reason recorded). Exit: menu music + UI sounds
audible, `cinematic openinglogos` plays or is formally cut.

---

## 4. Top risks / divergences from the harness path

**R1 — Error-model collision (highest).** The harness's renderer runs
`-fno-exceptions` (`m2/Makefile:29`) and its `ri.Error` longjmps
(ri.cpp:62). The client's `Com_Error` *throws an int through C++ frames*
(common.cpp:326) and `Com_Init`/`Com_Frame` depend on catching it.
With `ri.Error = Com_Error`, a renderer `ERR_FATAL` would throw
*through* `-fno-exceptions` rd-vanilla frames — undefined, in practice
`terminate()` with no log. The M4-0 bridge (§3) is mandatory design,
not polish. Divergence: the harness never faced this because it owned
both sides of the seam.

**R2 — The harness's "FS" and the client's FS are different animals.**
pk3fs is a 203-line read-only index over 4 named paks (pk3fs.cpp:1–80);
`files.cpp` is ~3,000 lines implementing search paths, loose-file
override, pure checks, write modes and pak ordering by name. Any
temptation to "just extend pk3fs" produces a third, subtly wrong FS.
The divergence risk runs the other way too: `files.cpp` assumes a
case-sensitive-ish POSIX-ish FS with fast directory scans; SD/FAT via
libctru is neither — `FS_InitFilesystem`'s startup scan cost on the
real card is unmeasured (harness pk3 census was central-directory
only). Budget a LOADSTAGE line + timing for it in M4-1.

**R3 — Memory: the 178 MB profile is proven for a renderer, not a
client.** Harness peak = BSP + renderer allocations under an unbounded
tag pool. The client adds: qcommon hunk (desktop-tuned defaults),
client snapshot/entity state, UI assets, StringEd tables, and — from
M4-3 — game/cgame state + sound cache, all inside the plan §6.2
170 MB subtotal. First symptom would be a mid-menu or mid-load
`Z_Malloc` failure, i.e. an R1-path error. Mitigation: M4-1 logs hunk/
zone high-water marks per LOADSTAGE; re-budget before M4-3.

**R4 — Frame-loop ownership and pacing.** The harness owns its loop:
it polls HID, paces itself, presents via `WIN_Present`. The client
owns *its* loop: `Com_Frame` paces via `Sys_Milliseconds` +
`Sys_Sleep` (with a busy-wait tail), polls events itself, and the
renderer presents inside `SCR_UpdateScreen`. Two consequences:
(a) `com_maxfps` pacing + the GL layer's vsync present can double-pace
— set expectations: M4-1 measures menu fps before judging;
(b) HOME/quit latency is one `Com_Frame` plus the sleep loop — the
harness's per-frame `g_exitRequested` poll (main.cpp:428) becomes a
per-`Com_Frame` poll in the worker wrapper, and `Sys_Sleep` must
never block on anything the main thread owns.

**R5 — UI at 400×240 is unproven territory the harness never touched.**
The harness draws zero 2D UI: no fonts, no `DrawStretchPic` menus, no
`.menu` parsing. The UI module assumes a 640×480 virtual space scaled
by `glconfig` — rd-vanilla will report 400×240 (ri.cpp:573–574), so
scaling *should* engage, but menu art legibility, font atlas sizes
under `r_picmip 1`, and touch-target geometry are all first-contact
in M4-1. This is the most likely source of a "boots but looks wrong"
verdict — which is why M4-1's PASS bar is *recognisable menu*, not
*pretty menu*.

**R6 — Stack depth grows beyond the world-load path.** Build 11's
1 MiB worker stack was sized against a ≈425 KB worst nested chain in
the *renderer load path*. The client adds deeper chains on top
(`Com_Frame → CL_Frame → SCR → UI_Refresh → re.RenderScene`, and at
M4-3 `SV_Frame → game → ICARUS → Ghoul2`). 1 MiB is the starting
point, not a proven bound for the client; the harness's STACK
watermark lines (main.cpp:368, :609) carry over and must bracket
`Com_Init` and the first map load, not just `LoadWorld`.

**R7 — Symbol/global collisions in the monolith.** Harness links
renderer + harness only. The monolith links engine + game + cgame +
UI + renderer in one binary: upstream expects separate DLLs with
private globals (each module has its own `ui`/`cg`/`g` state, and
several modules define identically-named helpers). CMake's SP build
already co-links UI into the engine (so that pair is upstream-proven),
but game/cgame-as-DLL → static is our conversion; expect a tail of
link errors and, worse, a small number of *silent* wrong-global
bindings. Mitigation: M4-0 exit criteria include symbol audit of the
three module entry points.

**R8 — The bootlogo trap and other default-action surprises.**
`Com_Init` with no `+commands` queues `cinematic openinglogos`
(common.cpp:1199–1206) — with RoQ unproven, the *default* first frame
of the real client is a cinematic, not a menu. M4-1's baked command
line (§3) defuses it, but the general lesson stands: the client has
many default behaviours (config write-back, `vid_restart`,
`snd_restart` commands, archived cvars) that the harness never
triggered because it never ran the client's command buffer. Expect
one or two per stage; the log-first conventions (S9) are the defence.

**R9 — `Sys_LoadDll` name construction.** `CL_InitRef` builds the
renderer filename from `ARCH_STRING`/`DLL_EXT` (cl_main.cpp:1096) —
under the prefix-header port these become `"rdsp-vanilla_armv6k.so"`-
class strings that must be recognised and short-circuited by the
static dispatch, *including* the fallback-retry branch (:1098–1106)
which mutates the `cl_renderer` cvar. A naive stub that returns a
fake handle breaks the retry logic's assumptions; the dispatch must
return success exactly once, for both the primary and fallback names.

---

## Summary for the coordinator

- **Milestone (M4-1):** the real `openjk_sp` client, one static CIA,
  boots on the worker thread through its own `Com_Init`/`CL_Init` to
  its own main menu rendered by rd-vanilla on the GL layer, ≥300
  `Com_Frame` iterations alive, recognisable menu on the top screen,
  load bar walking 8→100% across named stages, clean exit — with
  sound, cinematics, network, game/cgame formally stubbed.
- **Seams: 23 total — 9 satisfied, 3 partial, 11 missing**
  (M1 sys platform set, M2 static-link dispatch ×3 DLLs, M3 real FS
  OS layer, M4 HID input/event queue, M5 sound backend, M6 console
  backend, M7 UI first-proof, M8 StringEd, M9 saved-game/persistence
  backing, M10 net syscall stubs, M11 cinematic suppression/RoQ).
- **First build's shape:** `phase2/m4/` tree; `SPEngineFiles` minus
  SDL/sys upstream files minus OpenAL/EAX, plus a new `platform3ds/`
  set; harness host (worker thread, RSF, logging, load bar) reused
  wholesale; baked command line
  `+set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka
  +set com_bootlogo 0 +set s_initsound 0 +set r_picmip 1`;
  the `ri.Error`→`Com_Error` exception bridge designed in M4-0 is
  the build's most delicate joint (R1).
