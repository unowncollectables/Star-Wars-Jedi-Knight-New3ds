# GL Layer — Implementation Status (Lane B, Spike A first working version)

Authoritative disposition table for every entry point in `include/jka_gl.h`
(+ the platform seam in `jka_gl_platform.h`). Dispositions:

- **REAL** — behaviour implemented end-to-end.
- **RECORDED-emitted** — recorded in shadow state, emitted to the GPU at draw time.
- **RECORDED-not-emitted** — recorded in shadow state; emission pending or by-design bookkeeping.
- **STUB-LOGGED** — named log-once stub; never silent.
- **DEAD** — dead-by-capability (scope §3.2); log-once "capability leak" if ever called.

Amended dispositions from Lane A's M0 audits (`docs/m0-audits.md`) are applied
and marked **[audit]**.

**Counts: 102 entry points — REAL 58 · RECORDED-emitted 17 ·
RECORDED-not-emitted 7 · STUB-LOGGED 10 · DEAD 10.**
(M1 added `jkaGLTexEnvfv` as a REAL layer extension, +1 REAL.)

Build: `make` in this directory produces `build/libjkagl.a` (ARM11,
armv6k hard-float, `-O2`), zero errors, zero warnings. The picasso vertex
shader (`shader/vshader.pica`) is assembled into the lib by the same
Makefile (picasso → bin2s). `make hostcheck` also passes (host gcc,
`JKA_GL_NO_BACKEND`; two benign unused-function warnings in the
host-only texture path).

## Log / platform

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGL_SetLogFn` | REAL | Default hook writes to stderr. |
| `jkaGL_Log` | REAL | vsnprintf into the hook; used by every stub/log-once site. |
| `jkaGL_PlatformInit` | REAL | Resets all layer state; backend creates citro3d context + 400×240 top-screen target, RGBA8 + DEPTH24_STENCIL8. Host must `gfxInitDefault()` first. Logs the capability story on success. |
| `jkaGL_PlatformBeginFrame` | REAL | `C3D_FrameBegin(SYNCDRAW)` + `FrameDrawOn`; applies any pending clear; invalidates the emitted-state cache so each frame's first draw re-emits. |
| `jkaGL_PlatformPresent(eye)` | REAL | `C3D_FrameEnd`; eye≠0 logs once (Spike A mono, scope R6 — eye parameter kept). |
| `jkaGL_PlatformShutdown` | REAL | Frees VBO/target/shader, `C3D_Fini`, texture table reset. |
| `jkaGL_PlatformFrameCount` | REAL | Frames presented since init. |

## State enable/disable (§2.1)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLEnable` / `jkaGLDisable` / `jkaGLIsEnabled` | REAL | All §2.1 caps recorded per shadow state; `GL_TEXTURE_2D` is per-unit (active unit). Enabling a DEAD cap (`GL_TEXTURE_RECTANGLE_ARB`, `GL_REGISTER_COMBINERS_NV`, `GL_VERTEX_PROGRAM_ARB`, `GL_FRAGMENT_PROGRAM_ARB`) sets `GL_INVALID_ENUM` + logs "capability leak". Unknown cap → `GL_INVALID_ENUM`. `GL_CLIP_PLANE0` enable logs the fallback once. |

## Immediate mode (§2.2) — the tessellation HOT PATH **[audit §2a]**

Under our capability story the renderer's `R_DrawElements` auto-resolves
to the strip path (`Begin` + per-index `ArrayElement` + `End`), so this
group is the main world-rendering path, not a compatibility path.

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLBegin` / `jkaGLEnd` | REAL | Accumulator over a growable linear buffer; conversion at `End`: TRIANGLES / STRIP / FAN expanded, QUADS + QUAD_STRIP converted (below), LINES/POINTS/POLYGON dropped-with-log. |
| `jkaGLArrayElement` | REAL **[audit]** | Snapshots vertex/colour/texcoord0/texcoord1 from the current client arrays at index *i* into the accumulator (per-unit texcoord pointers via client-active-unit records). No allocation/logging on the fast path. Outside Begin/End → error + log-once. |
| `jkaGLVertex2f` / `Vertex3f` / `Vertex3fv` | REAL | Snapshot current colour + both texcoords. |
| `jkaGLTexCoord2f` / `TexCoord2fv` | REAL | Sets current texcoord of the *active* unit. |
| `jkaGLMultiTexCoord2fARB` | REAL | Unit validated (0/1); ≥2 → `GL_INVALID_ENUM` + log, never masked. |
| `jkaGLColor3f` / `Color4f` / `Color4ub` / `Color4ubv` | REAL | Current colour; ub forms normalised /255. |

## Client arrays (§2.3)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLEnableClientState` / `DisableClientState` | REAL | VERTEX / COLOR / TEXTURE_COORD (per client-active unit); other arrays → `GL_INVALID_ENUM` + log-once. |
| `jkaGLVertexPointer` / `TexCoordPointer` / `ColorPointer` | REAL | Recorded `{pointer,size,type,stride}`; fetch supports FLOAT/DOUBLE/BYTE/SHORT/INT/UBYTE/USHORT/UINT, colour arrays normalised per GL rules. |
| `jkaGLDrawArrays` | REAL | Fetches + converts + submits. **QUADS → two triangles is an explicit conversion here** — quicksprite flush (`tr_quicksprite.cpp:121,153`, incl. fog pass) is a live shipping QUADS path **[audit F3]**. |
| `jkaGLDrawElements` | REAL | UBYTE/USHORT/UINT indices. Renderer submits **UINT** (`glIndex_t`, **[audit §2a]**); indices are expanded into the interleaved triangle list, so no 16-bit index limit exists and nothing is ever truncated; the backend chunks oversize draws. Tess batches cap at <1,000 verts, so this path is provably comfortable. Normally never called under our story (strip/ArrayElement path instead); reachable if `r_primitives` is forced. |
| `jkaGLLockArraysEXT` / `UnlockArraysEXT` | RECORDED-not-emitted | **Bookkeeping only — and that is the correct final disposition [audit §2c]**: calls are fully conditional + NULL-guarded, the extension is not advertised, pointers stay NULL, calls never execute. No pin semantics built. |
| `jkaGLActiveTextureARB` / `ClientActiveTextureARB` | REAL | Unit validated, never masked; ≥2 → error + log + clamp (current unit kept). |

## Matrices + queries (§2.4)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLMatrixMode` | REAL | MODELVIEW/PROJECTION; GL_TEXTURE → log-once no-stack note (§2.4: tcMod is CPU-side). |
| `jkaGLLoadIdentity` / `LoadMatrixf` / `PushMatrix` / `PopMatrix` | REAL | Software stacks, depth 32 (≥16 required); overflow/underflow → `GL_INVALID_OPERATION` + log. Column-major, GL-exact. |
| `jkaGLOrtho` / `Translatef` | REAL | Post-multiply current matrix, per GL semantics. |
| `jkaGLViewport` | RECORDED-emitted | Emitted per draw via `C3D_SetViewport` with framebuffer-tilt axis swap. Hardware-verify item (below). |
| `jkaGLDepthRange` | RECORDED-emitted | **Folded into the MVP Z row** at upload (`z' = a·z + b·w`, a/b from the depth range) together with the GL→PICA depth remap — no `C3D_DepthMap` call needed. |
| `jkaGLGetFloatv` / `GetDoublev` | REAL | Real MODELVIEW + PROJECTION matrices from the stacks; `GL_MAX_TEXTURE_SIZE`→256; anisotropy query → honest 0 (extension not advertised). GetDoublev's only renderer site is commented out **[audit §1.2]**; implemented anyway. |
| `jkaGLGetIntegerv` | REAL | **Load-bearing capability channel [audit §2e #5/#14]**: `GL_MAX_TEXTURE_UNITS_ARB`→**2**, `GL_MAX_TEXTURE_SIZE`→**256** answered by the query itself; also `GL_ACTIVE_TEXTURE_ARB`, `GL_CLIENT_ACTIVE_TEXTURE_ARB`, `GL_VIEWPORT`, `GL_MATRIX_MODE`, and `GL_PACK_ALIGNMENT`→**4** (GL default; `RB_ReadPixels` depends on it **[audit §2e #15]**). |

## Textures (§2.5)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLGenTextures` | REAL | Layer extension (not in rd-vanilla's called set). |
| `jkaGLBindTexture` | REAL | Per-unit binding; unknown names create objects (GL semantics); table is a 4096-slot open-addressing hash (renderer manages its own numbers), high-water logged. |
| `jkaGLTexImage2D` | REAL | Formats: RGB/RGBA + UBYTE, RGB + UNSIGNED_SHORT_5_6_5 (native GPU_RGB565), RGBA + 5_5_5_1 / 4_4_4_4 (expanded to RGBA8). CPU Morton-tiled swizzle into a heap staging buffer, uploaded per level via `C3D_TexLoadImage` (Build 5 fix: CPU writes into `C3D_Tex` image memory fault on VRAM textures — the CIA RSF maps VRAM read-only for the CPU; see `phase2/crash-analysis-build4.md`). NPOT padded to POT by edge replication (logged). **Real mip chains**: CPU box-downsample per level when the min filter is a MIPMAP filter (also the GL default); allocation VRAM-first (`C3D_TexInitVRAM`) for non-mipmapped, `C3D_TexInitMipmap` for mipmapped. Caller-supplied level>0 writes into an existing chain. Unsupported format/type → `GL_INVALID_ENUM` + log **with the texture name**. A level-0 CPU copy is retained so a later min-filter change can promote a texture to a mip chain (rebuild implemented). |
| `jkaGLTexParameteri` / `TexParameterf` / `TexParameterfv` | REAL | Wrap S/T (CLAMP→border, CLAMP_TO_EDGE, REPEAT, MIRRORED_REPEAT — all four map to PICA wrap registers), mag/min filters incl. mip-filter selection, applied to the `C3D_Tex` param word. PRIORITY recorded only (residency policy is Spike C's). |
| `jkaGLTexEnvf` | REAL | Five classic modes recorded per unit and programmed as TEV stages at draw time (see gl_state/gl_core). `GL_COMBINE` → logs by name + MODULATE fallback (§3.2). |
| `jkaGLTexEnvfv` | REAL | **M1 addition (layer extension).** The only route to `GL_TEXTURE_ENV_COLOR`: sets the per-unit env colour the GL_BLEND TEV stage interpolates toward (previously stuck at the GL default (0,0,0,0) — see "Header problems", now resolved). MODE via fv delegates to the f form. Not in rd-vanilla's called set; scene-verified by Build 9 P6. |
| `jkaGLDeleteTextures` | REAL | Frees `C3D_Tex` + CPU copy, unbinds from all units, frees the slot. |
| `jkaGLTexSubImage2D` | STUB-LOGGED | Named, counted; M4 (videomap/RoQ hookup). |
| `jkaGLCopyTexImage2D` / `CopyTexSubImage2D` | STUB-LOGGED | Named, counted; M4 (framebuffer-to-texture via render targets). |

## Fixed-function state (§2.6)

Emission model: setters record; `gl_core.c` diffs shadow vs last-emitted
at each draw and programs citro3d. Depth-test functions are emitted
**flipped** (GL_LESS→GPU_GREATER etc.) because the layer's MVP fold maps
GL depth to PICA's inverted buffer depth (1.0 = near). Alpha/stencil
compares are value-based and unflipped.

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLBlendFunc` | RECORDED-emitted | `C3D_AlphaBlend(ADD, ADD, …)`; blend disabled ≡ ONE/ZERO factors. Full Q3 factor set incl. SRC_ALPHA_SATURATE (alpha side → ONE, per spec). |
| `jkaGLDepthFunc` / `DepthMask` | RECORDED-emitted | `C3D_DepthTest` with flipped func + write mask (colour mask and depth mask share the GPU write-mask word). |
| `jkaGLAlphaFunc` | RECORDED-emitted | `C3D_AlphaTest`, ref scaled ×255. |
| `jkaGLStencilFunc` / `StencilMask` | RECORDED-emitted | `C3D_StencilTest(enable, func, ref&0xFF, funcMask&0xFF, writeMask&0xFF)`. **M1 audit fix:** StencilFunc previously cleared `stencilSeparate`, which GL forbids (it does not touch ops) — after an OpSeparate→StencilFunc sequence the split pass would silently never fire. Verified not live in rd-vanilla's call order; fixed anyway (`m1-audit-stencil.md` point 1). |
| `jkaGLStencilOp` | RECORDED-emitted | All 8 ops map 1:1, **including `GL_INCR_WRAP`→`GPU_STENCIL_INCR_WRAP` and `GL_DECR_WRAP`→`GPU_STENCIL_DECR_WRAP` — the wrap bits exist in the PICA200 stencil-op encoding and are emitted for real.** |
| `jkaGLStencilOpSeparate` | RECORDED-emitted | **[audit §2b — M1-priority, now closed by construction]** Front and back ops recorded separately. PICA200 has a *single* stencil-op register (`GPUREG_STENCIL_OP`), so when front≠back the backend **splits the draw into two cull-separated passes** (back faces with back ops, front faces with front ops), which reproduces two-sided stencil exactly — the scope §2.6 "split the pass" route. When the user's own cull already removes one face class, a single pass with the surviving class's ops is emitted. **Proc-probe note:** under our static qgl.h retarget the symbol exists as a direct define; the renderer's `GL_GetProcAddress("glStencilOpSeparate")` probe (`tr_init.cpp:678`) is GLimp-side — if GLimp returns this symbol (it should: we implement it), `doStencilShadowsInOneDrawcall` is set and the one-drawcall Carmack's-reverse path (`tr_shadows.cpp:356-357`, FRONT KEEP/INCR_WRAP/KEEP, BACK KEEP/DECR_WRAP/KEEP) is live and works via the split. If GLimp returned NULL instead, the renderer would fall back to its two-pass INCR/DECR path — also supported. Either resolution is honest; silence would not be. |
| `jkaGLCullFace` / `FrontFace` | RECORDED-emitted | `C3D_CullFace` with FrontFace-orientation correction (GPU modes are CCW-based). `GL_FRONT_AND_BACK` → draw suppressed + log-once (no GPU cull-both mode). |
| `jkaGLScissor` | RECORDED-emitted | `C3D_SetScissor` when SCISSOR_TEST enabled, with tilt axis swap. Hardware-verify item (below). |
| `jkaGLColorMask` | RECORDED-emitted | Folded into the `C3D_DepthTest` write-mask word. |
| `jkaGLFogf` / `Fogfv` / `Fogi` | RECORDED-emitted | LUT built from the **renderer's actual parameters**: LINEAR/EXP/EXP2 evaluated over eye-z recovered from the *current projection matrix's* near/far (extracted from the software stack — not hard-coded constants); emitted via `C3D_FogGasMode`/`FogColor`/`FogLutBind`. **M1 audit + fix (`m1-audit-fog.md`):** the original builder was wrong twice — it stored fog *amounts* where the hardware applies GL *visibility* factors, and it passed 256 absolute samples to `FogLut_FromArray`, whose input is 128 values + 128 per-step differences (the `FogLut_Exp` layout, proven from the installed libcitro3d.a). Now: 129 visibility-factor samples at buffer depths k/128, packed as values + differences; buffer depths renormalised through the current glDepthRange before the eye-z inversion (non-default ranges — view models (0,0.3), sky (1,1) — now invert correctly); the rebuild key covers mode/density/start/end/near/far/persp/depth-range (the old key carried two fog-colour components the LUT never depended on and omitted `persp`). `extractNearFar` and `zFlip=false` audited CORRECT. Rebuilds log a `FOGLUT` line (samples of the table). Scene-verified by Build 9 P1. |
| `jkaGLPolygonMode` | RECORDED-not-emitted | Recorded; LINE/POINT degrade to FILL with a one-time log (§2.6). |
| `jkaGLPolygonOffset` | PARTIALLY EMITTED (M1) | citro3d exposes no depth-bias control, but the **units term is now emitted**: folded into the MVP z-row in `jkaClipRows` (clip.z += units·2⁻²⁴·w, sign-corrected for this layer's reflected depth) whenever `GL_POLYGON_OFFSET_FILL` is enabled. The **factor term stays recorded-only** — it needs the per-fragment screen-space depth slope, which a matrix fold cannot express. **Impact (measured, `m1-polygonoffset-census.md`):** 133 of 3,391 retail shader definitions (3.92%) carry the `polygonOffset` keyword — 100 static level decals/overlays, 23 runtime impact/saber/burn marks, 4 shadow shaders, 4 footsteps, 2 shield shells — all driven at the renderer's defaults (factor −1, units −2, tr_init.cpp:1684-85) via `tr_shade.cpp:2077`. The units term is the dominant term for facing decals (the coplanar case the keyword exists for); glancing-angle decals lose the factor contribution. Scene-verified by Build 9 P5 (coplanar A/B). |
| `jkaGLShadeModel` | RECORDED-not-emitted | Recorded; FLAT vs SMOOTH not distinguished by the passthrough shader at this subset's fidelity. |
| `jkaGLLineWidth` | RECORDED-not-emitted | Recorded; lines are dropped-with-log in the draw path this pass. |
| `jkaGLClipPlane` | STUB-LOGGED | **[audit §2d]** The single site is the **portal-view clip** (`tr_backend.cpp:564`, `isPortal`). Equation recorded; no shader-side clip exists (PICA200 has no user clip planes). Flagged as a real future item that stands or falls with portal-view rendering — it must not silently accompany live portal views. |

## Framebuffer / misc (§2.7)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLClear` / `ClearColor` / `ClearDepth` / `ClearStencil` | REAL | `C3D_RenderTargetClear`; depth word = inverted clear depth (top 24 bits) + stencil (low 8). Clears issued outside a frame are deferred and applied at the next BeginFrame. **M1 audit (`m1-audit-cleardepth.md`):** packing, inversion and rounding verified CORRECT against citro3d's GX fill + the D24S8 layout. Two documented caveats: (a) deferred clears read their *values* at apply time, not call time — a strict-GL divergence with zero rd-vanilla impact (it clears in-frame); (b) depth and stencil share one hardware fill word, so clearing one field rewrites the other with its current clear value, and the clear ignores the depth/stencil write masks — platform-forced, and the renderer never clears stencil alone. Scene-verified by Build 9 P3. |
| `jkaGLFinish` | REAL | Outside a frame: `C3D_FrameSync` (real GPU fence). Inside a frame: citro3d has no mid-frame fence — commands flush at FrameEnd; logged once. Frame-granularity Finish. |
| `jkaGLGetError` | REAL | Sticky first-error flag, cleared on read. Set by format/unit/enum errors across the layer. |
| `jkaGLGetString` | REAL | §3.1 verbatim: VERSION `"1.1"`, VENDOR `"Jedi Knight 3DS Project"`, RENDERER `"DMP PICA200 (clean-room GL subset)"`, EXTENSIONS `"GL_ARB_multitexture GL_EXT_texture_env_add"`. |
| `jkaGLDrawBuffer` | RECORDED-not-emitted | Recorded + log-once; collapses to the single citro3d target (§2.7). |
| `jkaGLReadPixels` | STUB-LOGGED | M4 (real readback, cost-flagged §2.7). Destination zero-filled so screenshot/thumbnail callers get defined data. |

## Display lists (§2.8, as amended)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLGenLists` / `NewList` / `EndList` / `CallList` / `DeleteLists` | STUB-LOGGED | **Final disposition, not a placeholder [audit §2f]:** the only list ever compiled is the NV-combiner glow list (dead by capability); the other CallList sites replay that list or a never-fed stub. Record/replay was CUT by the audit. Log-once no-ops are correct and honest here. |

## DEAD-BY-CAPABILITY set (§3.2)

| Entry point | Disposition | Notes |
|---|---|---|
| `jkaGLCombinerInputNV`, `FinalCombinerInputNV`, `CombinerOutputNV`, `CombinerParameteriNV`, `CombinerParameterfvNV` | DEAD | Log-once "capability leak" stubs; link-satisfying only. |
| `jkaGLBindProgramARB`, `ProgramStringARB`, `GenProgramsARB`, `DeleteProgramsARB`, `ProgramEnvParameter4fARB` | DEAD | Same. |
| Full ARB program family (Build 8): `ProgramEnvParameter4d/4dv/4fvARB`, `ProgramLocalParameter4d/4dv/4f/4fvARB`, `GetProgramEnvParameterdv/fvARB`, `GetProgramLocalParameterdv/fvARB`, `GetProgramivARB`, `GetProgramStringARB`, `IsProgramARB` | DEAD | Added after the Build 7 verdict: mapped in qgl.h to these leak-logging stubs so a reference from ANY renderer TU names itself. Get* variants write defined zeroes / an empty string; `IsProgramARB` returns `GL_FALSE`. (Previously these names existed only as tr_init.cpp's pointer variables — patch 01 — which stay NULL.) |
| `jkaGLGetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB)` (0x864B) | REAL (defensive) | Returns **−1** ("no program error"): the accept-and-ignore `ProgramStringARB` stub can never produce one. Build 7 lesson — the layer previously wrote 0 here and rd-vanilla's `assert(iErrPos == -1)` in tr_arb.cpp turned that into a silent process abort. Patch 03 makes the path unreachable; this makes any recurrence non-fatal. |

## TexEnv → TEV mapping (draw time, gl_core.c)

Stage 0 = unit 0, stage 1 = unit 1, stages 2–5 = passthrough
(`REPLACE previous`). Per unit, with PREV = primary colour (stage 0) or
previous stage, TEX = the unit's texture:

| GL mode | RGB | Alpha |
|---|---|---|
| REPLACE | TEX | TEX |
| MODULATE | PREV × TEX | PREV × TEX |
| ADD | PREV + TEX | PREV × TEX |
| DECAL | TEX·TEX.a + PREV·(1−TEX.a) (`INTERPOLATE`) | PREV |
| BLEND | ENVCOLOUR·TEX.a + PREV·(1−TEX.a) (`INTERPOLATE`, constant = env colour) | PREV × TEX |
| COMBINE | — never programmed: logged by name at `TexEnvf`, MODULATE fallback (§3.2) | |

A unit with texturing disabled or no image bound programs its stage as
passthrough. Bound textures are bound via `C3D_TexBind` at the same emission.

## Open items / hardware-verify list

1. **PolygonOffset factor term** — the units term is emitted via the
   MVP z-row fold (M1, see table); the factor term (per-fragment
   depth slope) remains recorded-only. Closing it needs either a
   per-triangle slope approximation at submission time or a shader
   derivative the fixed pipeline does not expose.
2. **Framebuffer tilt direction** in the MVP fold (x′=y, y′=−x) and the
   viewport/scissor axis swaps — first hardware frame in the M0/M1
   state scene verifies orientation; a wrong sign is a one-line fix in
   `uploadMvp`.
3. **Fog LUT indexing** — **closed as a code question at M1**
   (`m1-audit-fog.md`): the builder was fixed (visibility factors,
   128+128 `FogLut_FromArray` layout, depth-range renormalisation,
   complete rebuild key). Remaining step is Nate's eyes on Build 9 P1.
4. **Clear depth word layout** (inverted depth << 8 | stencil) —
   **verified by design at M1** (`m1-audit-cleardepth.md`, points
   1–3 CORRECT; caveats documented in the Clear row). Remaining step
   is Nate's eyes on Build 9 P3.
5. **StencilOpSeparate split pass** — **verified by audit at M1**
   (`m1-audit-stencil.md`: trigger, pass construction, state hygiene,
   op mapping and zfail-slot fidelity all CORRECT; the one latent
   StencilFunc bug found there is fixed). Remaining step is Nate's
   eyes on Build 9 P2.
6. **Sub-tile mip levels** (<8 px): written as raw copies rather than
   tiled swizzles; `C3D_TexCalcMaxLevel` stops at 8 px so levels below
   that should not be allocated — verify no texture hits this path.
7. **Oversize draws** (>65,536 verts) chunk through the single linear
   VBO without an inter-chunk fence (logged once). Tess batches are
   <1,000 verts **[audit]**, so this is a theoretical path only.
8. **Finish inside a frame** is frame-granularity (see table).

## Header problems found (reported, NOT silently changed)

1. ~~**No `jkaGLTexEnvfv`** in `jka_gl.h`~~ — **resolved at M1:**
   `jkaGLTexEnvfv` + the `GL_TEXTURE_ENV_COLOR` constant were added
   as a layer extension; BLEND's constant is now settable (Build 9
   P6 verifies it reaches the TEV).
2. `jka_gl.h` lacks `GL_PACK_ALIGNMENT` / `GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT`
   constants — handled inside the layer with spec-value literals in
   `GetIntegerv`/`GetFloatv`; no header change needed unless the
   coordinator wants them named.
3. No signature in the header proved unworkable. `jkaGLArrayElement`
   (added by the coordinator from audit §1.2) is implemented as the
   hot path above.
