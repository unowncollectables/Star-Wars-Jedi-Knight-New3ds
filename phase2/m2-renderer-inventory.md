# M2 Renderer Inventory — rd-vanilla BSP World Rendering

Research lane for the Jedi Knight (JKA SP, `JK2_MODE` off) New 3DS port, milestone M2.
Source tree audited: `~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK`
(`code/rd-vanilla/`, `code/rd-common/`, `code/qcommon/`, `lib/`).
Clean-room GL layer: `~/workspace/jedi-knight-3ds-port/phase2/gl-layer/`.
All citations are `file:line` in the OpenJK tree unless prefixed `gl-layer/`.
Nothing was built for this inventory; all findings are grep/read evidence.
Date: 2026-12-03.

---

## 1. The renderer API seam — `GetRefAPI` / `refimport_t` / `refexport_t`

### 1.1 Where it lives

| Piece | Location |
|---|---|
| `refimport_t` + `refexport_t` definitions | `code/rd-common/tr_public.h:35–130` (import), `:137–end` (export) |
| `REF_API_VERSION` | `code/rd-common/tr_public.h:33` — value **18** |
| `GetRefAPI_t` typedef | `code/rd-common/tr_public.h:384` — `refexport_t* (QDECL *)(int apiVersion, refimport_t *rimp)` |
| `extern refimport_t ri;` | `code/rd-common/tr_public.h:132` (the global every renderer file calls through) |
| **`GetRefAPI` implementation** | **`code/rd-vanilla/tr_init.cpp:1979`** — `extern "C" Q_EXPORT refexport_t* QDECL GetRefAPI(int apiVersion, refimport_t *refimp)` |

`GetRefAPI` body (`tr_init.cpp:1979–1989ff.`): copies the import struct by value
(`ri = *refimp;` at :1982), zeroes a static `refexport_t re`, returns `NULL` if
`apiVersion != REF_API_VERSION (18)`, then fills `re` via `#define REX(x) re.x = RE_##x`
plus hand assignments (`re.LoadWorld = RE_LoadWorldMap`, `re.DrawStretchPic = RE_StretchPic`, …).
It is the **only** symbol exported at linker level (comment at `tr_public.h:381–383`).

Note the header drag: `tr_public.h:28–31` includes `tr_types.h`, `../qcommon/qcommon.h`,
**`../ghoul2/G2.h`** and **`../ghoul2/ghoul2_gore.h`** — so merely including the seam
header pulls the Ghoul2 type universe (`CGhoul2Info`, `mdxaBone_t`, `CMiniHeap`, …)
into every translation unit. This matters for §5.

### 1.2 FULL `refimport_t` field list

**65 members total: 64 function pointers + 1 data pointer** (`saved_game`).
Grouped, with `tr_public.h` line numbers:

**Logging / error / time (3)**
- `Printf` (:36) — `(int printLevel, const char *fmt, ...)`
- `Error` (:37) — `(int errorLevel, const char *fmt, ...)` NORETURN
- `Milliseconds` (:40) — `(void) -> int` (profiling only, per comment :39)

**Memory — zone / hunk (5)**
- `Hunk_ClearToMark` (:42)
- `Malloc` (:43) — `(int iSize, memtag_t eTag, qboolean zeroIt, int iAlign) -> void*`
- `Z_Free` (:44), `Z_MemSize` (:45), `Z_MorphMallocTag` (:46)

> There is **no** `Hunk_Alloc` in the import table. The renderer wraps `ri.Malloc`
> itself: `R_Hunk_Alloc` / `R_Malloc` / `R_Free` live in `code/rd-vanilla/tr_subs.cpp`
> (which calls `ri.Malloc`, `ri.Z_Free`, `ri.Z_MemSize`, `ri.Z_MorphMallocTag`,
> `ri.Hunk_ClearToMark`). The only `ri.Hunk_MemoryRemaining` reference in the tree is
> inside a commented-out block (`tr_subs.cpp:75–76`) — not a real field.

**Cmd / Cvar (14)**
- Cmd: `Cmd_ExecuteString` (:49), `Cmd_Argc` (:50), `Cmd_Argv` (:51),
  `Cmd_ArgsBuffer` (:52), `Cmd_AddCommand` (:53), `Cmd_RemoveCommand` (:54)
- Cvar: `Cvar_Set` (:55), `Cvar_Get` (:56), `Cvar_SetValue` (:57),
  `Cvar_CheckRange` (:58), `Cvar_VariableStringBuffer` (:59), `Cvar_VariableString` (:60),
  `Cvar_VariableValue` (:61), `Cvar_VariableIntegerValue` (:62)

**Filesystem (13)**
- `FS_FreeFile` (:69), `FS_FreeFileList` (:70), `FS_Read` (:71), `FS_ReadFile` (:72),
  `FS_FCloseFile` (:73), `FS_FOpenFileRead` (:74), `FS_FOpenFileWrite` (:75),
  `FS_FOpenFileByMode` (:76), `FS_FileExists` (:77), `FS_FileIsInPAK` (:78),
  `FS_ListFiles` (:79), `FS_Write` (:80), `FS_WriteFile` (:81)

**CM — collision model (4 + 1 SP-only below)**
- `CM_DrawDebugSurface` (:83), `CM_CullWorldBox` (:84), `CM_ClusterPVS` (:85),
  `CM_PointContents` (:86)

**Sound / cinematic glue (5)**
- `S_RestartMusic` (:87), `SND_RegisterAudio_LevelLoadEnd` (:88),
  `CIN_RunCinematic` (:90), `CIN_PlayCinematic` (:91), `CIN_UploadCinematic` (:93)

**Window / GLimp-adjacent (6)**
- `WIN_Init` (:96) — `(const windowDesc_t*, glconfig_t*) -> window_t`
- `WIN_SetGamma` (:97), `WIN_Present` (:98), `WIN_Shutdown` (:99)
- `GL_GetProcAddress` (:102) — `(const char*) -> void*`
- `GL_ExtensionSupported` (:103) — `(const char*) -> qboolean`

**Ghoul2 host service (1)**
- `GetG2VertSpaceServer` (:105) — `(void) -> CMiniHeap*`

**Persistent data store (2)**
- `PD_Store` (:108), `PD_Load` (:109)

**Misc / SP-only tail — after the `// ============= NOT IN MP BEYOND THIS POINT` marker (:111) (9 fp + 1 data)**
- `SV_Trace` (:112), `SV_PointContents` (:118), `CM_DeleteCachedMap` (:120, "NOT IN MP"),
  `CL_IsRunningInGameCinematic` (:122)
- Cached-map quartet: `gpvCachedMapDiskImage` (:124), `gsCachedMapDiskImage` (:125),
  `gbUsingCachedMapDataRightNow` (:126), `gbAlreadyDoingLoad` (:127)
- `com_frameTime` (:128)
- **`saved_game`** (:116) — data member, `ojk::ISavedGame*`, not a function pointer

**Other misc (2, in the main body)**
- `LowPhysicalMemory` (:65), `SE_GetString` (:66) — string-table lookup

### 1.3 What the world path actually calls

Grep of `ri.<field>` call sites. (Careful: naive `ri\.` greps also match the tail of
`tr.ori.` / `backEnd.ori.` — e.g. `ri.axis`, `ri.origin`, `ri.viewOrigin`,
`ri.modelMatrix` are **false positives**, not refimport fields.)

**`tr_bsp.cpp`** (the `LoadWorld` implementation, `RE_LoadWorldMap` at :1461,
`RE_LoadWorldMap_Actual` at :1331):
`Printf` ×5, `Error` ×1, `FS_ReadFile` ×1 (:1388), `FS_FreeFile` ×1 (:1454),
and the cached-map trio — `gpvCachedMapDiskImage` ×3 (:1361, :1367, :1441),
`gsCachedMapDiskImage` ×1 (:1363), `gbUsingCachedMapDataRightNow` ×2 (:1463, :1467,
dereferenced and *written*: `*(ri.gbUsingCachedMapDataRightNow()) = qtrue/qfalse`).
So the cached-map pointers cannot be stubbed to return NULL/a dummy that is never
dereferenced — the harness must return a pointer to a real writable `qboolean`
(and `gpvCachedMapDiskImage()` returning NULL is the safe "no cache" answer, since
every use is guarded by a NULL check first).

**`tr_world.cpp`** (BSP traversal / PVS): only 2 real fields —
`CM_ClusterPVS` ×1 (:693, `vis = ri.CM_ClusterPVS(leaf->cluster)`) and `Printf` ×1 (:738).
**This is the single hard CM dependency of static-world rendering**: the harness must
supply PVS data for the loaded BSP (the data itself normally comes from
`RE_SetWorldVisData`, fed by the host's CM load of the same .bsp).

**`tr_shader.cpp`**: `Printf` ×145 (mostly shader-parse warnings), `Error` ×2,
`FS_ReadFile` ×1, `FS_ListFiles` ×1, `FS_FreeFileList` ×1, `FS_FreeFile` ×1,
`Cmd_Argc` ×1 (shader-list console command), `CIN_PlayCinematic` ×1 (RoQ shader stages).

**`tr_image.cpp`**: `Printf` ×39, `Cvar_Set` ×3, `Cvar_SetValue` ×1,
`WIN_SetGamma` ×1 (gamma ramp upload in `R_SetColorMappings`).

**RenderScene chain** (`tr_scene.cpp` + `tr_main.cpp` + `tr_backend.cpp` + `tr_cmds.cpp`,
after removing the `ori.` false positives): `Printf` ×16, `Milliseconds` ×7,
`Cvar_Set` ×2, `WIN_Present` ×1 (`tr_backend.cpp:1571`, in `RB_SwapBuffers`),
`SV_PointContents` ×1, `Error` ×1, `CM_DrawDebugSurface` ×1.

**Init path** (`tr_init.cpp`, 18 distinct fields — the greediest consumer):
adds `WIN_Init`, `WIN_Present`, `WIN_Shutdown`, `GL_GetProcAddress`,
`GL_ExtensionSupported`, `Cmd_AddCommand`/`Cmd_RemoveCommand`, the `Cvar_*` family,
`FS_*` writes (screenshot path), `SND_RegisterAudio_LevelLoadEnd`, `CM_DeleteCachedMap`.

**Net for a minimal world harness:** every field must at least *exist* (the struct is
copied whole and many TUs touch it), but the load-bearing set for
`LoadWorld + RenderScene` of a static world is small:
`Printf, Error, Milliseconds, Malloc, Z_Free, Z_MemSize, Z_MorphMallocTag,
Hunk_ClearToMark, Cvar_Get/Set/SetValue (+ the Variable* readers used by cvar
registration in `R_Register`, `tr_init.cpp:1509`), Cmd_AddCommand/RemoveCommand/Argc/Argv,
FS_ReadFile, FS_FreeFile, FS_ListFiles, FS_FreeFileList, FS_FOpenFileRead, FS_Read,
FS_FCloseFile, CM_ClusterPVS, WIN_Init, WIN_Present, WIN_SetGamma,
GL_ExtensionSupported, GL_GetProcAddress`, plus the cached-map quartet behaving as
above. The rest (CIN_*, S_*, SV_*, PD_*, GetG2VertSpaceServer, SE_GetString,
LowPhysicalMemory, com_frameTime, CM_PointContents, CM_CullWorldBox,
CM_DrawDebugSurface, FS_Write*) can be honest stubs for a world-only harness —
**except** `GetG2VertSpaceServer`/`SV_Trace` if any Ghoul2 file is linked (see §5).

---

## 2. GLimp — what rd-vanilla expects the host to provide

### 2.1 There is no `GLimp_*` implementation surface left in this tree

Modern OpenJK rd-vanilla has **no** `GLimp_Init`, `GLimp_Shutdown`, `GLimp_EndFrame`,
etc. The old Quake-3 GLimp layer was replaced by the `WIN_*` + `GL_*` refimport
entries (§1.2). The only `GLimp_` identifier left in renderer code is:

- `GLimp_LogComment(char*)` — a **no-op static inline defined in the renderer
  itself**, `code/rd-vanilla/tr_local.h:1388`. Called from `tr_backend.cpp`,
  `tr_scene.cpp:278`, `tr_shade.cpp`, `tr_quicksprite.cpp`. Host owes nothing.

Host obligations are therefore exactly:

1. **`ri.WIN_Init(windowDesc, &glConfig)`** — called once from `InitOpenGL()`,
   `tr_init.cpp:713`. Must create the window/context and fill `glConfig`
   (vid size, bit depths, …). Guarded by `if (glConfig.vidWidth == 0)`.
2. **`ri.WIN_Present(&window)`** — frame present: `tr_backend.cpp:1571`
   (`RB_SwapBuffers`) and `tr_init.cpp:275` (splash).
3. **`ri.WIN_SetGamma(...)`** — `tr_image.cpp` (via `R_SetColorMappings`).
4. **`ri.WIN_Shutdown()`** — shutdown path in `tr_init.cpp`.
5. **`ri.GL_ExtensionSupported(name)`** — the capability oracle for all of
   `GLimp_InitExtensions` (`tr_init.cpp:396`).
6. **`ri.GL_GetProcAddress(name)`** — dynamic loading of every extension entry
   point (see §2.2).

After `WIN_Init`, `InitOpenGL` reads `qglGetString(GL_VENDOR/RENDERER/VERSION/
EXTENSIONS)` and `qglGetIntegerv(GL_MAX_TEXTURE_SIZE, …)` directly
(`tr_init.cpp:717–724`), then calls `GLimp_InitExtensions()` (:728) and
`GL_SetDefaultState()`.

`R_Init()` order (`tr_init.cpp:1703–1769`), for harness sequencing:
`R_InitFogTable` → `R_ImageLoader_Init` → `R_NoiseInit` → `R_Register` (cvars/cmds)
→ alloc `backEndData` → `R_InitNextFrame` → **`InitOpenGL()`** → `R_InitImages` →
`R_InitShaders` → `R_InitSkins` → `R_ModelInit` → `R_InitWorldEffects` → `R_InitFonts`.

### 2.2 The stock dynamic-loading model (what our retarget replaces)

In stock OpenJK, `code/rd-vanilla/qgl.h` (436 lines) does two different things:

- **Core GL 1.x**: `#define qglX glX` — 335 macros mapping straight onto the
  system GL library.
- **Extension entry points**: declared as **extern function-pointer variables**
  (`qgl.h` tail, ~:385–436), *defined* in `tr_init.cpp:191–~230`
  (e.g. `PFNGLACTIVETEXTUREARBPROC qglActiveTextureARB;`), and *assigned at
  runtime* inside `GLimp_InitExtensions()` (`tr_init.cpp:396–685`) from
  `ri.GL_GetProcAddress("gl…")`, each gated by `ri.GL_ExtensionSupported(...)`:
  - ARB multitexture: `qglMultiTexCoord2fARB`, `qglActiveTextureARB`,
    `qglClientActiveTextureARB` (:466–495; pre-nulled, re-nulled if <2 units)
  - EXT compiled vertex array: `qglLockArraysEXT`, `qglUnlockArraysEXT` (:504–525)
  - NV register combiners: 14 pointers (:527–~560)
  - ARB vertex/fragment program: 19 pointers (:580–625)
  - `qglStencilOpSeparate` (:677, `#if !defined(__APPLE__)`, assigned
    unconditionally — its non-NULL-ness sets `glConfig.doStencilShadowsInOneDrawcall`)

  **38 distinct `qgl*` variables are assigned** somewhere in `tr_init.cpp`.

### 2.3 How our retargeted `qgl.h` handles this

`gl-layer/include/qgl.h` (109 lines) replaces the stock header wholesale; rd-vanilla
sources are otherwise unmodified. Mechanism:

- **Every `qglX` is a macro to a real function in our layer**: `#define qglX jkaGLX`,
  where `jkaGL*` are ordinary `extern "C"` functions declared in
  `gl-layer/include/jka_gl.h` and implemented in `gl-layer/src/*.c`
  (citro3d-backed clean-room GL 1.x subset). No system GL, no function-pointer
  indirection, no `GL_GetProcAddress` round-trip for core calls.
- **92 macros total**: 77 core + 5 extension-as-real + 10 DEAD.
  - Real extension entry points (direct calls, layer implements the semantics —
    2 texture units, lock/unlock): `qglActiveTextureARB`, `qglClientActiveTextureARB`,
    `qglMultiTexCoord2fARB`, `qglLockArraysEXT`, `qglUnlockArraysEXT`.
  - DEAD-BY-CAPABILITY set (link-satisfying, log-once-if-called, never reached
    under the layer's capability story): 5 NV-combiner
    (`qglCombinerInputNV`, `qglFinalCombinerInputNV`, `qglCombinerOutputNV`,
    `qglCombinerParameteriNV`, `qglCombinerParameterfvNV`) + 5 ARB-program
    (`qglBindProgramARB`, `qglProgramStringARB`, `qglGenProgramsARB`,
    `qglDeleteProgramsARB`, `qglProgramEnvParameter4fARB`).
  - `qglStencilOpSeparate` is also macro-mapped to a real `jkaGLStencilOpSeparate`.
- **Consequence for the host's `GL_GetProcAddress` / `GL_ExtensionSupported`:**
  the harness's capability story is told entirely through
  `GL_ExtensionSupported` returning **false** for `GL_ARB_multitexture`… wait —
  no: see the caveat. The layer *does* implement multitexture/CVA, and call sites
  elsewhere test the *pointers* (`if (qglActiveTextureARB)`, `tr_init.cpp:474, :663,
  :1147`), which under the macro retarget become tests of a function's address —
  always true. That is the designed behaviour recorded in the phase-2 work log
  ("both paths are implemented for real, so either resolution is covered").

### 2.4 ⚠️ The one structural conflict: `GLimp_InitExtensions` assigns to macros

`GLimp_InitExtensions()` (`tr_init.cpp:396–685`) **assigns to** 38 `qgl*` names.
Under our header:

- **22 of them are not declared at all** (§3) → undeclared-identifier errors.
- **16 of them are macro-mapped to functions** (`qglActiveTextureARB`,
  `qglClientActiveTextureARB`, `qglMultiTexCoord2fARB`, `qglLockArraysEXT`,
  `qglUnlockArraysEXT`, `qglCombinerInputNV`, `qglCombinerOutputNV`,
  `qglCombinerParameterfvNV`, `qglCombinerParameteriNV`, `qglFinalCombinerInputNV`,
  `qglBindProgramARB`, `qglProgramStringARB`, `qglGenProgramsARB`,
  `qglDeleteProgramsARB`, `qglProgramEnvParameter4fARB`, `qglStencilOpSeparate`)
  → assignment-to-function / `function = NULL` compile errors, plus the
  variable *definitions* at `tr_init.cpp:191–~230` collide with the macros.

So **`tr_init.cpp` cannot compile unmodified against the retargeted header.**
This is already known and classified in phase 2: the `GLimp_InitExtensions`
block is "the port's GLimp replacement surface, as designed"
(`phase2/work-log.md`, Lane C). The M2 harness must therefore either
(a) patch/replace that block in its port tree (the intended route — the harness
*is* the GLimp: it answers `GL_ExtensionSupported` itself and needs no proc
loading), or (b) exclude `tr_init.cpp` and provide its own `GetRefAPI`/`R_Init`
shim — not recommended, since `tr_init.cpp` also owns `R_Register` (all `r_*`
cvars), `GetRefAPI` itself, and registration glue.
The other 9 core renderer files already compile clean against the retargeted
header (phase-2 compile-check: `tr_shade`, `tr_shade_calc`, `tr_curve`, `tr_draw`,
`tr_sky`, `tr_image`, `tr_backend`, `tr_surface`, `tr_arb` — 0 errors;
80 distinct `jkaGL*` referenced, all present in `libjkagl.a`).

---

## 3. Symbol coverage — `qgl*` used vs. our `qgl.h`

Method: `grep -oh '\bqgl[A-Z]\w+'` over **all** `code/rd-vanilla/*.cpp`
(rd-common adds none), distinct set, diffed against the `#define`s in
`gl-layer/include/qgl.h`.

- **Distinct `qgl*` used by rd-vanilla `.cpp`: 114**
- **Declared/mapped by our `qgl.h`: 92** — and all 92 are used (no dead macros).
- **Gaps: 22** — every one of them lives **only in `tr_init.cpp`**, every one is a
  stock *function-pointer variable* assigned inside `GLimp_InitExtensions`, and
  none is ever *called* on a path our capability story enables (NV combiners /
  ARB programs are DEAD on this layer; the getters are only used to report/load
  those same dead features).

### The 22 gaps (all `tr_init.cpp` only)

NV register combiners — getters/parameter setters (8):
`qglCombinerParameterfNV`, `qglCombinerParameterivNV`,
`qglGetCombinerInputParameterfvNV`, `qglGetCombinerInputParameterivNV`,
`qglGetCombinerOutputParameterfvNV`, `qglGetCombinerOutputParameterivNV`,
`qglGetFinalCombinerInputParameterfvNV`, `qglGetFinalCombinerInputParameterivNV`

ARB vertex/fragment program — parameter getters/setters + queries (14):
`qglProgramEnvParameter4dARB`, `qglProgramEnvParameter4dvARB`,
`qglProgramEnvParameter4fvARB`, `qglProgramLocalParameter4dARB`,
`qglProgramLocalParameter4dvARB`, `qglProgramLocalParameter4fARB`,
`qglProgramLocalParameter4fvARB`, `qglGetProgramEnvParameterdvARB`,
`qglGetProgramEnvParameterfvARB`, `qglGetProgramLocalParameterdvARB`,
`qglGetProgramLocalParameterfvARB`, `qglGetProgramivARB`,
`qglGetProgramStringARB`, `qglIsProgramARB`

### Verdict on the gaps

There are **no gaps in any rendering path** — world, shader, image, backend,
surface, sky, shade all compile against the 92. The 22 are a single-site
artefact of the stock proc-loading block that M2 replaces anyway (§2.4).
Closing them by adding 22 more DEAD macros would *not* make `tr_init.cpp`
compile (the assignment problem in §2.4 remains for all 38). The correct close
is at the `GLimp_InitExtensions` replacement, not in `qgl.h`.

---

## 4. Extra libraries / in-tree dependencies

From `code/rd-vanilla/CMakeLists.txt` (the authoritative link list) plus include greps:

| Dep | Where | Who needs it | Needed for M2 world-only? |
|---|---|---|---|
| **libjpeg (bundled jpeg-9a)** | `lib/jpeg-9a/` (or system JPEG) | `code/rd-common/tr_image_jpg.cpp:37` (`#include <jpeglib.h>`, `LoadJPG`) | **Yes** — JPG is a primary texture format; registered in `tr_image.cpp:95` |
| **libpng** | `lib/libpng/` (or system PNG) | `code/rd-common/tr_image_png.cpp:28` (`LoadPNG`); `tr_image.cpp:31` also `#include <png.h>` | **Yes** — registered `tr_image.cpp:96` |
| **zlib** | `lib/zlib/` (or system) | libpng's dependency; also `code/qcommon/files.cpp` (host-side FS/PK3, not renderer) | **Yes, transitively** (via png). CMake note: png must precede zlib on the link line |
| **minizip** | `lib/minizip/` (`unzip.c`, `ioapi.c`) | Renderer links it per CMake (`MINIZIP_LIBRARIES`); actual unzip use is host FS-side (PK3) | Only if the harness's `FS_*` serves files out of .pk3s — which a real JKA data harness must. Renderer objects themselves don't call `unz*` |
| **OpenGL (system)** | `find_package(OpenGL)` in CMake | Stock build only | **No** — replaced by `libjkagl.a` via the retargeted `qgl.h` |
| **gsl-lite** | `lib/gsl-lite/`, include dir in CMake | Header-only, via `shared/qcommon/safe/gsl.h` | Yes (compile-time only) |
| **shared/qcommon** | `shared/qcommon/` (`q_math.c`, `q_string.c`, `q_color.c`, `q_platform.h`, generated `q_version.h`) — `SharedCommonFiles`, top-level `CMakeLists.txt:370` | Everything | **Yes** |
| **safe string layer** | `shared/qcommon/safe/` (`string.cpp`, `sscanf.h`, `limited_vector.h`, `gsl.h`) — `SharedCommonSafeFiles`, `CMakeLists.txt:380` | qcommon headers | **Yes** |
| **qcommon (SP tree)** | `code/qcommon/q_shared.cpp`, `code/qcommon/matcomp.cpp` (+ headers) — listed explicitly in rd-vanilla CMake | Renderer common files | **Yes** |
| **Ratl** | `code/Ratl/` — header-only template containers (`vector_vs.h`, `bits_vs.h`) | Only `code/rd-vanilla/tr_WorldEffects.cpp:44–45` in the whole renderer | Only if `tr_WorldEffects.cpp` is linked (see §5 — it is, via the backend) |
| **Ragl / Ravl / Rufl** | `code/Ragl/`, `code/Ravl/`, `code/Rufl/` | **Not referenced by rd-vanilla or rd-common at all** (grep for includes: zero hits outside `tr_WorldEffects`' Ratl) | No |
| **Ghoul2 headers** | `code/ghoul2/G2.h`, `ghoul2_gore.h` | Included by `tr_public.h:30–31` and `tr_local.h` chain | Headers: yes, unavoidable. Code: see §5 |
| **SDL2** | `lib/SDL2/` | Host/engine side (`WIN_*` implementations upstream) | No — the 3DS harness implements `WIN_*` itself |

Image-loader wiring: `code/rd-common/tr_image_load.cpp` is the registry;
`tr_image.cpp:95–97` registers `jpg → LoadJPG` (`tr_image_jpg.cpp`),
`png → LoadPNG` (`tr_image_png.cpp`), `tga → LoadTGA` (`tr_image_tga.cpp`, no
external dep). A world build needs all three loader files — BSP textures and
lightmaps-adjacent assets come in all three formats.

---

## 5. Minimal file list for a world-rendering-only build

Goal: `GetRefAPI` → `BeginRegistration` → `LoadWorld` → `RenderScene` of a
static BSP world. No menus (renderer has none — UI is a different module),
but the export table in `tr_init.cpp` references *every* `RE_*` entry point,
so "world-only" is a link-time negotiation, not a clean subset. Two tiers:

### 5.1 Tier A — required, world path proper (21 rd-vanilla + 6 rd-common + 2 qcommon/shared groups)

rd-vanilla:
`tr_init.cpp` (GetRefAPI, R_Init, R_Register — with the §2.4 GLimp patch),
`tr_bsp.cpp` (LoadWorld), `tr_world.cpp` (PVS traversal),
`tr_main.cpp` (R_RenderView, draw-surf generation), `tr_scene.cpp` (RE_RenderScene),
`tr_backend.cpp` (RB_DrawSurfs, RB_ExecuteRenderCommands), `tr_cmds.cpp`
(command buffers, Begin/EndFrame), `tr_surface.cpp` (rb_surfaceTable),
`tr_shade.cpp` + `tr_shade_calc.cpp` (stage iteration, texcoord/wave calcs),
`tr_shader.cpp`, `tr_image.cpp`, `tr_sky.cpp` (SF_FACE sky + cloud data),
`tr_light.cpp` (dlight grid / entity lighting), `tr_curve.cpp` (BSP patch
meshes → SF_GRID), `tr_marks.cpp` (R_MarkFragments — in the export table),
`tr_draw.cpp` (RE_StretchPic/Raw, screenshot, dissolve — referenced by
`tr_init.cpp`'s export fills and by `tr_image.cpp`), `tr_subs.cpp`
(R_Malloc/R_Free/R_Hunk_Alloc over `ri.Malloc`), `tr_stl.cpp` (container
helpers used across the renderer), `tr_arb.cpp` (the ARB dynamic-glow
shader-string tables consumed by `tr_backend.cpp`'s glow path; already in
the phase-2 compile-checked set).

rd-common: `tr_image_load.cpp`, `tr_image_jpg.cpp`, `tr_image_png.cpp`,
`tr_image_tga.cpp`, `tr_noise.cpp` (R_NoiseInit / R_NoiseGet4f, used by
`tr_shade_calc.cpp`), `tr_font.cpp` (R_InitFonts is called unconditionally
by `R_Init`, `tr_init.cpp:1769`).

qcommon/shared: `code/qcommon/q_shared.cpp`, `code/qcommon/matcomp.cpp`,
`shared/qcommon/q_math.c`, `q_string.c`, `q_color.c`,
`shared/qcommon/safe/string.cpp`.

### 5.2 Tier B — dragged in at link time by Tier A (the model/Ghoul2 gravity well)

These are **not** optional if Tier A links unmodified:

1. **`tr_model.cpp`** — dragged by: `R_ModelInit` + `RE_RegisterModel` called
   from `tr_init.cpp`; `R_GetModelByHandle` called from `tr_main.cpp`,
   `tr_world.cpp`, `tr_light.cpp`; `R_AllocModel` called from `tr_bsp.cpp`
   (brush submodels *are* world geometry — this one is genuinely needed, not
   just link gravity). With it come the MD3/MDXM/MDXA loaders inside the same file.
2. **`tr_mesh.cpp`** — dragged by `tr_main.cpp:1330`: `R_AddEntitySurfaces`
   dispatches `MOD_MESH → R_AddMD3Surfaces(ent)` (`tr_mesh.cpp:302`) in the
   same switch as `MOD_BRUSH`. Even with zero entities in the scene, the
   symbol must resolve.
3. **`tr_ghoul2.cpp`** — dragged by the same switch: `MOD_MDXM →
   R_AddGhoulSurfaces(ent)` (`tr_main.cpp:1340, :1353`; defined
   `tr_ghoul2.cpp:2558`), plus the `MOD_BAD` fallback that calls
   `G2API_HaveWeGhoul2Models` (`tr_main.cpp:1350`). Also by the back end:
   `rb_surfaceTable[SF_MDX] = RB_SurfaceGhoul` (`tr_surface.cpp:2110`),
   defined in `tr_ghoul2.cpp`.
4. **`G2_API.cpp`, `G2_bolts.cpp`, `G2_bones.cpp`, `G2_misc.cpp`,
   `G2_surfaces.cpp`** — dragged by `tr_init.cpp` itself: `GetRefAPI` fills
   ~90 `re.G2API_*` export slots from these files, and declares the externs
   at `tr_init.cpp:1953–1967`. Also `TheGhoul2InfoArray()`. **This is the
   single biggest drag**: you cannot link `tr_init.cpp` without either the
   full G2 API surface or a stub TU defining ~90 `G2API_*` symbols +
   `TheGhoul2InfoArray` + `G2Time_ResetTimers/ReportTimers`.
5. **`tr_skin.cpp`** — `R_InitSkins` called unconditionally in `R_Init`
   (`tr_init.cpp:1766`); `RE_RegisterSkin` in the export table.
6. **`tr_shadows.cpp`** — `RB_ShadowTessEnd` / shadow paths called from
   `tr_shade.cpp`; `RB_ShadowFinish` from `tr_backend.cpp`.
7. **`tr_surfacesprites.cpp`** — `RB_DrawSurfaceSprites` called from
   `tr_shade.cpp` (surface-sprite stage).
8. **`tr_quicksprite.cpp`** — dragged by `tr_surfacesprites.cpp` (the only
   file that includes `tr_quicksprite.h`).
9. **`tr_WorldEffects.cpp`** — `RB_RenderWorldEffects` called from
   `tr_backend.cpp:1589` (inside `RB_ExecuteRenderCommands`) and
   `RE_RenderWorldEffects` from `tr_cmds.cpp`/`tr_scene.cpp`;
   `R_InitWorldEffects` called from `R_Init` and exported. This is also the
   file that drags in **Ratl** (§4). Weather effects are arguably "world",
   but note it is *not* needed for a static dry-weather frame beyond
   resolving these symbols.

### 5.3 Verdict

- **There is no honest "BSP files only" subset.** The minimal *unmodified*
  link is effectively the whole rd-vanilla list (33 .cpp) + G2 (5 .cpp) +
  rd-common (6 .cpp): the export table in `tr_init.cpp`, the model-type
  switch in `tr_main.cpp`, and the surface-type table in `tr_surface.cpp`
  are the three gravity wells, in that order.
- **The practical world-only build** is Tier A (21+6 files) **plus a stub TU**
  that satisfies, with no-op/abort-on-call bodies:
  the ~90 `G2API_*` exports + `TheGhoul2InfoArray` (for `tr_init.cpp`),
  `R_AddGhoulSurfaces` + `RB_SurfaceGhoul` (for `tr_main.cpp`/`tr_surface.cpp`),
  `R_AddMD3Surfaces` (or link real `tr_mesh.cpp` — it's small, 437 lines, and
  brush-adjacent), and `R_InitSkins`/`RE_RegisterSkin` (or link real
  `tr_skin.cpp`, 485 lines). `tr_model.cpp` should be linked **for real**:
  BSP submodels (doors, platforms, `func_*` brushes) go through
  `R_AllocModel`/`R_GetModelByHandle`, so stubbing it changes world behaviour,
  not just entity behaviour.
- Stubbing is safe for a *static* world precisely because the dispatch is
  data-driven: no `MOD_MDXM`/`MOD_MESH` entities and no `SF_MDX` surfaces
  exist in a bare BSP scene, so the stubs are unreachable — but they must
  exist at link time. The moment the harness adds entities, Tier B items
  2–4 stop being stubs and become real scope.
