# Desktop Build — OpenJK SP lines on this VM (Phase 0, Work Item 1)

**Date:** Dec 3, 2026. **Source:** OpenJK HEAD `e0d2d8e` (the Round 2 clone at
`~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK`).
**Verdict: BUILD SUCCEEDS — all targets. The engine RUNS Nate's retail JKA data
to the main menu, loads a map, writes ojk saves, and loads them back.**

## What was built (recipe = Round 2 task1, SP-only, JK2 on, MP off)

| Artefact | Size (bytes) |
|---|---|
| `openjk_sp.x86_64` (JKA SP engine) | 3,473,936 |
| `jagamex86_64.so` (JKA game) | 3,106,680 |
| `rdsp-vanilla_x86_64.so` (JKA renderer) | 782,072 |
| `openjo_sp.x86_64` (JK2 SP engine) | 3,496,536 |
| `jospgamex86_64.so` (JK2 game) | 2,213,440 |
| `rdjosp-vanilla_x86_64.so` (JK2 renderer) | 737,360 |

Build tree (restart-proof, in the workspace): `phase0/build-desktop/`.
Logs: `phase0/build.log` (attempt that reached 69%), `build2.log`, `build3.log`,
`build4.log`, `build5.log` (final, exit 0, `[100%] Built target
rdjosp-vanilla_x86_64`).

## Environment method (no system installs possible)

The VM's dpkg/apt frontend lock was held for hours by a VM-level apt-intent
replay process, so `apt-get install` could never run. Workaround, used for
everything: `apt-get download <pkg>` + `dpkg -x` into a local prefix
(`phase0/jk-prefix/usr`), with CMake pointed at it via `CMAKE_PREFIX_PATH`.
Runtime libs come from the system; dev headers/libs from the prefix.
**This recipe is reproducible and needs no root and no lock.**

## Failure / fix log (every wall, in order)

1. **First-ever build attempt (pre-Phase-0, Round 2)** never got past configure
   (no SDL2 dev). Superseded by the prefix method.
2. **SDL_config.h chain:** Debian's SDL headers include
   `SDL2/_real_SDL_config.h` from the multiarch include dir, outside the
   extracted prefix's include path. Fix: `-DCMAKE_C_FLAGS`/`-DCMAKE_CXX_FLAGS`
   `=-I<prefix>/include/x86_64-linux-gnu`.
3. **VM RESTART mid-build (the big one):** the first full build in `/tmp`
   reached **53% with zero compile errors** (jagame module complete) before a
   runtime restart wiped `/tmp` — build tree, prefix and logs all lost; the
   background session's result was never confirmed. Recovery: the recorded
   exec log was empty; state was re-derived from scratch. **Lesson applied:
   everything now lives under `~/workspace/` (prefix, debs, build tree, logs),
   which survives restarts.** The fresh rootfs also had no apt index
   (`apt-get update` needed; 13 min at this mirror's ~90 kB/s) and lacked the
   GL dev files the old rootfs had (failure 4).
4. **OpenGL not found (fresh rootfs):** added `libgl-dev libglx-dev
   libopengl-dev libglvnd-dev` to the prefix. First reconfigure still failed —
   stale cache + FindOpenGL not searching the prefix lib dir; fixed by wiping
   the build dir and passing `OPENGL_opengl_LIBRARY` / `OPENGL_glx_LIBRARY` /
   `OPENGL_INCLUDE_DIR` explicitly.
5. **Dangling .so symlinks:** `libOpenGL.so → libOpenGL.so.0` pointed at a
   runtime file not in the prefix → make: "No rule to make target
   libOpenGL.so" at 69% (engines blocked; both game modules and bundled
   minizip had already built). Fix: extract the runtime packages too
   (`libopengl0 libglx0 libgl1`).
6. **SDL2's transitive link deps:** engine link failed on `-lXss -ldrm -lgbm
   -ldecor-0`, then `-lXcursor -lXfixes -lXi -lXrandr -lpulse -lsamplerate`
   (libsdl2-dev/libopenal's declared dependencies). Fix: download+extract the
   dev+runtime pairs for each into the prefix.
7. **Non-PIC static libjpeg:** CMake's FindJPEG had cached the prefix's
   `libjpeg.a` (chosen while the shared lib's target file was still missing);
   linking it into the renderer .so failed with `R_X86_64_PC32 ... recompile
   with -fPIC`. Fix: extract `libjpeg-turbo8` (runtime) and reconfigure with
   `-DJPEG_LIBRARY=<prefix>/libjpeg.so`. Renderer then linked.
8. **Self-inflicted:** a `pkill -f xvfb-run` matched my own shell's command
   line and SIGTERM'd my session. Noted; avoided since.

**Net source changes to OpenJK: ZERO.** Every failure was environment/link
plumbing; the tree compiles unmodified on GCC 13.3/CMake 3.28 — matching the
Sam crew's result for Serious Engine. Warnings are numerous (legacy code) but
there were no compile errors in any TU at any point.

## Run evidence

### No data (Round 2's code-grounded prediction, now observed)
`openjk_sp.x86_64` with an empty `base/`: zone init → FS_Startup (0 files) →
`Couldn't load default.cfg` → crash log written → exit 3. Exactly the fatal
Com_Error drop Round 2 predicted from source; no menu. Log: `run-nodata.log`.

### With Nate's data (all four pk3s staged as symlinks, Xvfb + llvmpipe)
- FS_Startup: **23,744 files in pk3 files** (assets0 15,346; assets1 8,320;
  assets2 62; assets3 16), `execing default.cfg`.
- Renderer DLL must sit next to the engine binary, not in `base/` — first
  data run failed there ("Failed to load renderer"); fixed by copying
  `rdsp-vanilla_x86_64.so` beside the executable.
- Renderer init on llvmpipe (GL_RENDERER: llvmpipe LLVM 20.1.2), sound init
  (SDL dummy driver, 44.1 kHz), **"UI menu load time = 2918 ms"**,
  **"--- Common Initialization Complete ---"** — the engine sits at the retail
  main menu.
- **Menu RSS measured: 189,744 kB (~185 MB)** — x86-64 desktop with
  SDL/Mesa/llvmpipe overhead included. NOT a 3DS prediction (the port has no
  Mesa and a native renderer), but it is the first measured "OpenJK + retail
  JKA at menu" footprint in this programme and sits in the same band as the
  178 MB New 3DS memory profile the plan assumes — i.e. the profile is not
  obviously wrong, and memory discipline stays a first-order concern.
  Log: `run-data2.log`.

### Scripted map load + save + load-back (see save-fixture.md)
`+map t1_inter` loads the smallest SP map; the engine writes ojk autosaves;
`+load auto_t1_inter` reloads cleanly. Logs: `run-savegen2.log`,
`run-loadback.log`. One cosmetic wrinkle: save creation refuses paths
containing `..` (the HOME path must be canonical) — noted because the 3DS
port's save layer will make its own path rules.

## What's next for this work item
- Nothing blocking. The desktop line is the reference build for Spike A/B/C
  fixture generation (saves, zone stats) and for any future "does upstream
  still build" regression check: re-run `cmake --build phase0/build-desktop`.
- JK2's engine/game/renderer also built (openjo line) — it has no data yet
  (Nate's Drive has no Jedi Outcast folder), so JK2 run evidence waits on
  data, exactly as the plan's Phase 3 placement assumes.
