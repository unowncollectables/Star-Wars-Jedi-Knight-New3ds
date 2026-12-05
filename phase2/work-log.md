# JK 3DS — Phase 2 work log (Spike A: the GL layer)

**Why phase2/:** Phase 1 closed with Nate's Build 3 hardware verdict
(skinning realistic case confirmed, hybrid architecture standing).
Spike A — implementing our clean-room GL layer under rd-vanilla per
phase1/spike-a-gl-scope.md — is a new workstream with its own builds
(Build 4 onward), so it gets its own phase folder. The scope doc remains
the plan of record; this log is the running record.

## Standing inputs
- Plan: phase1/spike-a-gl-scope.md (M0–M5, 91 claimed entry points,
  capability story §3, price 5–7 wk FTE).
- Nate's ruling (recorded phase0/picaGL-decision.md + scope §1): no
  email, picaGL code never used, design study at idea level only.
- Architecture: phase1/skinning-architecture.md (hybrid CPU/GPU
  skinning; GPU skinning later behind the Ghoul2 seam — NOT through
  this GL layer; Spike A scope unchanged).

## Pass 1 — M0/M1 skeleton (this pass)
- API contract written by coordinator: gl-layer/include/jka_gl.h
  (all entry points as jkaGL* symbols), jka_gl_platform.h (host seam,
  present takes an eye parameter), qgl.h (the retarget shim — the
  entire seam with rd-vanilla).
- Coordinator's quick count: 335 qgl function defines in stock qgl.h;
  76 core defines have direct call sites in rd-vanilla; the scope's 91
  adds the ARB/EXT/NV extension set. Lane A produces the authoritative
  reconciled inventory.
- Lane A: M0 audits (index width, stencil wrap ops, LockArrays
  conditionality, clip-plane site, extension-probe table, display-list
  contents) + inventory -> gl-layer/docs/m0-audits.md.
- Lane B: layer implementation on citro3d -> gl-layer/src/, status
  table -> gl-layer/docs/implementation-status.md, libjkagl.a.
- Lane C (after B): desktop compile-check of rd-vanilla core files
  against the retargeted qgl.h; Spike A smoke build (Build 4) through
  OUR layer only; packaging (.3dsx + .cia, CTR-P-JK04 / 0x4A4B3, 178 MB
  RSF) + test card.

## Results

### Lane A — M0 audits + inventory: DONE
Full doc: gl-layer/docs/m0-audits.md; list: docs/entry-points-definitive.txt.
- Definitive link surface is **92** symbols (scope's 91 was a raw
  paren-grep count: 76 core + 16 extension − 1 overlap; grep missed
  qglArrayElement, a callback-passed symbol, and included the
  commented-out-only qglGetDoublev). Live-used set is also 91 with
  different composition. Header gap found and fixed by coordinator:
  jkaGLArrayElement added to jka_gl.h + qgl.h.
- Index width: renderer submits GL_UNSIGNED_INT, but tess batches cap
  <1,000 verts — USHORT narrowing/split is provably safe.
- Stencil wrap ops ARE used (tr_shadows.cpp:356–357, Carmack's-reverse
  one-drawcall path), coupled to the glStencilOpSeparate proc probe
  (tr_init.cpp:678): symbol exists in our retarget → one-drawcall path
  is live → wrap ops must work. Named M1-priority item.
- LockArraysEXT: fully conditional + NULL-guarded; not advertising
  GL_EXT_compiled_vertex_array means zero calls. Pin semantics CUT.
- Display lists: only list ever compiled is the dead NV-combiner glow
  list; other CallList sites are a combiner case + a never-fed stub.
  Record/replay CUT — log-once no-ops are the final disposition.
- Clip plane: the portal-view clip (tr_backend.cpp:564) — no existing
  substitute; logged fallback stands, real future item.
- BIGGEST SURPRISE: under our capability story, R_DrawElements
  resolves to the strip path (Begin + ArrayElement + End,
  tr_shade.cpp:176–197) — immediate mode is the tessellation HOT PATH;
  DrawElements is normally never called. §2.2/§2.3 priorities swap.
- GL_QUADS via DrawArrays is a live path (quicksprite) — quad→triangle
  conversion required in all submission paths.
- GetIntegerv must answer MAX_TEXTURE_UNITS/MAX_TEXTURE_SIZE
  (tr_init.cpp:476, 722) — confirmed load-bearing, already in design.
- picaGL §5.1 verification: all rows supported by Round 2 task2's doc
  except two premises — F1: task2's "ioQuake USHORT indices prove
  compatibility" does NOT transfer (rd-vanilla submits UINT);
  F2: task2's "rd-vanilla uses no display lists" premise is wrong
  (conclusion survives via the capability story). Scope amended below.
- Lane B brief amended with all of the above (message sent mid-run).

### Lane B — GL layer implementation: DONE
Full table: gl-layer/docs/implementation-status.md (101 entry points).
- Dispositions: **REAL 57 · RECORDED-emitted-at-draw 17 ·
  RECORDED-not-yet-emitted 7 · STUB-LOGGED 10 · DEAD 10.**
- libjkagl.a builds for ARM11 with zero errors/warnings; picasso
  shader .shbin generated and linked in; host compile check
  (JKA_GL_NO_BACKEND) passes; all 101 header symbols verified in the
  archive via nm.
- ArrayElement implemented as the hot path; QUADS→two-triangles real
  in all three submission paths; LockArrays bookkeeping-only and
  display lists log-once no-ops (both final, per Lane A).
- Stencil: wrap-op bits EXIST on PICA200 (GPU_STENCIL_INCR_WRAP /
  DECR_WRAP) and are emitted for real. BUT the GPU has a single
  stencil-op register — StencilOpSeparate with differing front/back
  ops is implemented by splitting the draw into two cull-separated
  passes, giving exact two-sided semantics and covering the live
  one-drawcall Carmack's-reverse path.
- Header gaps found (reported, API unchanged): no jkaGLTexEnvfv →
  GL_TEXTURE_ENV_COLOR unsettable; GL_BLEND TexEnv uses the default
  env colour (0,0,0,0); nothing in rd-vanilla's called set is blocked.
  GL_PACK_ALIGNMENT answered (=4) in GetIntegerv per audit §2e.
- Open items (in status doc): PolygonOffset RECORDED-not-emitted
  (citro3d exposes no depth-bias API — M1 item); fog LUT built from
  real renderer params + projection-derived near/far, with LUT
  indexing / framebuffer-tilt sign / clear-depth word layout on the
  hardware-verify list for the M1 state scene.

### Lane C — compile-check + smoke build: DONE
Full doc: gl-layer/docs/compile-check.md.
- All 9 required rd-vanilla core files (tr_shade, tr_shade_calc,
  tr_curve, tr_draw, tr_sky, tr_image, tr_backend, tr_surface, tr_arb)
  compile to objects against our retargeted qgl.h — ZERO signature
  errors, ZERO missing-jkaGL* errors. Pass-1 failures were all one
  class: missing GL constants (header fault F1).
- F1 FIXED by coordinator (constants + APIENTRY added to jka_gl.h from
  the scratch shim's list) and VERIFIED: all 9 files recompiled
  against the fixed headers alone, no shim — 9 objects, 0 errors.
  libjkagl.a rebuilt clean.
- nm cross-check: 80 distinct jkaGL* symbols referenced by the
  renderer objects; all 80 present in libjkagl.a (101 defined).
- tr_init.cpp classified (bonus): its GLimp_InitExtensions block
  assigns to the ARB function pointers the macro retarget turns into
  functions — that block is the port's GLimp replacement surface, as
  designed. Deliberate-decision flag recorded: with the retarget,
  R_DrawElements auto mode resolves per whatever the port's GLimp
  sets; BOTH paths (DrawElements and the ArrayElement strip path)
  are implemented for real, so either resolution is covered.
- BUILD 4 PACKAGED: builds/jka3ds-BUILD4-SMOKEA-178.cia (+ .3dsx),
  title verified in-file (CTR-P-JK04 / 0004000004A4B300). Test card:
  builds/test-card-build4.md. The frame goes through jkaGL* calls
  only — no raw citro3d in the app; no layer changes were needed.

### Push
Commit c7889927 on unowncollectables/Star-Wars-Jedi-Knight-New3ds
main (24 paths: phase2/ tree, amended phase1/spike-a-gl-scope.md,
phase1/hardware-verdict-build3.md). Sync record updated
(repo-push/jk.muse-github-snapshot-sync.json, 4 entries).

### Next milestone
M1 state-scene verification on hardware (fog LUT indexing, stencil
split-pass, clear-depth word) once Build 4's first frame is confirmed;
then M2 (texture manager hardening + BSP world path). The M0 exit
evidence completes when Nate returns sdmc:/jka/build4.log with the
CAPABILITY lines and EXIT clean.

## Build 4 hardware result + Build 5 (crash fix) — Dec 3, 2026

### Nate's Build 4 run: CRASH in scene_init (texture upload)
build4.log complete through GL init + all CAPABILITY lines, then
nothing. Dump parsed and symbolicated (full write-up:
phase2/crash-analysis-build4.md). Data abort, DFSR 0x80D =
permission fault (section) on a WRITE to FAR 0x1F05DC00; PC =
memcpy+0xA4 (`str r4,[ip,#4]!`), called from swizzleLevel+0x108 —
the per-pixel memcpy. The stored word (0xFF5A0000) is texture B's
background pixel; B's vramAlloc sits at 0x1F05DC00, immediately after
the 400x240 RGBA8 render target (0x5DC00 bytes at VRAM base), and the
faulting destination is the image base + 0: the FIRST swizzle store
into the VRAM texture.

Root cause: our CIA RSF maps VRAM `1f000000-1f5fffff:r` — read-only
for the CPU. texBuild CPU-wrote into C3D_Tex image memory, which is
fatal for VRAM-resident textures (non-mipmapped ones, VRAM-first).
Texture A (mipmapped, linear heap) uploaded through the identical
code and did not fault — residency was the only variable. citro3d
itself routes around this: C3D_TexLoadImage DMA-copies
(C3D_SyncTextureCopy) when the image pointer is in VRAM and memcpys
otherwise; C3D_TexFlush no-ops for VRAM textures.

### Build 5 — the fix, in the layer
- gl_texture.c: both upload sites (texBuild level loop + the
  caller-supplied level>0 branch) now build each finished level in a
  heap staging buffer and upload via C3D_TexLoadImage. No CPU writes
  to C3D_Tex image memory anywhere in the layer (grep-verified:
  C3D_Tex2DGetImagePtr no longer referenced). Allocation policy
  unchanged (VRAM-first) — residency was never the problem, the
  upload mechanism was. The RSF mapping stays `:r`.
- Per-texture + per-level upload logging in the layer (name, dims,
  storage, data pointer, byte counts) so any future fault's FAR
  matches a named allocation in the log.
- smoke5/ app: same scene, plus flush-per-line markers around the
  first-frame sequence (SCENE texA/texB upload begin/done, FRAME 0
  begin/presented). Log: sdmc:/jka/build5.log.
- Packaged: builds/jka3ds-BUILD5-SMOKEB-178.cia (+ .3dsx), title
  verified in-file (CTR-P-JK05 / 0004000004A4B400). ELF references
  C3D_TexLoadImage; marker strings verified in the binary.
  Test card: builds/test-card-build5.md.

### Next
Nate's Build 5 run is the M0 exit evidence (first frame through the
layer on hardware). Then M1 state-scene verification as planned.

## Build 5 verdict + Build 6 — the invisible-geometry bisect

### Build 5 verdict (Nate's hardware, Dec 3, 2026)
Log flawless (textures DMA-uploaded, 5,284 frames at 16.9 ms, clean
suspend/exit); eyes: SOLID BLUE — clear + present work, geometry
never appears. Filed: phase2/hardware-verdict-build5.md.

### Root cause — proven from citro3d's own binaries, no hardware needed
Disassembled the installed libcitro3d.a: Mtx_PerspTilt/Mtx_OrthoTilt
map eye z into clip z in [-1, 0] (near = -1, far = 0), and
C3D_FVUnifMtxNx4 is a verbatim struct copy of the matrix rows.
Build 5's uploadMvp had three defects:
1. z fold targeted [0,1] (near at +1) — every fragment z-clipped by
   the hardware (clip z must be in [-w, 0]). THE kill: both smoke
   primitives sit at GL z = 0 -> folded +0.5w -> clipped, all frames.
2. Upload scattered row components across FVecs = transposed matrix.
3. Tilt permuted components within rows instead of swapping rows
   (citro3d: clip.x row = GL y-row, clip.y row = -(GL x-row)).
Full write-up: phase2/clip-space-analysis-build6.md. The depth-func
flip and clear-depth word were already correct (buffer depth =
-z/w, 1 at near; citro3d examples test GPU_GREATER).

### Build 6 — fix + confirmation ladder
- gl_core.c: new jkaClipRows() (row-swap tilt, z fold a=(df-dn)/2,
  b=-(dn+df)/2 into [-1,0]); uploadMvp assigns rows verbatim. Stale
  header claim corrected.
- Layer diagnostic (permanent): jkaGLDebugArmClipLog() arms a
  one-shot CLIPLOG at the next Submit — count, cull/depth state,
  first vertices' clip coords + PICA-volume in-range flag.
- smoke6/ app: 4-phase ladder, ~4 s each — P1 RAW (identity,
  untextured RGB triangle, no depth), P2 SCENE (exact Build 5
  scene), P3 NODEPTH (scene, depth off, magenta clear), P4 CULL
  (scene + GL_CULL_FACE). CLIPLOG armed at each phase start.
- Packaged: builds/jka3ds-BUILD6-LADDER-178.cia (+ .3dsx), title
  verified in-file (CTR-P-JK06 / 0004000004A4B500). Host check
  (JKA_GL_NO_BACKEND) passes. Test card: builds/test-card-build6.md.

### Next
Nate's Build 6 run confirms the first frame through the layer
(expected CLIPLOG: P2 triangle v0 clip (-0.733, 0.800, -0.500),
inrange=1). Then M1 state-scene verification as planned.

---

## M2 — BSP world rendering (Build 7)

**Path chosen: focused harness, real renderer.** Booting the full
engine (client+server+game VM) to reach a map is months of extra
surface; instead the harness (phase2/m2/) implements refimport_t —
the exact seam the retail engine fills — and drives the *unmodified*
rd-vanilla through GetRefAPI → BeginRegistration → LoadWorld →
RenderScene. Every loader that touches the map (BSP, shaders, images)
is the engine's own code; the harness only replaces host services
(filesystem over the retail pk3s, cvars, memory, window/GL seam).
Inventory: phase2/m2-renderer-inventory.md (Lane A) — its verdict
("no honest BSP-only subset; the export table + model/surface
dispatch tables drag in the whole renderer") is why the build links
all 40 renderer TUs rather than a carved subset. Map selection:
phase2/m2-map-selection.md (Lane B).

**Target map: academy5** (SP Yavin academy hub) — smallest real SP
map (1.53 MiB), 10 texture/shader names, 22 lightmap pages of
128×128 (no atlas risk against the layer), spawn (-1408 272 728)
angle 270. Camera: harness parses the BSP entity lump for the spawn
(camera scripting only) and pans 6°/s from eye height +40.

**Harness (phase2/m2/source/):**
- `pk3fs` — read-only FS over sdmc:/jka/base/assets0..3.pk3:
  central-directory index, later paks override (assets3 highest),
  stored+deflate entries (all retail BSPs are deflated; portlibs
  zlib), Q3 FS semantics (case-insensitive, +1 NUL buffer).
- `ri.cpp` — all 65 refimport members. Real: Printf/Error (Error
  longjmps to a recovery point in main — renderer is built
  -fno-exceptions; a renderer error ends the run with a logged FATAL
  line, not a crash), tag-accounted Malloc/Z_Free over memalign, a
  working cvar store + command table, pk3fs-backed FS_*, CM_ClusterPVS
  fed with the map's own vis lump (same post-header layout the
  renderer's R_LoadVisibility produces), WIN_Init reporting the
  layer's 400×240/RGBA8/depth24/stencil8 config, WIN_Present bridging
  to jkaGL_PlatformBeginFrame/Present (splash presents get their own
  frame pair), GL_GetProcAddress returning the layer's real functions
  for the 6 names stock tr_init can ask for under our story,
  GL_ExtensionSupported answering exactly the layer's advertised
  string (GL_ARB_multitexture + GL_EXT_texture_env_add; everything
  else honestly absent). Honest stubs (log when touched): sound,
  cinematics, PD store, SV_Trace (fraction=1), CM_PointContents=0,
  CM_CullWorldBox=never-cull (conservative-correct).
- Cvars preseeded: r_picmip=1 (halve texture dims at load — 256-unit
  layer + VRAM budget), r_speeds=1 for the first ~240 frames only
  (the renderer's own surface/shader/triangle counters land in the
  log; then set to 0 so per-frame logging can't distort timings).

**Renderer tree (phase2/m2/rd-vanilla)** = upstream rd-vanilla with
the Spike A qgl.h retarget, plus two documented patches:
- **M2 PATCH 01 (tr_init.cpp):** stock tr_init declares the 38 GL
  extension entry points as PFNGL*PROC variables and assigns them
  from ri.GL_GetProcAddress — colliding with the retarget's macros.
  The patch #includes the in-tree glext.h (PFNGL typedefs) and
  #undefs exactly those 38 names inside tr_init.cpp only. Stock
  GLimp_InitExtensions logic then runs UNCHANGED against the
  harness's proc/extension answers and lands exactly on the
  capability story (multitexture real at 2 units, StencilOpSeparate
  real → one-drawcall stencil shadows on, NV/ARB/CVA absent).
- **M2 PATCH 02 (G2_API.cpp):** G2API_GetBoneAnim(Index) definitions
  used `int *` for the last parameter where ghoul2/G2.h declares
  `qhandle_t *`. Identical on x86 (int32_t==int), different symbols
  on ARM EABI (int32_t==long) — the definitions never satisfied the
  declarations. Aligned to the header; the parameter is unnamed and
  unused. (Upstream bug, invisible on desktop.)
- Shims (phase2/m2/server/): exe_headers.h (upstream is a Windows
  PCH umbrella pulling client.h/server.h; the shim provides q_shared
  + the server.h shim) and server.h (only the sv_mapname /
  sv_mapChecksum externs, both defined in tr_init.cpp itself).
- Platform: q_platform.h has no arm-none-eabi branch; a force-
  included prefix header (source/m2_prefix.h) defines the macros its
  catch-alls require (OS_STRING "3ds", ARCH_STRING "armv6k",
  Q3_LITTLE_ENDIAN, …) plus DEFAULT_MINS_2 and three core GL
  constants jka_gl.h doesn't name yet.
- -fpermissive for the renderer TUs: two pre-existing MSVC-isms
  (tr_init's Ghoul2 table qhandle_t int/long, tr_font GetLetter).
- Support code (qdeps/, refreshed from upstream by the build
  script): q_shared.cpp, matcomp.cpp, q_math.c, q_string.c,
  q_color.c. Image libs from portlibs (-lpng -ljpeg -lz).

**Compile/link:** all 40 renderer TUs + rd-common + harness compile
for ARM11; full link clean. ELF 14 MB (symbols), .3dsx 1.31 MB,
CIA 853,440 B, title CTR-P-JK07 / 0004000004A4B600 verified in-file
at the same offsets as Build 6's proven CIA.

**Build 7 test:** install, launch, wait through load (bottom screen
 narrates), watch the academy from spawn with a slow pan, HOME/
resume, START. Log: sdmc:/jka/build7.log with pk3 census, R_Init
output, load timing + memory, r_speeds counters for the first
seconds, then 10 s frame summaries. Card: builds/test-card-build7.md.

**Known open items:** orientation of the world view (the layer's
tilt conventions were proven on primitives; a rotated/mirrored world
is a one-line MVP-fold fix), texture fidelity at picmip 1, and
whether 22 lightmap pages + map textures stay inside VRAM at the
layer's VRAM-first allocation (log will show any TexInit failure).

## Build 7 verdict + Build 8 — the glow-gate assert (Dec 3, 2026)

**Build 7 hardware verdict** (full write-up:
hardware-verdict-build7.md): Nate saw one garbled frame ("mess like
static"), then nothing. The frame was R_Splash's single WIN_Present
during InitOpenGL. The process then died inside R_InitShaders —
silently: no FATAL (not an ri.Error), no frame lines, log stops right
after three CAPABILITY LEAK lines (GenProgramsARB / BindProgramARB /
ProgramStringARB) and "GetIntegerv unsupported pname 0x864b".

**Root cause, two layers.** (1) The leak: CreateInternalShaders calls
ARB_InitGlowShaders() unconditionally; its gate `if (qglGenProgramsARB)`
is upstream's loaded-pointer test, but under the qgl.h macro retarget
that name is the layer function's ADDRESS in every TU except
tr_init.cpp — always non-NULL, so the gate can never fail. The honest
verdict (GLimp_InitExtensions via the harness's GL_ExtensionSupported /
GL_GetProcAddress: not supported / NULL) lives in tr_init-local pointer
variables and in g_bDynamicGlowSupported, which tr_arb never consults.
The smoke builds never ran R_InitShaders, so Spike A never saw this.
(2) The silence: tr_arb's upload-check idiom queries
GL_PROGRAM_ERROR_POSITION_ARB (0x864B) into an int initialised to 0,
then assert(iErrPos == -1). The layer wrote 0 for the unknown pname;
asserts are live (no -DNDEBUG); assert output goes to stderr, which a
CIA discards; abort() is not ri.Error, so the harness longjmp/FATAL
path never fires. Execution provably stopped at the assert: the
combiner branch and second program upload were never reached.

**M2 PATCH 03 (rd-vanilla/tr_arb.cpp):** ARB_InitGlowShaders returns
early on `!g_bDynamicGlowSupported`, printing "...skipping ARB glow
shader init (dynamic glow not supported on this GL)", leaving
tr.glowVShader/tr.glowPShader zero. The global is the renderer's own
combined verdict (texrect + ARB vp/fp + >=4 units + combiners-or-fp),
set in InitOpenGL before R_InitShaders; it cannot be true under the
layer's advertised capabilities, and the render-time glow path
(RB_RenderScene / RB_BlurGlowTexture / BeginPixelShader) is gated on
it anyway — audited: no other programmable-pipeline path is reachable
without it. R_Shutdown's DeleteProgramsARB branch needs
tr.glowVShader != 0, now never set.

**Layer hardening (same pass):** jkaGLGetIntegerv answers
GL_PROGRAM_ERROR_POSITION_ARB with -1 ("no error" — the honest answer
for an accept-and-ignore ProgramStringARB stub), so the
upload-then-assert idiom can never abort the process again. The ARB
program leak family is completed: ProgramEnvParameter4d/4dv/4fv,
ProgramLocalParameter4d/4dv/4f/4fv, GetProgramEnv/LocalParameter dv/fv,
GetProgramivARB, GetProgramStringARB, IsProgramARB are now qgl.h-mapped
to leak-logging stubs in gl_stubs.c (Get* write defined zeroes / empty
string; IsProgramARB returns GL_FALSE). tr_init.cpp already #undefs
all of them (patch 01), so its NULL pointer verdict is untouched.
implementation-status.md updated (§3.2 table + GetIntegerv note).

**Build 8:** same academy5 target as Build 7 (spawn + slow pan,
r_speeds for the first ~240 frames, 10 s frame summaries, log
sdmc:/jka/build8.log). Compile/link clean (only pre-existing
warnings), layer host NO_BACKEND check passes, ELF carries the skip
line + new stub strings, CIA title CTR-P-JK08 / 0004000004A4B700
verified in-file. Card: builds/test-card-build8.md. Hardware verdict
is Nate's run.

## M1 state-scene pass — Build 9 (Dec 3, 2026)

The Spike A follow-on that never got its own pass: the hardware-verify
list from implementation-status.md (fog LUT, StencilOpSeparate split,
clear depth word, PolygonOffset, GL_TEXTURE_ENV_COLOR), worked as
four parallel audit lanes + integration. Nate's Build 8 verdict is
still pending; nothing here touches the M2 workstream.

**Audits (all in phase2/m1-audit-*.md, census in
m1-polygonoffset-census.md):**

- **Fog — the LUT builder was broken, twice.** (a) It stored fog
  *amounts*; the hardware applies GL *visibility* factors
  (out = f·colour + (1−f)·fogcolour, per citro3d's FogLut_Exp and the
  PICA combiner semantics). (b) It passed 256 absolute samples to
  FogLut_FromArray, whose input is 128 values at depths k/128 +
  128 per-step differences (proven from the installed libcitro3d.a
  disassembly + 3dbrew's LUT format) — so only the far half of the
  depth range ever became values and the difference fields held
  absolute factors, a clamped sawtooth under interpolation. Also:
  the rebuild key carried two fog-colour components the LUT never
  uses and omitted `persp` (latent stale-LUT bug). extractNearFar
  and zFlip=false audited CORRECT. A raw-depth inverse caveat under
  non-default glDepthRange was derived (≈3.3× near-distance error at
  (0,0.3); pinned fog for (0,0)/(1,1) draws).
- **Stencil split — CORRECT, one latent bug.** Trigger, pass
  construction (incl. the gpuCullFor truth table, CCW/CW), state
  hygiene, 8/8 op mapping and zfail-slot fidelity all verified; the
  renderer's Carmack's-reverse op triplets land in the two-pass
  branch. Bug: jkaGLStencilFunc cleared stencilSeparate (GL: it must
  not touch ops) — an OpSeparate→StencilFunc sequence would silently
  disarm the split. Not live in any renderer call sequence (all put
  StencilFunc first); fixed anyway.
- **Clear word — CORRECT by design, two caveats.** Packing
  (depth<<8)|stencil, inversion (GL 1.0 → word 0 = far under the
  flipped compares) and rounding verified against citro3d's GX fill
  path and the D24S8 layout; devkitPro's own GPU examples corroborate
  (all clear the combined word with depth 0). Caveats documented in
  the status doc: deferred clears read values at apply time; the
  combined hardware word means clearing depth rewrites stencil and
  vice versa (platform-forced; renderer never clears stencil alone).
- **PolygonOffset census (measured on Nate's pk3s):** 133 of 3,391
  retail shader defs (3.92%) use the keyword — 100 static level
  decals, 23 runtime marks, 4 shadows, 4 footsteps, 2 shield shells;
  renderer defaults factor −1 / units −2 (tr_init.cpp:1684-85),
  applied per-shader at tr_shade.cpp:2077.

**Fixes landed in the layer (all before shipping):**
1. fogEmit rewritten: 129 visibility-factor samples at k/128 packed
   as values+differences; buffer depths renormalised through the
   current glDepthRange before inversion (closes the caveat too);
   rebuild key = mode/density/start/end/near/far/persp/range; FOGLUT
   rebuild log line (values at entries 0/32/64/96/127).
2. jkaGLStencilFunc no longer clears stencilSeparate.
3. PolygonOffset units term emitted via the jkaClipRows z-row fold
   (clip.z += units·2⁻²⁴·w, gated on POLYGON_OFFSET_FILL); factor
   term stays recorded-only (needs per-fragment slope).
4. jkaGLTexEnvfv + GL_TEXTURE_ENV_COLOR added (REAL, 102nd entry
   point); BLEND's constant is settable for the first time.

**Build 9 (smoke9/, tag JKP2-M1STATE-178, CTR-P-JK09 /
0004000004A4B800, verified in-file):** six phases × ~4 s — P1 fog
corridor (LINEAR 8→32, near 1 far 60), P2 stencil in/out volume test
(tint where stencil != 0; the outside cube's silhouette must stay
clean), P3 clear-word probes (depth 0.20 shows / 0.30 hidden /
stencil 0xA5 shows), P4 precision chart at 60 units (gaps 0…0.05,
slow sway; theory ~0.0002 units/LSB), P5 coplanar decal A/B
(PolygonOffset(−1,−2) on the right cross only), P6 BLEND env-colour
A/B via TexEnvfv (black vs red). Each phase logs its expectation;
the layer's FOGLUT and split-pass lines corroborate. Card:
builds/test-card-build9.md. Hardware verdict is Nate's run — the
four scene-verifiable dispositions (fog, stencil, clear word,
env colour) close when his eyes confirm them.

---

## M3 — Ghoul2 characters in the world → Build 10 (Dec 4, 2026)

**Lane A census** (`phase2/m3-model-census.md`, parsed from Nate's
retail pk3s, no game data copied): Kyle GLM = 53 bones / 4 LODs /
82 surfaces, LOD0 2,920 verts / 2,948 tris, bone refs 1–10 per surface;
Reborn = 53 / 4 / 81, LOD0 2,318 / 2,878, refs 1–10. `_humanoid.gla`
21,376 frames shared by both. academy5's entity lump has exactly 3 NPC
entities and no Reborn: NPC_Kyle (-1372 -1112 672, yaw 90), NPC_Luke
(-1392 -1104 673, yaw 270), NPC_Player (custom-Jaden stand-in, no GLM —
not used). Idle = BOTH_STAND1 from `models/players/_humanoid/
animation.cfg`: first 14651, 2 frames, 20 fps.

**Lane A bring-up** (`m2/source/g2chars.{h,cpp}`): instances created
with the game's own idiom (G2API_InitGhoul2Model →
RegisterModel/RegisterSkin → G2API_SetGhoul2ModelIndexes →
G2API_GetBoneIndex("model_root") → G2API_SetBoneAnimIndex with
BONE_ANIM_OVERRIDE_LOOP, animSpeed = fps/20); the frame range is
parsed from the retail animation.cfg at runtime, not hardcoded
(compiled-in fallback = the verified retail values). Characters are
added as RT_MODEL ref entities every frame; Kyle/Luke stand at their
real BSP spawns, Reborn is staged beside Kyle (no spawn exists).
`ri.GetG2VertSpaceServer()` is NULL in the harness — render path
never touches it (collision/gore only); no collision APIs called.

**Lane B skinning** (rd-vanilla `tr_ghoul2.cpp`, **M3 PATCH 04**):
Phase-1 architecture tier 1 landed — optimised CPU path in
RB_SurfaceGhoul: per-surface bone matrices evaluated once
(EvalRender hoist; census says ≤12 refs/surface) instead of once per
vertex-weight; blend math copied line-for-line from stock (same
helpers, same 1-/2-/n-weight forms, normals from bone 0 as stock), so
output is identical by construction. Toggle cvar `r_g2SkinOpt`
(default 1); the harness alternates it every 10 s summary window so a
single log A/Bs stock vs optimised. Per-instance timing exported to
the harness (svcGetSystemTick brackets around G2_TransformGhoulBones
and the RB_SurfaceGhoul transform section; slots keyed by instance,
model filename exported per slot for attribution) → `G2COST` lines in
build10.log. LOD: retail G2_ComputeLOD (projected-radius distance
LOD) already active and untouched; the Phase-1 crowd-ranking (A2) and
half-rate far-skeleton (A4) layers are **stubbed-by-design** —
`G2Chars_CrowdLOD_Stub()` is called per frame and documented in
g2chars.h. Collide cache (A3) not applicable to a render-only harness.

**Build 10** (tag JKP2-M3GHOUL2-178, CTR-P-JK10 /
0004000004A4B900, verified in the CIA): Build 8's academy5 harness,
camera phase A = spawn pan 20 s (regression continuity), phase B =
NPC group (camera +(0,175,58) off the pair's midpoint, yaw 270 sway
±13°, pitch ~16° down). Builds clean first pass. Card:
builds/test-card-build10.md. **Hardware verdict pending Nate's run** —
eyes: trio visible/recognisable, feet planted, model textures sane;
log: G2CHAR created ×3, G2ANIM line, G2COST per character in both
skinopt modes, clean exit.

---

## Build 10 crash → Build 11: shared world-load stack overflow (Dec 4, 2026)

Build 10 died after `LOAD RegisterMedia_LevelLoadBegin(academy5)`
(build10.log + crash_dump_00000024.dmp). **Nate's correction: Build
8 crashed the same way, unreported** — its dump
(crash_dump_00000023.dmp, title JK08 verified in-dump) was uploaded
and symbolicated. **Both dumps are the same fault in every
particular**: PC = `RB_ExecuteRenderCommands` entry (tr_backend.cpp
:1604), faulting instruction its prologue `push {r4–r9, sl, lr}`;
LR = return into `R_LoadLightmaps` after `bl
R_IssuePendingRenderCommands` (tr_bsp.cpp:200); DFSR 0x805 (write,
translation fault); FAR = SP − 0x20. Full analysis:
`crash-analysis-build10.md`.

**Mechanism:** `R_LoadLightmaps` carries a 65,636-byte frame
(`byte image[LIGHTMAP_SIZE*LIGHTMAP_SIZE*4]` local). Its prologue
drops SP ~64 KB without a store; the next callee's push is the
first store into the unmapped page below the stack. The RSF's
`StackSize: 0x40000` is present in the CIAs' exheaders yet plainly
does not govern the stack these runs got (usable main-thread stack
is on the order of tens of KB). Frame census of the whole path:
R_SubdividePatchToGrid ~339 KB, ParseMesh 81,920 B, LoadLightmaps
65,636 B — worst nested chain ≈ 425 KB. The world has **never**
loaded on hardware (Build 7 died earlier, in R_InitShaders).
**Bonus bug, proven offline against the retail BSP:** FindSpawn
scanned classname→'}' for "origin", but academy5's
info_player_start lists "classname" LAST — the spawn was
unfindable by construction (Build 10's "SPAWN none found").

**Build 11** (tag JKP2-M3STACKFIX-178, CTR-P-JK11 /
0004000004A4BA00, verified in-file): harness-only fix — the engine
run moves to a worker thread with a **1 MiB stack** (threadCreate;
main thread pumps aptMainLoop and forwards quit; setjmp recovery
inside the worker), STACK watermark lines bracket the load,
FindSpawn scans the whole enclosing entity block. M3 content
unchanged (Kyle/Luke/Reborn, PATCH 04 A/B, G2COST). Card:
builds/test-card-build11.md. **Hardware verdict pending Nate's
run** — the log must show `LOAD LoadWorld(...) done` (never yet
printed), `SPAWN info_player_start at (-1408 272 728) angle 270`,
`G2CHAR created 3 of 3`, G2COST in both skin modes, clean EXIT.

**Build 11 verdict (Nate + build11.log, Dec 4, 2026):** STACK FIX
PROVEN — `LOAD LoadWorld(maps/academy5.bsp) done in 14608 ms`,
G2CHAR 3 of 3, G2COST flowing, 1,609 frames, EXIT CLEAN. But the
world renders WRONG (Nate: "red smeared texture on a static like
screen") and SLOW (cumulative 111.75 ms/f; instantaneous ~151 ms/f
in the NPC view vs ~22 ms/f on the pan). Full verdict:
hardware-verdict-build7.md (Build 11 addendum).

**Build 12** (tag JKP2-M3LADDER-178, CTR-P-JK12 /
0004000004A4BB00, verified in-file): two parallel lanes.
Lane A (m3-redsmear-audit.md) ranked the smear suspects and landed
a discriminating 4-phase ladder (8 s each: P-A r_lightmap,
P-B r_fullbright, P-C stock, P-D layer texcoord-set swap) +
STATELOG + LIGHTMAPDUMP. Lane B (m3-framecost-audit.md) PROVED
and FIXED the lanes' shared prime suspect: the GL layer passed
caller mip levels beyond the C3D-allocated chain to
C3D_TexLoadImage — 122 uploads (3,716 B) written past texture
allocations in linear heap at load; the layer now drops them
(gl_texture.c). Lane B also proved the frame is bimodal (22 ms pan
vs ~151 ms NPC view; skinning only ~15 ms of it, tris/drawsurfs/
uploads exonerated) and landed FRAMET section timing
(front/world/ghoul2/other/present/harness) to price the missing
~129 ms on hardware — prime suspect is GPU-bound overdraw paid as
a SYNCDRAW wait in `present`. Card: builds/test-card-build12.md.
**Hardware verdict pending Nate's run** — the log must show
LADDER/STATELOG lines, LIGHTMAPDUMP, FRAMET windows for both
camera phases, and the dropped-upload count; Nate's per-phase
eyes (A/B/C/D) name the smear stage if the fix didn't cure it.

**Build 12 verdict (Nate's photos + log, Dec 4, 2026):** STILL
CORRUPT — geometry/perspective correct, red/pink flat shapes, large
surfaces sampling as multicolour static. The mip-overflow fix did
NOT cure the picture. FRAMET verdict: the frame cost IS the Ghoul2
section (~126 ms in character windows; world ~7–9, present ~15) —
the SYNCDRAW hypothesis is dead. Full verdict:
hardware-verdict-build7.md (Build 12 section).

**Build 13** (tag JKP2-M3DIAG-178, CTR-P-JK13 /
0004000004A4BC00, verified in-file): four parallel lanes, THREE
proven fixes in one build. Lane A (m3-noise-hostcheck.md,
host-side): the layer's Morton/tile layout and mip content are
bit-exact, but PICA200 GPU_RGBA8 texels are [A,B,G,R] in memory and
convertPixels fed GL [R,G,B,A] — every texel read R=255 (the red
smear), G/B swapped, A=red channel (alpha speckle); convertPixels
now emits the reversed order (RGB565 path unaffected). Lane B
(m3-ghoul2-flush-audit.md): the missing ~110 ms is a SUBMIT STORM —
without GL_EXT_compiled_vertex_array the renderer takes the strip
path, whose continuation rate on the real .glm triangle lists is
ZERO (simulated: 1.000 submits/triangle over 8,538 tris) → ~7–8k
3-vert submits/frame at ~10–16 µs each; the extension is now
advertised (layer capability string + harness gate; proc addresses
were already wired to the bookkeeping stubs) so R_DrawElements
issues one DrawElements per stage. Lane B side finding (source-
proven, also fixed): bound-texture names live outside JkaState, so
texture-only changes never re-triggered emitState — the only
C3D_TexBind caller — and draws sampled the previous texture; the
submit change test now includes both units' bound names
(gl_core.c). Instrumentation: TEXSUM checksums (first 20 textures
>=128²: converted/staged/caller-L1 FNV-1a), FRAMET Ghoul2
sub-sections (g2surf/g2flush/wflush) + layer submit census
(lsub/lemit/lvert/lemitT/ldrawT); ladder retained for phase
attribution; log path corrected to build13.log. Card:
builds/test-card-build13.md. **Hardware verdict pending Nate's
run** — P-B colours are the money check; FRAMET's lsub(g) should
read ~54 (was ~7–8k submits) and the character windows should
collapse toward the pan's ~22 ms.

**Build 14** (tag JKP2-M3FETCH-178, CTR-P-JK14 /
0004000004A4BD00, verified in-file): two lanes off Build 13's
partial fix. Lane A (m3-noise2-lane-a.md): the surviving floor
noise is tex 2097 = textures/rift/floor1b (BSP face->shader trace
+ STATELOG tc-range union + creation order, three-way proof);
host reproduction through the current layer code recovers every
level L0-L5 at 100.00% — texture layer EXONERATED, fault is at
GPU sampling time. Flagged anomalies resolved: 2052-2054 are the
never-bound RECTANGLE_ARB images (dead), 2133 never bound by the
floor batch, the 2108==2048 pointer alias is real but its victim
is *default (freed-block reuse), not the floor — logged as a live
hazard for a future lane. Lane A also widened TEXSUM (gate 20->64,
caller checksums for every level) so 2097 is covered on device;
host-expected conv L0 74e640da / staged0 68edf9ce. Lane B
(m3-flush2-lane-b.md): g2flush's missing ~90 ms is the per-index
fetchVertex loop in gl_draw.c — 9 non-inlined fetchComp calls per
vertex + a vdiv per colour component, OUTSIDE lemitT/ldrawT
(source + Build 13 ELF disassembly); fast path detects the tess
layout per call and copies directly (colour via 256-entry i/255
table), generic path retained; host timing 152->29 ns/index,
output bit-identical in 4 layout cases; new FRAMET counters
lfetchT/lfetchFast% + a SHADE section. Zero-copy submission
evaluated and BLOCKED (tess lives in .bss, not GPU-mappable;
documented). Coordinator: FLOORDIAG in texApplyParams forces tex
2097 to the layer's non-mipmap configuration for this run only —
floor clean/changed => LOD-past-chain; floor identical => tc/TEV.
Expected: g2flush ~109 -> ~30-40 ms, character wall ~154 ->
~80-90 ms. Card: builds/test-card-build14.md. **Hardware verdict
pending Nate's run** — the floor photo is the experiment's readout;
FRAMET's lfetchT/shade lines print the true post-fix split.

**Build 15** (tag JKP2-M3FLOOR-178, CTR-P-JK15 /
0004000004A4BE00, verified in-file: title id + product code in the
CIA, FLOORLOG/TEXLIVE/LOADSTAGE strings in the ELF, FLOORDIAG
string absent): the floor hunt's endgame + Nate's load bar. The
elimination chain is now closed on paper (full table in
m3-floorhunt-build15.md): TEXSUM proved the staged bytes, the span
analysis proved the allocation (2097 contiguous, no overlaps; the
only overlap in the set is the known 2108==2048 reuse), forensics
confirmed a single creation line and no promote for 2097, and —
the last fetch suspect — STATELOG's tc ranges are computed from
the SUBMITTED JkaVertex array (gl_core.c stateLogSubmit), so the
fetched texcoords for the floor batch are proven exact on device;
the brief's "walls are in-range" premise was also wrong (296/316
temple faces have out-of-range st). What no build had ever read
back: the C3D_Tex STRUCT fields at draw time (citro3d's
C3Di_SetTex builds the texture register block from exactly those
fields — data/dim/param/border/fmt) and the texture MEMORY at
draw time. Build 15 reads both back and ships the fix candidate
for the struct half: (1) jkaTexReassert — emitState rewrites every
bound texture's GPU-visible C3D_Tex fields from the layer's own
records (dataPtr + per-level upload records, new in JkaTex)
immediately before C3D_TexBind; (2) FLOORLOG pre/post struct dumps
for tex 2097 + control 2098 at every ladder phase; (3) TEXLIVE
in-place per-level checksums vs the upload record. FLOORDIAG
removed (LOD exonerated in Build 14; 2097 back to stock mipmap).
Plus LOAD PROGRESS (Nate, Dec 4): LoadScreen() draws a stage bar
through the GL layer at RunBuild's real stage boundaries
(16/24/32/40/48/88/94/100 — LoadWorld is the 48->88 long pole),
LOADSTAGE lines in the log; the no-config-swap rule from the same
feedback already holds for JK (map compiled in, no config file).
Card: builds/test-card-build15.md. **Hardware verdict pending
Nate's run** — the floor photo is the verdict; the FLOORLOG
pre/post pair + TEXLIVE lines name the field or clear the struct
and memory for Build 16 (decision table in
m3-floorhunt-build15.md).

**Build 15 verdict (Nate's photo + build15.log, Dec 4, 2026):**
FLOOR STILL STATIC — corridor photo: yellow trim band renders
across the floor, walls clean, floor surface still multicolour
static. FLOORLOG pre == post == record for tex 2097 AND control
2098 (data/fmt/size 262144/dim 256x256/wrap REPEAT/REPEAT/
maxLevel 5/allocLevels 6); TEXLIVE MATCH on all levels L0–L5
for both textures. Mechanisms (A) struct disturbance and
(B) memory stomp are both DEAD — the fault is downstream of
texture memory (GPU sampling / register block / TEV), Build 16
territory. LOADSTAGE lines present (load bar worked log-side).
FRAMET character windows consistent with Build 14 (wall ~78–85,
ghoul2 ~52–55, g2flush ~35). Clean run: LoadWorld done
(17,535 ms), 1,643 frames, EXIT CLEAN. Full verdict:
hardware-verdict-build7.md (Build 15 section).

**Build 16** (tag JKP2-M3FLOOR-178, CTR-P-JK16 /
0004000004A4BF00, verified in-file: title id + product code in the
CIA, build16.log path + LOADSTAGE/STATELOG strings in the ELF):
the LoadScreen tex2d fix + the indexed unique-vertex perf
candidate. Night-shift F2 (night-shift-floor-tex2d.md) convicted
Build 15's load bar: LoadScreen disabled GL_TEXTURE_2D on both
units for its own draws and restored neither, and nothing else in
the engine re-enables it — so unit0 tex2d stayed 0 all run, TEV
stage0 went passthrough, the floor diffuse was never sampled, and
Build 15's floor verdict was VOID. Build 16's LoadScreen saves
each unit's tex2d enable before its draws and restores it after
(m2/source/main.cpp; saveTex2d0/saveTex2d1 in the ELF). F3
(night-shift-floor-attrib.md) audited the TEV + vertex-attribute
path and EXONERATED the layer — no layer bug convicted there, so
no F3 fix is carried in Build 16. F3's one residue is Build 17's
first item (instrumentation, not a fix): STATELOG's identical
tptr[0]==tptr[1] alongside differing tc ranges is arithmetically
impossible via the fetch paths — a client-pointer bookkeeping /
log-attribution question (Build 12's log had DISTINCT tptrs);
Build 17's STATELOG should print clientActiveUnit +
texCoordArray[u] + the fetch path taken. Also in:
perf candidate 1+3 (gl-layer, host-verified bit-exact) — indexed
unique-vertex submission + fetch force-inline/single-unit +
fetch-direct-into-VBuf, default ON, harness A/B-alternates
indexedOpt per FRAMET window. FLOORLOG/TEXLIVE + bind-time
re-assert retained as witnesses. Completion-lane catches before
push: the RSF still read Build 15 / CTR-P-JK15 (UniqueId was
already 0x4A4BF) and BUILD_NUMBER in main.cpp still read 15 —
both corrected and the CIA rebuilt, so the shipped binary
self-reports BUILD 16 and installs in the JK16 slot. Card:
builds/test-card-build16.md. **Azahar verification (plain Azahar,
CIA-install route per night-shift-azahar.md): PASS on the fix's
proof** — evidence-20261204-082649 (420 s run) and
evidence-20261204-083555 (300 s run, final binary): LOADSTAGE
16→100% complete, ladder P-A→P-B→P-C→P-D cycles and repeats,
and every STATELOG floor batch shows `unit0 boundTex=2097
tex2d=1` (32 tex2d=1 lines, ZERO tex2d=0 in the final run's
1,730-line build16.log) — the exact line Build 15 showed as
tex2d=0. The 420 s run also closed clean (SUMMARY frames=5752,
EXIT clean); the 300 s run's log ends mid-cycle (START keypress
missed the window, a known Azahar screenshot/focus quirk — no
guest error). **Hardware verdict pending Nate's run** — P-B
(≈40–48 s, diffuse-only) floor photo is the first honest floor
test; FRAMET's indexedOpt on/off windows price the perf
candidate.

**Build 16 verdict (Nate's build16.log, Dec 4, 2026):** CLEAN
RUN — LoadWorld done (17,540 ms), G2CHAR 3 of 3, LOADSTAGE
16→100%, 1,463 frames, EXIT CLEAN, no FATAL/LEAK/DIFF in 1,707
lines. NO floor photo this round — the eyes verdict is still
open. Full verdict: hardware-verdict-build16.md. FLOOR
(log-side): FLOORLOG pre == post == record for tex 2097 AND
control 2098 at all 10 STATELOG sample points (P-A ×3, P-B ×3,
P-C ×2, P-D ×2) — the Build 15 bind-time re-assert is a proven
NO-OP on hardware (nothing disturbs the struct between upload
and draw); TEXLIVE MATCH on all levels L0–L5 for both textures
(2097 checksums identical to Build 15's run); STATELOG unit0
tex2d=1 + texCoordArray=1 in 10/10 samples, ZERO tex2d=0 lines
in the whole log — the LoadScreen tex2d regression is fixed on
hardware, not just Azahar. Unit1 in P-B binds tex 2050 (the
*whiteImage record-only item, not a suspect). STATELOG tptrs
distinct in every sample (0x33a870 / 0x33c7b0) — the F3
identical-tptr anomaly does not recur. Hunt state: every
layer-controlled input (struct, memory, binds, enables, fetched
tc ranges) verified correct at submit time on hardware; the
sampled picture itself is undecided until Nate's photo — if it
still shows static, m3-floorhunt-build15.md's decision-table
row three fires (register-level / GPU-side sampling state
beyond the C3D_Tex struct). PERF: the indexed candidate is
PROVEN on hardware. Clean character windows (lvert(g)=23,925
unchanged in all): indexedOpt ON (n=3) vs OFF (n=2) — wall
61.07 vs 82.01 (−20.94), ghoul2 32.05 vs 55.55, g2flush 15.05
vs 36.17 (−21.13), ldrawT 2.20 vs 14.75 (−12.55, beat the
plan's price), lfetchT 9.03 vs 17.79 (−8.76; plan priced
≈4.6–6 — per-unique cost ≈1.29 µs is the residual), lfetchUniq
6,981 vs 24,899 at lfetchFast=100%. Vs Build 14 clean mean:
wall 74.07 → 61.07 (−12.99; character view ≈16.4 fps vs ≈13.5).
CONFOUND on record: r_g2SkinOpt flips in lockstep with
indexedOpt, so the g2surf delta (−2.36) belongs to the skin
A/B, not the indexed path — attribution is by section, not by
window. UNEXPLAINED: present rose in ON windows (18.81 vs
13.46, +5.35) — SYNCDRAW/GPU meter, view-dependent or real,
this log cannot say; it clawed back ~a quarter of the CPU win.
Pan floor unchanged (20.88 vs Build 14's 20.31).

**M4-2 (tag M4BOOT2, UniqueId 0x4A4C1) — Dec 4, 2026:** the four
convicted items from the M4-1 hardware-verdict investigation,
nothing speculative. Full record: phase2/m4-2-impl.md. (1) Texture
row flip implemented ONCE in the layer's staging path — new shared
`uploadStagedLevel()` helper in gl_texture.c serves texBuild, the
TexImage2D caller-mip path, and the TexSub re-upload; rows reversed
at staging time only, CPU copies stay in caller order. Gated by
`JKA_GL_FLIP_UPLOAD_ROWS` (default 0 in jka_gl_internal.h), defined
ONLY by the M4 build (build-m4-2.sh passes it to the gl-layer make
via the new empty-by-default `JKA_GL_EXTRA_CFLAGS`; m4/Makefile
M4DEFS carries it too) — harness builds bit-unaffected; one init
log line when compiled in. jkaClipRows/viewport/client code
untouched. (2) TexSubImage2D implemented for real in gl_texture.c
(stub removed from gl_stubs.c): merge into the retained level-0 CPU
copy (partial rects OK), full level-0 re-upload through the staged
C3D_TexLoadImage path; level != 0 / no copy = log-once + count +
drop. Counters in the M4 frame report (`texSubApplied=`).
(3) HLog serialised through a std::mutex (console + SD atomic per
line). (4) Labels instrumentation ONLY (labels still open, font
path exonerated): client_boot arms CLIPLOG+STATELOG one-shot at
MENU REACHED with a `M4 LABELS-PROBE ARMED` marker.
**Azahar verification (plain Azahar, CIA-install route, isolated
scratch/azahar-m4, display :96): PASS all five gate criteria.**
Run 1 (evidence-20261204-145702): Com_Init complete, MENU REACHED
(frames=300), flip line at log line 6, probe captured a 4-vert
full-screen quad (unit0 boundTex=2050, tc [0,1]²), ZERO stub
lines, TexSubImage2D applied climbing to 4,920 / dropped=0 (frame
reports 4575→4738→4902); START key missed (known focus quirk).
Run 2 (evidence-20261204-150429): MENU REACHED again,
texSubApplied=9367 dropped=0 at frame 9,485, START landed —
`M4 EXIT requested frames=9493`, `GL layer shutdown done`,
`JKA3DS tag=M4BOOT2 EXIT clean`. NO orientation verdict from
Azahar (present path unreliable for orientation, per M4-1) —
hardware decides via builds/test-card-m4-2.md: splash upright?
video animating? yellow bar tracks video or frozen? labels
visible? button text upright?

**Build M4-2 hardware verdict (Nate's photo, Dec 4, 2026):**
Evidence is Nate's hardware photo
(`~/workspace/user/files/30D82D01-DDDA-43D9-946F-C00CACAD1833-photo-4BD2BBED-3D8C-4E58-ADF2-7E16B988D1F6.jpg`);
this run's `m4boot.log` has not arrived — the photo's bottom
screen carries the counters. Full verdict:
hardware-verdict-m4-2.md. ROW FLIP FIXED on hardware — the upright
image is menu/splash.jpg drawn once by R_Splash (rd-vanilla/
tr_init.cpp, R_Init → WIN_Present), image-content match exact
including the legal fine print at the bottom of the photo. Flip
scope: proven for static image uploads through the shared staging
helper (uploadStagedLevel); TexSubImage re-uploads share that
helper so the cinematic flips identically BY CONSTRUCTION, but
the videologo window is not visible in the photo, so the
cinematic's on-screen orientation is not directly witnessed;
harness/world builds do not compile the flip in (macro off) —
world-texture orientation remains an open harness question, NOT
settled by this photo. **CORRECTION to the earlier record: tex
2056 (M4-1 log) is the SPLASH downscaled to 256×256 by the
layer's MAX_TEXTURE_SIZE=256, NOT "the RoQ cinematic scratch
image" as the M4-1 investigation claimed.** TexSubImage2D LIVE
on hardware: bottom-screen counters texSubApplied=5040,
texSubDropped=0, frames=10,027 at fps=15.3, state=1 — the menu
background cinematic (videologo shader = videoMap video/ja01,
drawn in the background_video item's 256×256 centre window)
updates continuously; the repeating "ENG HACK: approxmimating
cinematic for Rage Pro or Voodoo" line is RoQ_init's notice
(maxTextureSize<=256 clamp), prints per cinematic (re)open.
CONSOLE MUTEX FIXED: the bottom-screen log is fully legible,
zero interleave garbling (contrast the M4-1 photo). BUT the
screen is still the SPLASH, not the live menu: the menu IS
running (MENU REACHED state=CA_DISCONNECTED keyCatchers=0x2;
~17–19 submits/frame in Azahar reports, consistent with the full
main.menu item census), yet NONE of main.menu's
WINDOW_STYLE_SHADER art items reach the screen (background
gfx/menus/main_background, ring, centerwindow, leftwindow,
rightwindow, background_text/_b side strips, starwars logo,
background_video window) — the once-presented R_Splash frame
shows through everywhere the menu doesn't draw. TEXT RENDERS AS
SOLID SLABS: EXIT is a solid yellow slab at native resolution
(glyph quads merged, only vestigial seams); the small yellow
artifact overlapping the splash's "KNIGHT:" colon is the
CONTROLS button text at its authored rect. Mechanism localised:
the menu fonts carry glyph coverage ENTIRELY in the texture
ALPHA channel (anewhope.tga pixel census: empty texels
(0,0,0,0), glyph texels (255,255,255,coverage)) — that coverage
is not reaching the framebuffer in the layer's text path;
convertPixels is exonerated (RGBA8 path preserves alpha; 565
only for caller-packed uploads); remaining suspects UNCONVICTED
(TEV alpha combine for these draws, blend-factor translation,
vertex-alpha handling, or the bound texture at glyph submits) —
they go to the M4-3 census. LABEL POSITIONS: NO global UI
offset — against ui/main.menu ground truth (assets1.pk3), EXIT
(rect 255 444 130 24) sits exactly at its authored bottom-centre
position, the CONTROLS slab overlays its authored rect
(456 212 130 24), NEW/LOAD/SETUP share rows y=212/310; the
earlier "labels cropped at the bottom edge" read conflated EXIT
+ the splash's own fine print — the labels problem is the
text-rendering problem, not positioning (draw order note:
SCR_DrawScreenField draws UI over the state field; the splash
persists only because the art items don't draw). YELLOW BAR:
NOT CONVICTED — the wide yellow bar under the logo (menu space
≈ x 107–588, y 293–336) is NOT the button_glow texture
(gfx/menus/menu_buttonback.jpg is a dark-BLUE gradient, wrong
colour and shape), NOT splash content (menu/splash.jpg contains
no yellow element), NOT RoQ content (all 14 RoQs frame-scanned:
openinglogos = LucasArts/Raven logos, ja01 = planets,
ja02–ja12 + jk0101_sw = story/crawl — none matches), NOT
jediacademy.tga content (2-line lockup, no bar); it shares the
text colour family (forecolor/descColor 1 .682 0) and spans the
LOAD/SETUP row band (buttons y 310–334, undertexts y 292–317)
but is continuous across the centre where no item exists —
identity deferred to the M4-3 census. Also unidentified: the
small picture-like object at the top-left of the photo matches
NO main.menu item rect (uis.debugMode debug text is gated off;
reflection and a misplaced videologo draw are both unproven) —
the census will catch it if it is a submit. **Next step: the
M4-3 full-frame submit census** (pointer: hardware-verdict-m4-2.md
§§4–7 / Open items).

**M4-3 (tag M4BOOT3, UniqueId 0x4A4C2) — Dec 4, 2026:** full-frame
SUBMIT CENSUS build. M4-2's labels probe failed by design: its
one-shot CLIPLOG/STATELOG arms were consumed by the frame's FIRST
submit (the fullscreen background quad) in the Azahar run and, by
construction, in Nate's hardware run — no art/glyph submit was
ever captured. M4-3 replaces it with a census. Full record:
phase2/m4-3-impl.md. (1) gl_texture.c gains `jkaTexDebugMean()` —
mean colour of a texture's retained level-0 CPU copy (every 97th
texel; RGBA8 [A,B,G,R]→GL order, RGB565 5/6/5). (2) gl_core.c
gains the census arm `jkaGLDebugArmCensus(n)`: while armed, every
submit logs one line — idx, vert count, menu-space rect (verts
through jkaClipRows, same math as clipLogSubmit), unit-0 texture
name/size/mean, verts[0] colour, tex2d/texEnv/blend/alpha/depth
state — then CENSUS DONE. Inert unless armed; harness builds
unaffected. (3) client_boot arms `jkaGLDebugArmCensus(80)` at
MENU REACHED with the `M4 CENSUS ARMED` marker. Flip gate
unchanged (hardware-proven). **Azahar verification (plain Azahar,
CIA-install route, isolated scratch/azahar-m4, display :96): PASS
gate criteria.** Evidence-20261204-163259: Com_Init complete,
MENU REACHED (frames=300, fps=14.1), flip line at line 6, 80
CENSUS lines perfectly periodic at **17 submits/frame**, CENSUS
DONE submits=80, texSubApplied=5689 dropped=0, 5,766 frames at
~16 fps, no FATAL/EB-ERROR; START missed (known focus quirk,
M4-2 run-1 precedent — kill-ended log accepted).
**Census convictions (Azahar submit stream; hardware census is
the same build's payload):** (a) ALL shader-art submits are
present every frame with real textures + sane state — bands,
fullscreen dark-blue layer (tex 2090, mean a=0.812), window glow
stack (mean alphas 0.076/0.039), centre halves, right panel ×3,
gold corner item + additive fade pass; video window = tex 2056
at (107,150)-(448,342). The client/draw-list is EXONERATED —
the art loss is at/below emit/sample. (b) ALL text is one batch:
168 verts, rect (19,52)-(350,440), font tex 2083 256x128 with
mean RGB (1,1,1) / mean alpha 0.124 IN THE RETAINED CPU COPY —
alpha-carried coverage survives into the layer; col0 honest
white-grey, blend SRC_ALPHA/ONE_MINUS, MODULATE, aTest off.
Slab fault is BELOW submit (emit/texenv/sampling). (c) NO submit
matches the yellow bar rect (107,293)-(588,336) or carries yellow
there — the bar is NOT a menu draw item; only candidates are
video-texture content (x≤448) or a present-stage artefact; the
bar's reach to x=588 stays UNPROVEN. (d) NO submit at the
top-left object ≈(11,9)-(61,65) — that area is only covered by
the top band, the fullscreen submits, and the glyph batch union;
no dedicated item exists in the draw stream. Hardware decides
the rest via builds/test-card-m4-3.md (one menu photo + START
exit + sdmc:/jka/m4boot.log — the census is the payload).

## M4-3 fold-in: ABI flag-day + frozen identity (Dec 4, 2026)

- Programme-support ABI audit caught JK's live `-fno-short-enums`
  hazard at the savegame boundary (1-byte enums DWARF-proven in the
  shipped objects; whole-struct save writes vs the 4-byte-enum
  desktop fixture). Flag added to `m4/Makefile` + all 8 harness
  Makefiles, full rebuild. DWARF verification: `q_shared.o` all
  enums byte_size 4 (EPointType 1 -> 4); `ojk_saved_game.o` zero
  1-byte enums. Landed before savegames are supported — nothing
  live invalidated.
- FBI-alignment audit: M4 title identity FROZEN at UniqueId
  0x4A4C2 / CTR-P-JKM4 (title 0x0004000004A4C200). Build number
  now rides in the CIA version field; the shipped makerom binary
  drops -ver's minor/micro fields (empirical: 1072->1024, 48->0),
  so the number rides in the major field: M4-3 = -ver 3072.
  Shipped CIA parsed back: title 0x0004000004A4C200, version
  3072 -> 3.0.0. Detail: phase2/m4-3-impl.md.

## M4-4: menu fixes + art arms + classes 13/44/62 (Dec 4, 2026)

- Fix build for the M4-3 verdict (tag M4BOOT4, CIA parsed back:
  title 0x0004000004A4C200, version 4096 -> 4.0.0). (1) Yellow
  bar: host presents ONE clean cleared frame at MENU REACHED —
  the loadscreen's 88% fill residue cannot survive it. (2) Font
  slab (textslab §7.1): NoMip demote branch in texParamCommon;
  the rebuild (texBuild(t,0) from the retained CPU copy) is
  DEFERRED to first bind in jkaTexReassert — the synchronous
  form panicked gxCmdQueueAdd (svcBreak) at texture 2086 in the
  first Azahar gate by doubling load-storm GX traffic;
  single-level textures just drop the flag. (3) Art arms per
  artabsence §7, host-sequenced at menu entry: CENSUS2
  emitted-state logging (40), depth kill (B), emit-everything
  (C), submit-#6 isolation (D), cinematic TexSub freeze on tex
  2056 (E, §9b corner block).
- Fold-ins: class 13 (FrameBegin return tested + idempotent;
  WIN_Present double-begin removed), class 44 (exit teardown
  skip-on-park via g_m4ExitParked — SKIPPED lines parked,
  begin/done brackets unparked; join unchanged by design),
  class 62 (libjkagl.a now an ELF prerequisite in all six
  consumer Makefiles).
- Azahar gate PASS: menu reached, clean frame logged, census
  80 + CENSUS2 40 done, arms B–E sequenced, freeze counted
  1025 frozen uploads on tex 2056, texSubDropped=0, no fatal.
  Standing caveat: injected START still doesn't land a guest
  exit under Azahar (M4-3 precedent) — exit verdict is
  hardware's. Detail: phase2/m4-4-impl.md; card:
  builds/test-card-m4-4.md.

## M5 rung 0: CM collision + zone probe (Dec 4, 2026)

- Rung 0 of the M5 plan built on the post-flag-day M4-4 tree
  (precondition re-verified by DWARF: q_shared.o enums all 4 B,
  EPointType 4; ojk_saved_game.o zero 1-byte enums; the rung-0
  build's own objects re-checked after the build).
- New platform3ds/cm_probe.cpp: after Com_Init, the real client's
  CM_LoadMap loads t1_inter (checksum 1253122924), CM_ClearMap,
  then academy5 (checksum -761081992, signed print), each followed
  by a zone_details dump. No server, no map command, no game/
  cgame, no savegame contact. Tag M5CM0, frozen identity
  0x4A4C2 / CTR-P-JKM4, CIA TMD parsed back: version 5120 -> 5.0.0.
- Azahar Gate 0: PASS with two notes (evidence-20261204-193548-m5).
  Zone peak 41,245,184 B (39.33 MB, ~22% of the 178 MB grant) at
  menu + both CM loads; live zone after academy5 26,045,041 B.
  academy5 entity bytes 5603 by strlen vs the gate's 5604 lump
  length incl. trailing NUL — verified byte-exact against the
  retail BSP in assets0.pk3, measurement difference only. No
  EXIT clean line: START injection missed under Azahar again
  (known focus quirk, M4-3 precedent — hardware card's payload).
- Current-rules compliance audited in phase2/m5-0-impl.md: RSF
  804MHz/L2/Core2-access/178MB; top target native 400x240 with
  WIN_Init reporting the same mode (no downscale); bottom =
  native console surface. Detail: phase2/m5-0-impl.md; card:
  builds/test-card-m5-0.md.

## M4-5 — demote-rebuild conviction build (Dec 4, 2026)
- Root cause (static, citro3d disassembly): demote rebuilds fire
  mid-frame; for VRAM destinations C3D_TexLoadImage QUEUES a
  GX_TextureCopy that reads its source later — and
  uploadStagedLevel free()d the staging buffer on return. Every
  demoted texture's VRAM upload read freed, immediately-reused
  heap = gold noise. Fix: the retire list (staging + replaced
  C3D_Tex destroyed >=2 frames after the retire, ticked from
  BeginFrame). Discriminators in the same build: DEMOTECHK
  destination readbacks (2083/2056, immediate + deferred) and a
  frame-sequenced DEMOTE-OFF A/B arm (phase A = M4-3 behaviour,
  phase B at menu frame 30 = fix path).
- Audit fold-ins bounded by the gate: cap 1024 + picmip 0 died
  in Azahar pre-menu (40.4 MB level-0 pixels, linear heap
  exhausted, 16 MB zone alloc fatal) -> ships cap 512 + picmip 1.
  ETC1 and CPU-copy removal explicitly out of scope (impl §5).
- Exit ladder completed (parked signal logged at fire time;
  worker names the exit trigger). New JK icon in the CIA
  (extracted, md5-verified). Version 5.0.0 — COLLIDES with
  M5CM0's 5.0.0 on the same title; flagged in m4-5-impl.md §8.
- Azahar gate round 2 PASS (boot/menu/arms/phases/DEMOTECHK, no
  panic; evidence-20261204-210655). Azahar readbacks read DIFF
  under its divergent texture storage — the conviction is the
  hardware run's, by design. Built in a tree copy (m45-build-
  tree/) because the shared tree moved to M5B1 mid-task;
  provenance in m4-5-impl.md §9a. Card: builds/test-card-m4-5.md.
- M5 rung 1 (M5B1): jagame+cgame+icarus+Ratl/Ravl/Rufl static
  link (302 objects; 9 collisions, all renamed jagame-side only —
  list in m5-1-impl.md), dispatch seams live (dllEntry/vmMain
  bind at ELF-exact addresses, vmMain = cgame's cg_vmMain),
  baked +map academy5 + MAP watchdog + CG_S_REGISTERSOUND
  counter. Gate 1 FAIL on the gate's budget rule: the load dies
  at cgame precache on Z_Malloc 16777216 (TAG_TEMP_WORKSPACE);
  failure dump = zone live 18.60 MB / peak 39.33 MB (peak
  byte-identical to rung 0). Diagnostic run convicted LoadJPG's
  width*height*4 workspace; no asset in the pk3s explains a
  2048x2048 decode — filename + mallinfo diagnostic is the named
  next step. No hardware card. Quiet screens landed (Nate's
  rule): HLog is SD-only, bottom screen = one HStatus line +
  the loadscreen LOAD line; SD log census verified unchanged.
  TMD still reads 5.0.0 (makerom drops -ver minor/micro).

## M4-6 — the sentinel discriminator (Dec 4, 2026)
- Built per hardware-verdict-m4-5.md §8 in a tree copy
  (scratch/m46-build-tree; M4 configuration restored from
  repo-push staging, M4-5 §9a method). Three sentinel arms, one
  identical 64x64 position-pattern (R=x*4, G=y*4, B=8px checker):
  CONTROL (synchronous upload under a closed frame), DEMOTE-VRAM
  (the exact demote path into VRAM), DEMOTE-LINEAR (same demote,
  rebuild force-routed to a linear destination). Readbacks at
  +1/+2/+10/+60 presents with classification (zeros%, landOff,
  srcOff, cross, first16); quads drawn last every frame at fixed
  positions (white/red/green borders). Retire list KEPT
  (exonerated, and the discriminator rides the exact M4-5 path);
  DEMOTECHK live; exit ladder untouched; console as M4-5.
- Azahar gate PASS (isolated azahar-m6 dir): MENU REACHED,
  SETUP x3, TRIGGER AGREE x3 (linear arm's storage=linear
  confirmed), all boundary readbacks, quads on screen, START
  exit clean, zero FATAL. Azahar readbacks: DEMOTE-LINEAR
  MATCH@+1; VRAM arms DIFF with zeros=100% (Azahar's known
  VRAM-readback divergence; the photo question is hardware's).
- ANALYTICAL RESULT (impl §4a): the verdict's 0x9dc5 caveat is
  resolved without hardware. FNV-1a of an all-zero buffer whose
  length is a multiple of 2^14 ends in 0x9dc5; computed all-zero
  FNVs match ALL THREE observed dest checksums EXACTLY (16 KiB
  38699dc5, 512 KiB 6abc9dc5, 1 MiB 545c9dc5). M4-5's hardware
  readbacks were all-zero buffers, full extent: the queued
  copies did not land at the recorded VRAM addresses. The
  readback mechanism is acquitted; the open question is now
  only whether the GPU samples the pattern from elsewhere
  (photo) or the copies land nowhere (photo black/wrong).
- CIA builds/jka3ds-M4BOOT6.cia (1,397,184 B, md5
  0a03f0d3bbdc8511865a896d0f8c2da0): frozen title
  0x0004000004A4C200, TMD version parse-back 6144 = 6.0.0
  (clears the 5.0.0 collision), JK icon verified embedded.
  Card: builds/test-card-m4-6.md. Push staged at
  ~/workspace/repo-push/jk-m4-6.paths (14 paths), NOT pushed.
  The four gl-layer files were copied back to the shared tree
  (purely additive diffs); the m4/ M4-6 configuration lives in
  the build tree + staging set.
- 2026-12-04 M4-7 (clamp / integration source — NO separate test
  build, per Nate's change of plan): the cheat-sheet audit's fix.
  The demote branch, demotePending + the deferred-demote design,
  DEMOTECHK, the M4-6 sentinel section, the A/B switch and
  jkaForceLinearOnce are DELETED; texParamCommon's MIN_FILTER arm
  no longer rebuilds in either direction; jkaTexReassert's
  maxLevel write is the audit's clamp (0 for non-mipmap filters,
  allocLevels-1 otherwise) — the only maxLevel write in the file.
  Retire list stays (upload-path users only). gl_texture.c
  1,816 → 1,322 lines. Deliverable = phase2/m4-7-clamp.patch
  (5 files, applies cleanly to the shared tree, verified) +
  phase2/m4-7-impl.md (removal list, grep evidence, gate
  evidence, integration instructions) for the M5 rung-1 crew to
  ship inside their build. Azahar gate (isolated azahar-m7,
  evidence-20261204-233229): MENU REACHED; 76 CLAMP lines incl.
  bind-time pins for tex 2083/2056 on their load-time data
  pointers; ZERO rebuild-machinery lines; census arms B–E
  complete; START exit clean; zero FATAL/panic. Gate-vehicle CIA
  builds/jka3ds-M4BOOT7.cia (TMD 7168 = 7.0.0, md5
  f6fbe2fb5d4b83e72377d17c677068f0) is UNPUBLISHED — Nate will
  never be asked to install it; no test card. The falsifiable
  prediction (clean art + crisp text in one configuration) rides
  the rung-1 build's first hardware card. Push staged at
  ~/workspace/repo-push/jk-m4-7.paths, NOT pushed. NOTE: the
  shared tree's gl-layer files are deliberately UNMODIFIED — the
  patch is the vehicle, so the snapshot does not diverge from
  what the rung-1 crew integrates.
