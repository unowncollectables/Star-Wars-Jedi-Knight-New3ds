# Round 2 · Task 3 — ioQuake3DS, code-level teardown

**Method note:** the clone at `../downloads/stream6/ioQuake3DS/` (and stream5's copy) was read **file by file with plain text viewing** this round — every claim below marked FIRST-HAND was read directly from the file named, this session. (Executing or grepping the tree is restricted; see task1 for the blocker.) Round 1's ch.02 read the same tree; where this file repeats it, the two passes agree — that agreement is itself a check.

## 1. Tree shape (FIRST-HAND — directory listings)

Standard ioquake3 layout (`code/{botlib,cgame,client,game,qcommon,renderercommon,renderergl1,server,sys,ui,zlib}`) plus one port directory: **`code/ctr/`** containing the entire 3DS platform layer:

| File | Role |
|---|---|
| `ctr_main.c` | `main()`, Sys_* implementation, memory sizing, boot sequence |
| `ctr_glimp.c` | GLimp over **picaGL** (`#include <GL/picaGL.h>`), incl. the SMP render-thread glue |
| `ctr_input.c` | HID input: buttons, Circle Pad, C-Stick, touch overlays |
| `ctr_snd.c` | NDSP sound backend (single channel dumb pipe) |
| `ctr_con.c` | console on bottom screen |
| `ctr_net.c` | networking (sockets via soc:U) |
| `ctr_heap.c` | heap helpers (`envGetHeapSize` consumer side) |
| `ctr_gamma.c`, `ctr/assets/` | gamma shim; embedded overlay assets (keyboard/touch bitmaps compiled in as `*_bin.h`) |

Plus `code/sys/sys_ctr.c` (platform hooks), `cia.rsf` / `cia_oa.rsf` (CIA descriptors for Quake 3 and OpenArena variants), `make_cia.sh` / `make_cia_oa.sh`, `Makefile` / `Makefile.oa`. **There is no picaGL source in the tree** — it is an external, separately installed library (see task2-picagl.md: `-lpicaGL` from `$(DEVKITPRO)/picaGL`, `revamp` branch required).

## 2. Renderer backend (FIRST-HAND — `code/ctr/ctr_glimp.c`, read in full)

- The renderer is **stock `renderergl1`** (the tree's `code/renderergl1/` is the upstream GL1 renderer, file-for-file the usual `tr_*.c` set) talking to picaGL through the standard Q3 `qgl.h` function-pointer table. The port's renderer work is therefore *zero renderer rewrites*: all 3DS-specific GL work lives in picaGL + the ~210-line `ctr_glimp.c`.
- `GLimp_Init`: one-time `pglInitEx(0x040000, 0x100000)`; then a hand-written `glConfig`: **400×240, 32-bit colour, 24-bit depth, 8-bit stencil, `stereoEnabled = qfalse`, `maxTextureSize = 256`, `textureCompression = TC_NONE`, `textureEnvAddAvailable = qtrue`**, fullscreen. Note the honesty of the config: it advertises exactly what the hardware/library does (256px texture cap is a real constraint JK must also respect or work around).
- `GLimp_EndFrame` = `pglSwapBuffersEx(true, false)` (vsync on).
- Gamma: `ctr_gamma.c` exists; `deviceSupportsGamma = qfalse`.

## 3. Threading (FIRST-HAND — SMP section of `ctr_glimp.c`, read in full)

- Stock ioquake3 SMP protocol, implemented in ~80 lines: `GLimp_SpawnRenderThread()` creates the thread with `threadCreate(wrapper, 0, STACK_SIZE, 0x18 /*priority*/, isN3DS ? 2 : 1 /*core*/, true)` — **core 2 on New 3DS**, stack **2 MB** (3 MB in the OpenArena build).
- **New-3DS-only:** on Old 3DS `GLimp_SpawnRenderThread` returns `qfalse` and rendering stays on the main thread.
- Synchronisation is a **rendezvous, not a completion wait**: `GLimp_WakeRenderer(data)` stores the command-buffer pointer, signals `renderCommandsEvent`, and waits on `renderActiveEvent` — the front end blocks only until the render thread has *picked up* the buffer. The completion event (`renderCompletedEvent`) and `GLimp_FrontEndSleep()`'s body are **commented out**; pacing falls out of vsync + double buffering. Simpler and racier than stock SDL ioq3 — copy it knowingly.
- Everything else (game, cgame, sound mix, net, FS) stays on the main core. No audio or streaming threads exist.

## 4. Input (FIRST-HAND — `code/ctr/ctr_input.c`, read in full)

- Per frame: `hidScanInput()`, `hidTouchRead()`, **`hidCstickRead()`** (libctru's IRRST-backed C-Stick read — the C-Stick is genuinely analogue here), `hidCircleRead()`.
- Fixed 14-entry button table: A/B/X/Y→`K_AUX1–4`, L/R→`K_AUX5/6`, ZL/ZR→`K_AUX7/8`, D-pad→arrows, Select→Escape, Start→Enter. Game actions bind to the AUX keys in config, Q3-style.
- Both sticks pass a shared radial rescale (deadzone 25, max 180). Circle Pad vs C-Stick roles (move vs look axes 0/1 vs 2/3) **swap with the stock `in_joystick` cvar**; in menus the Circle Pad emulates the mouse.
- Touch: bottom-screen bitmap overlays drawn into the bottom framebuffer — a touch-button strip (3 × 80px zones → `K_AUX9+`) and a full **QWERTY keyboard overlay** for console/chat; touch-drag emits relative mouse motion. No gyro anywhere in the file (no motion API calls — Round 1 verified the same).

## 5. Audio (FIRST-HAND — `code/ctr/ctr_snd.c`, read in full)

- Q3's stock software mixer (`snd_dma`/`snd_mix`) drains into **one NDSP channel (0)**: stereo PCM16 @ **22,050 Hz**, one looping wave buffer of 4,096 samples, `NDSP_INTERP_LINEAR`, buffer in linear memory, `SNDDMA_Submit()` = cache flush only. NDSP is a dumb pipe; all mixing is CPU, main core. This is the direct precedent for OpenJK's "keep Raven's mixer, replace the drain" design (Round 1 ch.01 §7 reached the same shape from the OpenJK side).

## 6. Data on SD (FIRST-HAND `ctr_main.c` + Round 1 ch.02 §5)

- `main()`: `osSetSpeedupEnable(true)`, `APT_CheckNew3DS`, `gfxInit(...)` (+`gfxSetWide(true)` on New 3DS — wide **mono**, see §8), memory sizing, then `mkdir(DEFAULT_BASEDIR)`, `Sys_SetBinaryPath/SetDefaultInstallPath(DEFAULT_BASEDIR)`, `Com_Init`, main loop on `aptMainLoop()`/`Com_Frame()`.
- `DEFAULT_BASEDIR` is compiled in as **`sdmc:/ioq3`** (Makefile define, per Round 1); the stock Q3 VFS reads the user's `.pk3`s from `baseq3/` (or `missionpack/`) inside it. Configs/saves/screenshots live under the same SD tree. The CIA ships **no RomFS data** — code-only, all data external: exactly Nate's patch-builder shape.
- **No dynamic module loading:** `Sys_LoadDll`/`Sys_LoadGameDll` print "not implemented" and return NULL — the build is effectively static/VM-only on device (game/cgame run as QVM or compiled-in; there is no .so loading on 3DS). For OpenJK this matters: SP's DLL-based `GetGameAPI`/`GetRefAPI` loading must become direct static calls (Round 1 ch.01 §6.2 prices that work).

## 7. Memory profile as shipped (FIRST-HAND — `cia.rsf`, read in full; `ctr_main.c`)

- RSF New-3DS section: **`SystemModeExt: 178MB`**, **`CpuSpeed: 804MHz`**, `EnableL2Cache: true`, **`CanAccessCore2: true`**; Old-3DS `SystemMode: 80MB`; stack `0x4000` in RSF with `__stacksize__ = 1536 * 1024` (1.5 MB) in code; `IdealProcessor: 0`, `AffinityMask: 1`, priority 16.
- Services include `ir:rst` (C-Stick), `nwm::UDS` + `soc:U` (local wireless + sockets — online MP works in this port), `dsp::DSP`, `csnd:SND`, `hid:USER`, `fs:USER` + `DirectSdmc`.
- Runtime sizing (`Sys_CalcMemSizes`, from `envGetHeapSize()`): heap >88 MB → **hunk 52 MB, zone 26 MB, sound 6 MB**; >50 MB → 50/24/4; else 26/10/4. Calibration for JK's Spike C: a complete Q3A runs its world in a 52 MB hunk on this hardware (Round 1 synthesis already used this; here it is from the source itself).

## 8. Wide mode (FIRST-HAND — `ctr_main.c`)

On New 3DS: `gfxInit(GSP_BGR8_OES, GSP_RGB565_OES, false); gfxSetWide(true);` — 800×240 framebuffer arrangement presenting the same 400×240 render at double horizontal density. `glConfig` still reports 400×240 with stereo disabled. **Wide mono ≠ stereo**; this port never renders a second eye (Round 1 ch.02 §3 — agreed, and the code above is the whole implementation).

## 9. Borrow list (concept vs code, with licence notes)

Licence frame (Round 1 ch.02 §6, VERIFIED there): ioQuake3DS is GPL-2.0 (ioquake3) with the game-logic portions under id's QIIIA source licence — "Mixed" per GameBrew. OpenJK is GPL-2.0. **Code borrowing into OpenJK is licence-compatible for the GPL parts**; the QIIIA-licence game code is *not* needed (JK has its own game code) — borrow only from the engine/platform side, and credit masterfeizz.

| Item | Borrow as | Licence note |
|---|---|---|
| `code/ctr/ctr_glimp.c` SMP glue (render thread on core 2, LightEvent rendezvous) | **Code** — adapt nearly as-is behind OpenJK's GLimp-equivalent seam | GPL-2.0 engine-side file (id/Q3 header, ioquake3 lineage) — compatible |
| `ctr_snd.c` NDSP dumb-pipe backend pattern | **Code/concept** — the shape maps 1:1 onto OpenJK's SDL-drain replacement | GPL-2.0; ~130 lines, trivially re-implementable if provenance is a concern |
| `ctr_input.c` button table + stick rescale + touch overlays | **Concept + partial code** — JK needs its own (larger) binding table; the rescale function and overlay approach transfer | GPL-2.0 |
| `ctr_main.c` boot/heap-sizing pattern (`Sys_CalcMemSizes` tiers) | **Concept** — JK's zone is observed, not set (no hunk in OpenJK SP), so the tiers don't copy; the *approach* (size from actual heap) does | — |
| `cia.rsf` (178MB profile, core-2 access, service list) | **Code** — a working, shipping RSF for this engine class; adjust title/IDs | Configuration, not creative code; the JK RSF starts here |
| Stock renderergl1 + picaGL combination | **Concept only for JK** — proves the GL-layer route; JK's renderer is rd-vanilla, not renderergl1, and picaGL itself is **unlicensed** (task2) | picaGL: all-rights-reserved by default — cannot ship without permission |
| Threaded-rendering *performance* | **Nothing to borrow** — no measurements exist anywhere (Round 1 ch.02 §4) | — |
| Gyro aim | **Absent** — no precedent in this port | — |
| Ghoul2 anything | **Absent** — Q3 has no Ghoul2; no help here (that's JAVITA's territory, task6) | — |

## 10. Bottom line for the port

ioQuake3DS's real gift to the JK project is a **complete, shipping platform layer for the same engine family on the exact target**: RSF, boot, heap discipline, NDSP drain, input incl. analogue C-Stick, core-2 render thread, SD data layout, two-CIA packaging. Its renderer path (stock GL1 + external picaGL) proves the GL-layer route is viable on hardware while simultaneously showing its legal weak point (task2). What it does *not* provide: any performance number, any stereo evidence, any Ghoul2 help, any gyro precedent.
