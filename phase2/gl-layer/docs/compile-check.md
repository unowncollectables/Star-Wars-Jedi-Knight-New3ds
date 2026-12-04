# Compile Check — M0 Seam Proof (Lane C, Spike A)

**Date:** Dec 3, 2026 · **Checker:** Lane C (verification + smoke build)
**Scratch tree:** `phase2/scratch/rd-vanilla-check/` (copies of OpenJK
`code/rd-vanilla/*.cpp|*.h`; the OpenJK tree itself was NOT modified).
`qgl.h` in the scratch copy is replaced by the layer retarget
(`gl-layer/include/qgl.h` + `jka_gl.h` + `jka_gl_platform.h` alongside).
Reproduce: `phase2/scratch/rd-vanilla-check/compile.sh` (Pass 1);
Pass 2 adds `-include glext-compat-shim.h` (scratch-local, see §3).

**Desktop configuration mirrored** from the Phase 0 desktop build
(`phase0/build-desktop/code/rd-vanilla/CMakeFiles/rdsp-vanilla_x86_64.dir/flags.make`,
the SP renderer): defines `ARCH_STRING="x86_64" FINAL_BUILD RENDERER _JK2EXE`;
include dirs `shared/`, `code/`, `code/rd-vanilla/` (scratch), `code/rd-common/`,
`lib/gsl-lite/include`, `lib/minizip/include`, `lib/`, Phase-0 prefix + SDL2
(isystem). Host compiler: g++ 13.3, `-std=c++11 -fsigned-char
-Wno-invalid-offsetof -Wno-write-strings -Wno-comment`, `-c` only.

## 1. Per-file outcome

| File | Pass 1 (our headers only) | Pass 2 (+ scratch constant shim) |
|---|---|---|
| `tr_shade.cpp` | FAIL — 7 errors, all Class A | **PASS** (object produced) |
| `tr_shade_calc.cpp` | **PASS** | PASS |
| `tr_curve.cpp` | **PASS** | PASS |
| `tr_draw.cpp` | FAIL — 2 errors, all Class A | **PASS** |
| `tr_sky.cpp` | **PASS** | PASS |
| `tr_image.cpp` | FAIL — 29 errors, all Class A | **PASS** |
| `tr_backend.cpp` | FAIL — 5 errors, all Class A | **PASS** |
| `tr_surface.cpp` | FAIL — 1 error, Class A | **PASS** |
| `tr_arb.cpp` | FAIL — 16 errors, all Class A | **PASS** |

**Headline: with the Class-A constants supplied, all nine required files
compile to objects against our `qgl.h` with ZERO signature errors, ZERO
missing-`jkaGL*`-function errors, and zero errors of any other class.**
Every `qgl*` call in these files type-checks against `jka_gl.h`'s
prototypes as written. The seam holds; the only faults are the missing
constants/macros in §3 (Fault F1), which are the coordinator's to fix in
`jka_gl.h`/`qgl.h` — they were NOT edited by this lane.

Bonus file (not in the required nine): `tr_init.cpp` — see §4. It does
NOT compile, for three distinct, fully-classified reasons. It is also
the one renderer file whose GLimp-extension-init code the port was
always going to replace, so this is a known-shape problem, reported
precisely rather than worked around.

## 2. Error classes

- **Class A — missing GL constants / macros (OUR header's fault).**
  The stock `qgl.h` includes `<GL/gl.h>` + `glext.h`, so renderer code
  freely uses GL constants that are not `qgl*` calls at all. Our
  retarget includes neither, and `jka_gl.h` does not define them.
  60 errors in Pass 1, every single one of this class. Full list in §3.
- **Class B — signature / missing-symbol errors attributable to
  `jka_gl.h` prototypes:** **none found** in the nine required files.
- **Class C — unrelated engine entanglement:** **none encountered.**
  All nine files compiled with include paths + defines alone; no
  renderer logic was edited, no file proved non-standalone.

## 3. Header faults found (for the coordinator — NOT fixed here)

### F1 — `jka_gl.h` is missing constants/macros the renderer uses directly

Supplied in Pass 2 by the scratch-local shim
`phase2/scratch/rd-vanilla-check/glext-compat-shim.h` (spec values,
sourced from the tree's own `glext.h` / system `gl.h`). The fix belongs
in `jka_gl.h` (or the retargeted `qgl.h`): add —

| Constant / macro | Value | Used by (examples) |
|---|---|---|
| `APIENTRY` (and `GLAPIENTRY`) | empty on this platform | `tr_shade.cpp:53,72` — `R_ArrayElementDiscrete` / `R_DrawStripElements` signatures (the ArrayElement hot path!) |
| `GL_RGB5` | 0x8050 | tr_image |
| `GL_RGB8` | 0x8051 | tr_image, tr_draw |
| `GL_RGBA4` | 0x8056 | tr_image |
| `GL_RGBA8` | 0x8058 | tr_image |
| `GL_RGBA16` | 0x805B | tr_image, tr_backend |
| `GL_DEPTH_COMPONENT` | 0x1902 | tr_surface (ReadPixels format) |
| `GL_STENCIL_INDEX` | 0x1901 | tr_backend |
| `GL_TEXTURE_BORDER_COLOR` | 0x1004 | tr_image (TexParameterfv) |
| `GL_TEXTURE3_ARB` | 0x84C3 | tr_backend, tr_arb (header defines only TEXTURE0–2_ARB) |
| `GL_TEXTURE_MAX_ANISOTROPY_EXT` | 0x84FE | tr_image (TexParameterf) |
| `GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT` | 0x84FF | (audit §2e #3 query; add with the above) |
| `GL_RGB4_S3TC` | 0x83A1 | tr_image internal-format table |
| `GL_COMPRESSED_RGB_S3TC_DXT1_EXT` | 0x83F0 | tr_image |
| `GL_COMPRESSED_RGBA_S3TC_DXT5_EXT` | 0x83F3 | tr_image |
| `GL_PROGRAM_FORMAT_ASCII_ARB` | 0x8875 | tr_arb (DEAD path, still must compile) |
| `GL_PROGRAM_ERROR_POSITION_ARB` | 0x864B | tr_init/tr_arb validation (DEAD path) |
| `GL_PROGRAM_ERROR_STRING_ARB` | 0x8874 | same |
| `GL_NUM_GENERAL_COMBINERS_NV` | 0x854E | tr_arb (DEAD path) |
| `GL_COMBINER0_NV` / `GL_COMBINER1_NV` | 0x8550 / 0x8551 | tr_arb |
| `GL_VARIABLE_A_NV` … `GL_VARIABLE_D_NV` | 0x8523–0x8526 | tr_arb |
| `GL_CONSTANT_COLOR0_NV` | 0x852A | tr_arb, tr_backend |
| `GL_SPARE0_NV` / `GL_SPARE1_NV` | 0x852E / 0x852F | tr_arb |
| `GL_DISCARD_NV` | 0x8530 | tr_arb |
| `GL_UNSIGNED_IDENTITY_NV` | 0x8536 | tr_arb |
| `GL_UNSIGNED_INVERT_NV` | 0x8537 | tr_arb |

Note the S3TC/NV/ARB constants are needed only so DEAD-by-capability
code *compiles*; they change no capability answer. `GL_DEPTH_CLEAR_VALUE`
(0x0B73) was included in the shim defensively (its only use is the
commented-out `qglGetDoublev` site in tr_draw) — add it too for safety.
This extends implementation-status.md's "Header problems" #2
(`GL_PACK_ALIGNMENT` / anisotropy constants handled inside the layer):
the *renderer* also needs the anisotropy pname defined to compile.

### F2 — (from implementation-status.md, unchanged) no `jkaGLTexEnvfv`

Still open, still not blocking: rd-vanilla's called set uses only
`TexEnvf`. Recorded here so the compile-check trail carries it.

## 4. Bonus: `tr_init.cpp` (not required, fully classified)

113 errors, three classes — all in the file that owns the stock
GLimp extension-init, which the port's own GLimp-equivalent replaces:

1. **PFN typedefs absent (bulk of errors).** `tr_init.cpp:189–232`
   *defines* the extension proc variables using `PFNGL…PROC` types
   from `glext.h`. Our headers define no PFN types. If the port keeps
   any of this file's structure, `jka_gl.h`/`qgl.h` needs the PFN
   typedefs for the procs it keeps.
2. **Macro-vs-variable collision (design decision for the
   coordinator).** Our `qgl.h` `#define`s `qglActiveTextureARB` etc.
   to layer *functions*, but `GLimp_InitExtensions` *assigns* to them
   (`tr_init.cpp:463–465, 484–486, 502–503, …`:
   `qglActiveTextureARB = (PFN…)ri.GL_GetProcAddress(...)`) —
   "assignment of function" errors. Under the retarget those
   assignments are meaningless (the procs ARE the layer), so the
   port's init must skip/replace that block — expected, but it means
   "rd-vanilla unmodified" holds for the nine core files, not for
   `tr_init.cpp`'s extension-init section. NULL-checks elsewhere
   (`if (qglLockArraysEXT)`, audit §2c) still compile fine against a
   function name and are always-true, which matches the layer's
   always-provides-them reality — but audit §2a/§2c's behaviour
   (NULL LockArrays ⇒ strip path) then depends on the port's init
   NOT relying on those pointers being NULL. Flagging explicitly:
   **with the macro retarget, `qglLockArraysEXT` can never read as
   NULL, so `R_DrawElements` auto mode resolves to primitives=2
   (DrawElements) unless the port's init forces `r_primitives`.**
   The layer implements DrawElements for real, so either resolution
   works — but it is the opposite default from the audits' assumption
   and the coordinator should pick deliberately.
3. **Never-called procs unmapped.** `tr_init.cpp` references the 22
   declared-but-never-called procs from audit §1.1
   (`qglGetCombinerInputParameterfvNV`, `qglProgramLocalParameter4fARB`,
   `qglIsProgramARB`, …) in its load/validation code. Our `qgl.h`
   maps none of them. They sit inside the NV-combiner / ARB-program
   validation blocks that never execute under our capability story;
   the port's init replacement removes or stubs them there.

## 5. Link check — nm cross-check (renderer objects vs libjkagl.a)

Method: `nm` undefined symbols (` U `) matching `jkaGL*` across the
nine Pass-2 objects; defined symbols (` T `) from (a) the host archive
built via Lane B's `make hostcheck` (`JKA_GL_NO_BACKEND`,
`/tmp/jkagl-host/libjkagl-host.a`) and (b) the shipped ARM archive
`gl-layer/build/libjkagl.a` (arm-none-eabi-nm).

| | Count |
|---|---|
| Distinct `jkaGL*` symbols referenced (undefined) by the 9 renderer objects | **80** |
| Defined in host `libjkagl-host.a` | 101 — **all 80 referenced present, 0 missing** |
| Defined in ARM `libjkagl.a` | 101 — **all 80 referenced present, 0 missing** |

Referenced set (80): jkaGLActiveTextureARB, jkaGLAlphaFunc,
jkaGLArrayElement, jkaGLBegin, jkaGLBindProgramARB, jkaGLBindTexture,
jkaGLBlendFunc, jkaGLCallList, jkaGLClear, jkaGLClearColor,
jkaGLClearDepth, jkaGLClientActiveTextureARB, jkaGLClipPlane,
jkaGLColor3f, jkaGLColor4f, jkaGLColor4ubv, jkaGLColorMask,
jkaGLColorPointer, jkaGLCombinerInputNV, jkaGLCombinerOutputNV,
jkaGLCombinerParameterfvNV, jkaGLCombinerParameteriNV,
jkaGLCopyTexImage2D, jkaGLCopyTexSubImage2D, jkaGLCullFace,
jkaGLDeleteTextures, jkaGLDepthFunc, jkaGLDepthMask, jkaGLDepthRange,
jkaGLDisable, jkaGLDisableClientState, jkaGLDrawBuffer,
jkaGLDrawElements, jkaGLEnable, jkaGLEnableClientState, jkaGLEnd,
jkaGLEndList, jkaGLFinalCombinerInputNV, jkaGLFinish, jkaGLFogf,
jkaGLFogfv, jkaGLFogi, jkaGLGenLists, jkaGLGenProgramsARB,
jkaGLGetIntegerv, jkaGLIsEnabled, jkaGLLineWidth, jkaGLLoadIdentity,
jkaGLLoadMatrixf, jkaGLLockArraysEXT, jkaGLMatrixMode,
jkaGLMultiTexCoord2fARB, jkaGLNewList, jkaGLOrtho, jkaGLPolygonMode,
jkaGLPolygonOffset, jkaGLPopMatrix, jkaGLProgramEnvParameter4fARB,
jkaGLProgramStringARB, jkaGLPushMatrix, jkaGLReadPixels, jkaGLScissor,
jkaGLStencilFunc, jkaGLStencilOp, jkaGLTexCoord2f, jkaGLTexCoord2fv,
jkaGLTexCoordPointer, jkaGLTexEnvf, jkaGLTexImage2D,
jkaGLTexParameterf, jkaGLTexParameterfv, jkaGLTexParameteri,
jkaGLTexSubImage2D, jkaGLTranslatef, jkaGLUnlockArraysEXT,
jkaGLVertex2f, jkaGLVertex3f, jkaGLVertex3fv, jkaGLVertexPointer,
jkaGLViewport.

Notable: even the DEAD set referenced by `tr_arb.o`
(`jkaGLCombinerInputNV`, `jkaGLBindProgramARB`, …) resolves — the
link-satisfying stubs do their job. The 21 layer symbols not
referenced by these nine files (e.g. `jkaGLGetString`, `jkaGLGetFloatv`,
`jkaGLStencilOpSeparate`) are referenced by other renderer files
(`tr_init.cpp`, `tr_shadows.cpp`) outside this check's scope.

## 5b. Smoke-build addendum (Build 4, Lane C)

`phase2/smoke` built against this layer with NO layer changes:
`jka3ds_build4.3dsx`/`.elf` produced, packaged as
`builds/jka3ds-BUILD4-SMOKEA-178.cia` (title verified in-file:
product code `CTR-P-JK04`, title ID `0004000004A4B300`).
Fixes needed were app-side only: the draft Makefile's own
`vshader.shbin` rule was removed (the layer already embeds the
shader into `libjkagl.a` — `gl_core.c` consumes `vshader_shbin`
from the archive; a second copy would duplicate the symbol), its
lib path now searches `gl-layer/build/` where the archive lives,
and `main.c` gained the missing `<sys/stat.h>` for `mkdir`.
Every frame the app draws goes through `jkaGL*` calls only.

## 6. Verdict

**M0 seam proof: PASS with one named header fix (F1).** The nine core
renderer files compile against our headers once the missing spec
constants are added to `jka_gl.h`, with no signature faults anywhere;
every symbol they need exists in `libjkagl.a` (host and ARM). F1 is a
~30-line constants addition for the coordinator. `tr_init.cpp` needs
the port-init treatment described in §4 — known, bounded, and not a
surprise to the plan.
