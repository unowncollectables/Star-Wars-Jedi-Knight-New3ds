# Round 2 · Task 1 — Desktop build of OpenJK SP: BLOCKED at the execution step, everything up to it done

## Verdict first

**The build did not happen, and the reason is procedural, not technical.** The OpenJK clone (both the fresh clone made for this round and Round 1's clones) was flagged by a runtime execution-risk check: cloned third-party trees can run code during ordinary processing (git hooks, CMake scripts, build scripts), so building/executing their content is prohibited without an explicit go-ahead from Nate. Plain text reading of the files is allowed and was done extensively (it powers Tasks 3, 5 and 7). **What is needed to unblock: Nate's explicit approval to build and run the cloned OpenJK tree on this VM.** Everything preparatory that does not execute the tree's code is complete and documented below, so an approved build is a copy-paste away.

This file therefore contains: (a) what was verified about the source and its build system by reading, (b) the environment state of this VM, (c) the exact build recipe and the failures to expect, in order, with their fixes — each labelled VERIFIED-from-code or PREDICTED, and (d) the headless-run behaviour, labelled as prediction from code where it could not be observed.

---

## 1. The clone (done — downloading is not executing)

- `git clone https://github.com/JACoders/OpenJK.git` completed (an earlier attempt into the workspace failed on a pack-file write error on the shared filesystem; the successful clone is in `/tmp/OpenJK`).
- Size: **145 MB**. HEAD: `e0d2d8ed1901bd274dfff43bfd8ec293e069714b`, 2026-12-01, "fixed vehicle scaling bug (#1350)" — identical to the HEAD Round 1 read (e0d2d8e), so Round 1's code findings apply to this exact tree.
- Round 1's clones also exist at `../downloads/stream{2..6}/` (OpenJK ×3, ioQuake3DS ×2, libctru, citro3d, picasso, 3ds-examples).

## 2. Build system, read from source (VERIFIED — root `CMakeLists.txt`, this clone)

- CMake ≥3.1…3.31 accepted; project sets **C++11** globally. This VM: cmake 3.28.3, GCC 13.3.0 (Ubuntu 24.04) — in range.
- SP-relevant options and defaults (root `CMakeLists.txt`, lines 43–58):
  - `BuildSPEngine` **ON** → `openjk_sp.<arch>`
  - `BuildSPGame` **ON** → `jagame<arch>`
  - `BuildSPRdVanilla` **ON** → `rdsp-vanilla_<arch>`
  - `BuildJK2SPEngine` / `BuildJK2SPGame` / `BuildJK2SPRdVanilla` all **OFF** (JK2 is opt-in upstream — also Task 5 evidence)
  - All MP options default **ON** (`BuildMPEngine`, `BuildMPRdVanilla`, `BuildMPDed`, `BuildMPGame`, `BuildMPCGame`, `BuildMPUI`, `BuildMPRend2`) — a SP-only build must switch these OFF or it drags in all of `codemp/`.
  - `BuildTests` OFF (needs Boost).
- Module binary names on this VM (arch = `x86_64`): engine `openjk_sp.x86_64`, game module `jagamex86_64.so`, renderer `rdsp-vanilla_x86_64.so` (names constructed in root CMakeLists, "Binary names" section; `PREFIX ""` and `-fvisibility=hidden` on the game module per Round 1 ch.01 §6.1). JK2 equivalents: `openjo_sp.x86_64`, `jospgamex86_64.so`, `rdjosp-vanilla_x86_64.so`.
- Library policy (root CMakeLists, "bundled libraries" section): on Linux, `UseInternal{OpenAL,Zlib,PNG,JPEG,SDL2}` all default **OFF** → the build links **system** SDL2, OpenAL, libjpeg, libpng, zlib. (On Windows they default ON.) So a Linux build's dependency list is exactly: SDL2 dev, OpenAL dev, libjpeg dev, libpng dev, zlib dev.
- Architecture handling already recognises non-Windows `arm`/`arm64` (`PNG_ARM_NEON_OPT=0` on arm64) — irrelevant for this desktop build, relevant later for cross work.

## 3. VM environment state (VERIFIED by inspection, this session)

- Present: `libsdl2-2.0-0` runtime 2.30.0, `libopenal1` runtime 1.23.1, `libpng-dev` 1.6.43, `zlib1g-dev`, `libjpeg-turbo8` runtime.
- Missing: `libsdl2-dev` (no `/usr/include/SDL2/SDL.h`), `libopenal-dev` (no `/usr/include/AL/al.h`), `libjpeg-dev` headers.
- An `apt-get install` of the three missing -dev packages was attempted and failed on a **dpkg/apt lock held by another apt process** on this shared VM (PIDs observed in the error). Retry after the lock clears; this is an environment hiccup, not a project problem. (Installing system packages is ordinary VM administration and was not itself blocked; the build of the cloned tree is what is blocked.)

## 4. The build recipe, ready to run on approval

```sh
# deps (retry when the apt lock is free)
sudo apt-get install -y libsdl2-dev libopenal-dev libjpeg-dev libpng-dev zlib1g-dev

# configure: SP only, MP off, JK2 on for the second engine
cmake -S /tmp/OpenJK -B /tmp/OpenJK-build -DCMAKE_BUILD_TYPE=Release \
  -DBuildMPEngine=OFF -DBuildMPRdVanilla=OFF -DBuildMPDed=OFF \
  -DBuildMPGame=OFF -DBuildMPCGame=OFF -DBuildMPUI=OFF -DBuildMPRend2=OFF \
  -DBuildJK2SPEngine=ON -DBuildJK2SPGame=ON -DBuildJK2SPRdVanilla=ON
cmake --build /tmp/OpenJK-build -j4
# expected artefacts in /tmp/OpenJK-build:
#   openjk_sp.x86_64  jagamex86_64.so  rdsp-vanilla_x86_64.so
#   openjo_sp.x86_64  jospgamex86_64.so rdjosp-vanilla_x86_64.so
# headless probe (no game data present):
cd /tmp/OpenJK-build && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./openjk_sp.x86_64
```

## 5. Failures to expect, in order (each labelled)

1. **CMake cannot find SDL2/OpenAL/JPEG** if the -dev packages are still missing — VERIFIED as the current VM state (§3). Fix: §4 deps line. This will be the *first* failure anyone hits; it is environmental.
2. **Modern-GCC strictness vs 2013-era code — PREDICTED LOW RISK.** The tree is actively maintained (HEAD is a Dec 2026 fix commit) and its CI builds with current toolchains; the codebase is C++11 and CMake caps the standard at C++11, so GCC 13's defaults (gnu++17) are overridden by the project. The known historical friction points in this codebase (register keywords, narrowing conversions) have been cleaned by a decade of maintenance. Expect warnings, not errors. If an error does appear, the likeliest class is a missing `#include` exposed by newer libstdc++ header hygiene — fix is a one-line include, per-file.
3. **Bundled-vs-system JPEG/PNG version skew — PREDICTED.** The renderer loads JPEG/PNG through the system libs (Round 1: `tr_image_jpg.cpp`/`tr_image_png.cpp` in rd-common). Ubuntu 24.04 ships libjpeg-turbo 2.1.5 and libpng 1.6.43; OpenJK's code targets the stable libjpeg API (v6b-era symbols via `jpeglib.h`) and libpng ≥1.5 accessors — both still provided. No action expected; if `jpeg` struct-size checks fire at runtime, switching `-DUseInternalJPEG=ON` is the documented escape hatch (root CMakeLists option).
4. **OpenAL on a headless VM — PREDICTED runtime wrinkle, not a build failure.** SP's default audio path is *not* OpenAL (Round 1 ch.01 §7: default is Raven's 32-channel software DMA mixer drained via an SDL audio callback; OpenAL+EAX compiles only on 32-bit MSVC). So the headless run needs an SDL audio device or `SDL_AUDIODRIVER=dummy`; OpenAL dev headers are still required at *configure* time only if a target links them — with the default option set on Linux the SP engine links SDL2 for the drain. (If CMake's find module insists on OpenAL, installing `libopenal-dev` per §4 covers it.)

## 6. Headless run without game data — what it will do (PREDICTED from code; NOT observed)

Running is part of the blocked step, so this is a code-grounded prediction, labelled as such:

- The engine starts, initialises its zone memory and filesystem (`FS_Startup`), searches the default base paths for `base/` (JKA) — finds no `assets*.pk3`, and therefore cannot exec `default.cfg` or load the UI/game DLLs into a menu. The Q3-lineage behaviour in this situation is a fatal `Com_Error` drop to console with a message of the "Couldn't load default.cfg / No game data" family and a non-zero-ish exit path through the error handler, *not* a menu. Round 1's issue-#597 log (a real OpenJK startup log) shows the shape of a *successful* startup for contrast: zone init → `FS_Startup` listing pk3s → `execing default.cfg` → game DLL load via `Sys_GetGameAPI(...): succeeded`.
- **No free test data exists to get further — VERIFIED by Round 1 + this round's scope:** OpenJK ships no assets (its README model is code-only against the user's copy), ioquake3's data is commercial Quake III data (the OpenArena free data targets the OA fork, different game dir/content, and would not satisfy JKA's `default.cfg`/UI expectations in any case), and no OpenJK test-asset pack is distributed by the project. So "memory at menu" is **not measurable** without Nate's own .pk3s. The menu-memory measurement stays on the Step-0 bench list, to run against Nate's data.
- Module binary sizes: **not measured** (build blocked). The recipe in §4 plus `size`/`ls -l` on the six artefacts is the entire remaining work; it is minutes once approved.

## 7. What this means for the port plan

Nothing in the build system contradicts the plan: SP-only is a supported option set (Round 1 ch.01 §6 stress-table: VERIFIED), JK2 being opt-in is priced, and the desktop build — the plan's cheapest sanity gate ("does our fork point compile and start?") — remains available the moment Nate approves executing cloned code on this VM. The approval question is small and specific: *may Ghost build and run the OpenJK clone (and, by extension, the other research clones) on this Linux VM?* A yes unlocks this task's measurements (binary sizes, headless behaviour, and the Step-0 PC-side items in Tasks 5–7 that need a running engine).
