# M0 Audits + Authoritative Entry-Point Inventory — Spike A, Lane A

**Date:** Dec 3, 2026 · **Scope source:** `phase1/spike-a-gl-scope.md` §2, §3, §6 (M0 row), §8
**Tree audited (read-only, unmodified):** `~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK/code/rd-vanilla/`
**Companion file:** `entry-points-definitive.txt` (one symbol per line, 92 lines)

All line numbers below are from the tree above at audit time. "Call site" = a textual
`qgl<Name>(` occurrence in a `.cpp`/`.h` file of rd-vanilla, excluding `qgl.h` and
`glext.h` themselves (declaration files, not callers).

---

## 1. Authoritative entry-point inventory

### 1.1 The definitive count, and reconciliation against the scope's 91

**The scope's headline number is right, but its composition is not what the scope
implies — and the true link surface is 92 symbols.**

Measured three ways:

| Measurement | Count | Composition |
|---|---|---|
| Raw paren-form call sites (`qglX(` grep, all rd-vanilla `.cpp`/`.h` excl. `qgl.h`/`glext.h`) | **91 distinct** | 76 core `#define` symbols (exactly the starter list `called-core-76.txt` — verified identical, no additions, no misses) + 16 extension function-pointer symbols − 1 double-count (see below) |
| Symbols with ≥1 **live** (non-comment) call site | **90 distinct** | The 91 above minus `qglGetDoublev`, whose only site is commented out (§1.2) |
| Symbols rd-vanilla **actually uses** (live calls + by-name reference) | **91 distinct** | The 90 above plus `qglArrayElement`, passed by name as a callback (§1.2) |
| **Link surface the layer must provide** | **92 distinct** | All of the above, including `qglGetDoublev` (a commented call today is one uncomment away; scope §2.4 already lists it) |

Where the arithmetic comes from:

- **76 core** — every symbol in `called-core-76.txt` has ≥1 paren-form call site, and
  no other `#define`d `qgl` symbol in `qgl.h` is ever called. The starter list is exact.
- **16 extension-pointer** symbols are called: `qglActiveTextureARB`,
  `qglClientActiveTextureARB`, `qglMultiTexCoord2fARB`, `qglLockArraysEXT`,
  `qglUnlockArraysEXT`, `qglStencilOpSeparate`, 4 NV combiner procs
  (`qglCombinerInputNV`, `qglCombinerOutputNV`, `qglCombinerParameteriNV`,
  `qglCombinerParameterfvNV`), `qglFinalCombinerInputNV`, and 5 ARB program procs
  (`qglBindProgramARB`, `qglProgramStringARB`, `qglGenProgramsARB`,
  `qglDeleteProgramsARB`, `qglProgramEnvParameter4fARB`). All are declared as
  `extern PFN…PROC` in `qgl.h:393–436` and defined in `tr_init.cpp:190–232`.
- **−1 overlap:** `qglStencilOpSeparate` sits in **both** sets. It is a `#define`
  (`qgl.h:310`, but only inside `#if defined(__APPLE__)` at `qgl.h:309–311`) **and**
  an `extern PFNGLSTENCILOPSEPARATEPROC` (`qgl.h:393`, inside
  `#if !defined(__APPLE__)`). On any non-Apple build — including ours — it is the
  function-pointer form, loaded at `tr_init.cpp:678` via `ri.GL_GetProcAddress`.
  76 + 16 − 1 = **91**, the scope's number.
- **22 further extension procs are declared but never called** (only defined in
  `tr_init.cpp`, loaded via `GL_GetProcAddress`, and NULL-checked during init
  validation): the NV combiner getters (`qglGetCombinerInputParameterfvNV` etc.),
  `qglCombinerParameterfNV`, `qglCombinerParameterivNV`, and the ARB program
  parameter/getter set (`qglProgramEnvParameter4dARB`, `…4dvARB`, `…4fvARB`,
  `qglProgramLocalParameter4*ARB`, `qglGetProgram*ARB`, `qglIsProgramARB`).
  They are **not** in the inventory: no call sites exist. They matter only as
  init-validation inputs (§2e) — if the ARB-program extensions are never
  advertised, the pointers are never loaded and the validation never runs.

Bonus reconciliation: scope §1.3 says `qgl.h` "carries 373 `qgl` defines". Measured:
**335 `#define qgl…` lines + 38 `extern PFN…` declarations = 373 `qgl` symbols
declared in `qgl.h`**. The 373 is the total declaration count, not the define count.

### 1.2 Two edge cases the paren-grep cannot see

- **`qglArrayElement` — used, never "called" textually.** `tr_shade.cpp:197`:
  `R_DrawStripElements( numIndexes, indexes, qglArrayElement );` passes it by name
  into `R_DrawStripElements` (`tr_shade.cpp:72`), which invokes it as
  `element( indexes[i] )`. This is on the **default tessellation path** (see §2a),
  so `qglArrayElement` is a real, load-bearing entry point the starter list missed.
- **`qglGetDoublev` — "called" only in a comment.** Its sole textual site is
  `tr_draw.cpp:505`, inside a commented-out block (`// qglGetDoublev(GL_DEPTH_CLEAR_VALUE,&glD);`).
  Zero live call sites. It stays on the link surface (92) but needs no behaviour
  beyond answering from shadow state if ever revived.

Comment-only sites also inflate a few raw counts (live counts in parentheses):
`qglGetString` 6 (4 live; `tr_arb.cpp:123,187` are comments), `qglTexCoord2f` 43 (39),
`qglFogf` 5 (3), `qglFogfv` 6 (5), `qglEnable` 52 (50), `qglDisable` 56 (54),
`qglEnableClientState` 22 (19), `qglTexCoordPointer` 14 (13), `qglColorPointer` 9 (8),
`qglVertexPointer` 7 (6), `qglFinish` 7 (6), `qglClearColor` 20 (19),
`qglColor3f` 25 (23), `qglReadPixels` 5 (4), `qglTexImage2D` 9 (8).
The table in §1.3 reports raw counts (reproducible by grep); only `qglGetDoublev`
changes membership.

### 1.3 The inventory

Kinds: **CORE** = `#define qglX glX` in `qgl.h` (signature = the `gl.h` prototype of
the define target, from the system `<GL/gl.h>` that `qgl.h` itself includes).
**EXT-PFN** = `extern PFN…PROC` in `qgl.h` (signature = the `glext.h` typedef of
that PFN type). **CORE+EXT-PFN (dual)** = both (see §1.1).

| # | Entry point | Kind | Signature | Sites (raw) | Call sites per file | Declared at |
|---|---|---|---|---|---|---|
| 1 | `qglActiveTextureARB` | EXT-PFN | `void (*PFNGLACTIVETEXTUREARBPROC)(GLenum texture)` | 16 | tr_backend.cpp:16 | qgl.h:396 extern PFNGLACTIVETEXTUREARBPROC; glext.h typedef |
| 2 | `qglAlphaFunc` | CORE | `void glAlphaFunc(GLenum func, GLclampf ref)` | 4 | tr_backend.cpp:4 | qgl.h:55 #define qglAlphaFunc glAlphaFunc |
| 3 | `qglArrayElement` | CORE | `void glArrayElement(GLint i)` — (1 by-name ref, see §1.2) | tr_shade.cpp:197 (passed by name) | qgl.h:57 #define qglArrayElement glArrayElement |
| 4 | `qglBegin` | CORE | `void glBegin(GLenum mode)` | 24 | tr_shadows.cpp:7, tr_backend.cpp:4, tr_shade.cpp:4, tr_draw.cpp:2, tr_main.cpp:2, tr_surface.cpp:2, tr_WorldEffects.cpp:1, tr_init.cpp:1, tr_sky.cpp:1 | qgl.h:58 #define qglBegin glBegin |
| 5 | `qglBindProgramARB` | EXT-PFN | `void (*PFNGLBINDPROGRAMARBPROC)(GLenum target, GLuint program)` | 4 | tr_arb.cpp:2, tr_backend.cpp:2 | qgl.h:416 extern PFNGLBINDPROGRAMARBPROC; glext.h typedef |
| 6 | `qglBindTexture` | CORE | `void glBindTexture(GLenum target, GLuint texture)` | 23 | tr_backend.cpp:16, tr_image.cpp:7 | qgl.h:59 #define qglBindTexture glBindTexture |
| 7 | `qglBlendFunc` | CORE | `void glBlendFunc(GLenum sfactor, GLenum dfactor)` | 5 | tr_backend.cpp:4, tr_init.cpp:1 | qgl.h:61 #define qglBlendFunc glBlendFunc |
| 8 | `qglCallList` | CORE | `void glCallList(GLuint list)` | 2 | tr_backend.cpp:1, tr_surface.cpp:1 | qgl.h:62 #define qglCallList glCallList |
| 9 | `qglClear` | CORE | `void glClear(GLbitfield mask)` | 9 | tr_backend.cpp:7, tr_draw.cpp:1, tr_init.cpp:1 | qgl.h:64 #define qglClear glClear |
| 10 | `qglClearColor` | CORE | `void glClearColor(GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha)` | 20 | tr_backend.cpp:18, tr_draw.cpp:1, tr_init.cpp:1 | qgl.h:66 #define qglClearColor glClearColor |
| 11 | `qglClearDepth` | CORE | `void glClearDepth(GLclampd depth)` | 2 | tr_draw.cpp:1, tr_init.cpp:1 | qgl.h:67 #define qglClearDepth glClearDepth |
| 12 | `qglClearStencil` | CORE | `void glClearStencil(GLint s)` | 1 | tr_cmds.cpp:1 | qgl.h:69 #define qglClearStencil glClearStencil |
| 13 | `qglClientActiveTextureARB` | EXT-PFN | `void (*PFNGLCLIENTACTIVETEXTUREARBPROC)(GLenum texture)` | 4 | tr_backend.cpp:4 | qgl.h:397 extern PFNGLCLIENTACTIVETEXTUREARBPROC; glext.h typedef |
| 14 | `qglClipPlane` | CORE | `void glClipPlane(GLenum plane, const GLdouble *equation)` | 1 | tr_backend.cpp:1 | qgl.h:70 #define qglClipPlane glClipPlane |
| 15 | `qglColor3f` | CORE | `void glColor3f(GLfloat red, GLfloat green, GLfloat blue)` | 25 | tr_shade.cpp:10, tr_surface.cpp:6, tr_shadows.cpp:4, tr_draw.cpp:2, tr_main.cpp:2, tr_sky.cpp:1 | qgl.h:75 #define qglColor3f glColor3f |
| 16 | `qglColor4f` | CORE | `void glColor4f(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha)` | 9 | tr_shadows.cpp:4, tr_WorldEffects.cpp:2, tr_backend.cpp:2, tr_init.cpp:1 | qgl.h:91 #define qglColor4f glColor4f |
| 17 | `qglColor4ub` | CORE | `void glColor4ub(GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha)` | 1 | tr_quicksprite.cpp:1 | qgl.h:97 #define qglColor4ub glColor4ub |
| 18 | `qglColor4ubv` | CORE | `void glColor4ubv(const GLubyte *v)` | 2 | tr_quicksprite.cpp:1, tr_shade.cpp:1 | qgl.h:98 #define qglColor4ubv glColor4ubv |
| 19 | `qglColorMask` | CORE | `void glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha)` | 4 | tr_shade.cpp:2, tr_shadows.cpp:2 | qgl.h:103 #define qglColorMask glColorMask |
| 20 | `qglColorPointer` | CORE | `void glColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *ptr)` | 9 | tr_shade.cpp:8, tr_quicksprite.cpp:1 | qgl.h:105 #define qglColorPointer glColorPointer |
| 21 | `qglCombinerInputNV` | EXT-PFN | `void (*PFNGLCOMBINERINPUTNVPROC)(GLenum stage, GLenum portion, GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage)` | 8 | tr_arb.cpp:8 | qgl.h:404 extern PFNGLCOMBINERINPUTNVPROC; glext.h typedef |
| 22 | `qglCombinerOutputNV` | EXT-PFN | `void (*PFNGLCOMBINEROUTPUTNVPROC)(GLenum stage, GLenum portion, GLenum abOutput, GLenum cdOutput, GLenum sumOutput, GLenum scale, GLenum bias, GLboolean abDotProduct, GLboolean cdDotProduct, GLboolean muxSum)` | 2 | tr_arb.cpp:2 | qgl.h:405 extern PFNGLCOMBINEROUTPUTNVPROC; glext.h typedef |
| 23 | `qglCombinerParameterfvNV` | EXT-PFN | `void (*PFNGLCOMBINERPARAMETERFVNVPROC)(GLenum pname, const GLfloat *params)` | 1 | tr_backend.cpp:1 | qgl.h:400 extern PFNGLCOMBINERPARAMETERFVNVPROC; glext.h typedef |
| 24 | `qglCombinerParameteriNV` | EXT-PFN | `void (*PFNGLCOMBINERPARAMETERINVPROC)(GLenum pname, GLint param)` | 1 | tr_arb.cpp:1 | qgl.h:403 extern PFNGLCOMBINERPARAMETERINVPROC; glext.h typedef |
| 25 | `qglCopyTexImage2D` | CORE | `void glCopyTexImage2D(GLenum target, GLint level, GLenum internalformat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border)` | 2 | tr_backend.cpp:1, tr_shadows.cpp:1 | qgl.h:108 #define qglCopyTexImage2D glCopyTexImage2D |
| 26 | `qglCopyTexSubImage2D` | CORE | `void glCopyTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height)` | 5 | tr_backend.cpp:5 | qgl.h:110 #define qglCopyTexSubImage2D glCopyTexSubImage2D |
| 27 | `qglCullFace` | CORE | `void glCullFace(GLenum mode)` | 9 | tr_backend.cpp:4, tr_shadows.cpp:4, tr_init.cpp:1 | qgl.h:111 #define qglCullFace glCullFace |
| 28 | `qglDeleteLists` | CORE | `void glDeleteLists(GLuint list, GLsizei range)` | 1 | tr_init.cpp:1 | qgl.h:112 #define qglDeleteLists glDeleteLists |
| 29 | `qglDeleteProgramsARB` | EXT-PFN | `void (*PFNGLDELETEPROGRAMSARBPROC)(GLsizei n, const GLuint *programs)` | 2 | tr_init.cpp:2 | qgl.h:417 extern PFNGLDELETEPROGRAMSARBPROC; glext.h typedef |
| 30 | `qglDeleteTextures` | CORE | `void glDeleteTextures(GLsizei n, const GLuint *textures)` | 4 | tr_init.cpp:3, tr_image.cpp:1 | qgl.h:113 #define qglDeleteTextures glDeleteTextures |
| 31 | `qglDepthFunc` | CORE | `void glDepthFunc(GLenum func)` | 5 | tr_backend.cpp:2, tr_shadows.cpp:2, tr_init.cpp:1 | qgl.h:114 #define qglDepthFunc glDepthFunc |
| 32 | `qglDepthMask` | CORE | `void glDepthMask(GLboolean flag)` | 3 | tr_backend.cpp:2, tr_init.cpp:1 | qgl.h:115 #define qglDepthMask glDepthMask |
| 33 | `qglDepthRange` | CORE | `void glDepthRange(GLclampd near_val, GLclampd far_val)` | 18 | tr_backend.cpp:7, tr_sky.cpp:5, tr_shade.cpp:4, tr_main.cpp:2 | qgl.h:116 #define qglDepthRange glDepthRange |
| 34 | `qglDisable` | CORE | `void glDisable(GLenum cap)` | 56 | tr_backend.cpp:30, tr_shade.cpp:9, tr_shadows.cpp:7, tr_init.cpp:5, tr_image.cpp:2, tr_WorldEffects.cpp:1, tr_cmds.cpp:1, tr_quicksprite.cpp:1 | qgl.h:117 #define qglDisable glDisable |
| 35 | `qglDisableClientState` | CORE | `void glDisableClientState(GLenum cap)` | 7 | tr_shade.cpp:6, tr_quicksprite.cpp:1 | qgl.h:118 #define qglDisableClientState glDisableClientState |
| 36 | `qglDrawArrays` | CORE | `void glDrawArrays(GLenum mode, GLint first, GLsizei count)` | 2 | tr_quicksprite.cpp:2 | qgl.h:119 #define qglDrawArrays glDrawArrays |
| 37 | `qglDrawBuffer` | CORE | `void glDrawBuffer(GLenum mode)` | 1 | tr_backend.cpp:1 | qgl.h:120 #define qglDrawBuffer glDrawBuffer |
| 38 | `qglDrawElements` | CORE | `void glDrawElements(GLenum mode, GLsizei count, GLenum type, const GLvoid *indices)` | 1 | tr_shade.cpp:1 | qgl.h:121 #define qglDrawElements glDrawElements |
| 39 | `qglEnable` | CORE | `void glEnable(GLenum cap)` | 52 | tr_backend.cpp:29, tr_shade.cpp:9, tr_shadows.cpp:5, tr_WorldEffects.cpp:2, tr_image.cpp:2, tr_init.cpp:2, tr_quicksprite.cpp:2, tr_cmds.cpp:1 | qgl.h:126 #define qglEnable glEnable |
| 40 | `qglEnableClientState` | CORE | `void glEnableClientState(GLenum cap)` | 22 | tr_shade.cpp:18, tr_quicksprite.cpp:3, tr_init.cpp:1 | qgl.h:127 #define qglEnableClientState glEnableClientState |
| 41 | `qglEnd` | CORE | `void glEnd(void)` | 24 | tr_shadows.cpp:7, tr_backend.cpp:4, tr_shade.cpp:4, tr_draw.cpp:2, tr_main.cpp:2, tr_surface.cpp:2, tr_WorldEffects.cpp:1, tr_init.cpp:1, tr_sky.cpp:1 | qgl.h:128 #define qglEnd glEnd |
| 42 | `qglEndList` | CORE | `void glEndList(void)` | 1 | tr_arb.cpp:1 | qgl.h:129 #define qglEndList glEndList |
| 43 | `qglFinalCombinerInputNV` | EXT-PFN | `void (*PFNGLFINALCOMBINERINPUTNVPROC)(GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage)` | 4 | tr_arb.cpp:4 | qgl.h:407 extern PFNGLFINALCOMBINERINPUTNVPROC; glext.h typedef |
| 44 | `qglFinish` | CORE | `void glFinish(void)` | 7 | tr_backend.cpp:5, tr_draw.cpp:2 | qgl.h:143 #define qglFinish glFinish |
| 45 | `qglFogf` | CORE | `void glFogf(GLenum pname, GLfloat param)` | 5 | tr_shade.cpp:3, tr_quicksprite.cpp:2 | qgl.h:145 #define qglFogf glFogf |
| 46 | `qglFogfv` | CORE | `void glFogfv(GLenum pname, const GLfloat *params)` | 6 | tr_shade.cpp:5, tr_quicksprite.cpp:1 | qgl.h:146 #define qglFogfv glFogfv |
| 47 | `qglFogi` | CORE | `void glFogi(GLenum pname, GLint param)` | 2 | tr_shade.cpp:2 | qgl.h:147 #define qglFogi glFogi |
| 48 | `qglGenLists` | CORE | `GLuint glGenLists(GLsizei range)` | 1 | tr_arb.cpp:1 | qgl.h:151 #define qglGenLists glGenLists |
| 49 | `qglGenProgramsARB` | EXT-PFN | `void (*PFNGLGENPROGRAMSARBPROC)(GLsizei n, GLuint *programs)` | 2 | tr_arb.cpp:2 | qgl.h:418 extern PFNGLGENPROGRAMSARBPROC; glext.h typedef |
| 50 | `qglGetDoublev` | CORE | `void glGetDoublev(GLenum pname, GLdouble *params)` | 1 — **comment-only**, see §1.2 | tr_draw.cpp:1 | qgl.h:155 #define qglGetDoublev glGetDoublev |
| 51 | `qglGetError` | CORE | `GLenum glGetError(void)` | 3 | tr_init.cpp:2, tr_cmds.cpp:1 | qgl.h:156 #define qglGetError glGetError |
| 52 | `qglGetFloatv` | CORE | `void glGetFloatv(GLenum pname, GLfloat *params)` | 1 | tr_init.cpp:1 | qgl.h:157 #define qglGetFloatv glGetFloatv |
| 53 | `qglGetIntegerv` | CORE | `void glGetIntegerv(GLenum pname, GLint *params)` | 7 | tr_init.cpp:4, tr_arb.cpp:2, tr_quicksprite.cpp:1 | qgl.h:158 #define qglGetIntegerv glGetIntegerv |
| 54 | `qglGetString` | CORE | `const GLubyte * glGetString(GLenum name)` | 6 | tr_init.cpp:4, tr_arb.cpp:2 | qgl.h:171 #define qglGetString glGetString |
| 55 | `qglIsEnabled` | CORE | `GLboolean glIsEnabled(GLenum cap)` | 3 | tr_shade.cpp:2, tr_shadows.cpp:1 | qgl.h:195 #define qglIsEnabled glIsEnabled |
| 56 | `qglLineWidth` | CORE | `void glLineWidth(GLfloat width)` | 2 | tr_surface.cpp:2 | qgl.h:207 #define qglLineWidth glLineWidth |
| 57 | `qglLoadIdentity` | CORE | `void glLoadIdentity(void)` | 9 | tr_backend.cpp:6, tr_shadows.cpp:3 | qgl.h:209 #define qglLoadIdentity glLoadIdentity |
| 58 | `qglLoadMatrixf` | CORE | `void glLoadMatrixf(const GLfloat *m)` | 7 | tr_backend.cpp:5, tr_WorldEffects.cpp:1, tr_sky.cpp:1 | qgl.h:211 #define qglLoadMatrixf glLoadMatrixf |
| 59 | `qglLockArraysEXT` | EXT-PFN | `void (*PFNGLLOCKARRAYSEXTPROC)(GLint first, GLsizei count)` | 5 | tr_shade.cpp:4, tr_quicksprite.cpp:1 | qgl.h:435 extern PFNGLLOCKARRAYSEXTPROC; glext.h typedef |
| 60 | `qglMatrixMode` | CORE | `void glMatrixMode(GLenum mode)` | 18 | tr_backend.cpp:12, tr_shadows.cpp:4, tr_WorldEffects.cpp:2 | qgl.h:226 #define qglMatrixMode glMatrixMode |
| 61 | `qglMultiTexCoord2fARB` | EXT-PFN | `void (*PFNGLMULTITEXCOORD2FARBPROC)(GLenum target, GLfloat s, GLfloat t)` | 6 | tr_backend.cpp:4, tr_shade.cpp:2 | qgl.h:398 extern PFNGLMULTITEXCOORD2FARBPROC; glext.h typedef |
| 62 | `qglNewList` | CORE | `void glNewList(GLuint list, GLenum mode)` | 1 | tr_arb.cpp:1 | qgl.h:229 #define qglNewList glNewList |
| 63 | `qglOrtho` | CORE | `void glOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble near_val, GLdouble far_val)` | 4 | tr_backend.cpp:3, tr_shadows.cpp:1 | qgl.h:241 #define qglOrtho glOrtho |
| 64 | `qglPolygonMode` | CORE | `void glPolygonMode(GLenum face, GLenum mode)` | 5 | tr_backend.cpp:2, tr_shadows.cpp:2, tr_init.cpp:1 | qgl.h:252 #define qglPolygonMode glPolygonMode |
| 65 | `qglPolygonOffset` | CORE | `void glPolygonOffset(GLfloat factor, GLfloat units)` | 2 | tr_shade.cpp:2 | qgl.h:253 #define qglPolygonOffset glPolygonOffset |
| 66 | `qglPopMatrix` | CORE | `void glPopMatrix(void)` | 9 | tr_backend.cpp:4, tr_shadows.cpp:3, tr_WorldEffects.cpp:1, tr_sky.cpp:1 | qgl.h:257 #define qglPopMatrix glPopMatrix |
| 67 | `qglProgramEnvParameter4fARB` | EXT-PFN | `void (*PFNGLPROGRAMENVPARAMETER4FARBPROC)(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w)` | 5 | tr_backend.cpp:5 | qgl.h:421 extern PFNGLPROGRAMENVPARAMETER4FARBPROC; glext.h typedef |
| 68 | `qglProgramStringARB` | EXT-PFN | `void (*PFNGLPROGRAMSTRINGARBPROC)(GLenum target, GLenum format, GLsizei len, const void *string)` | 2 | tr_arb.cpp:2 | qgl.h:415 extern PFNGLPROGRAMSTRINGARBPROC; glext.h typedef |
| 69 | `qglPushMatrix` | CORE | `void glPushMatrix(void)` | 9 | tr_backend.cpp:4, tr_shadows.cpp:3, tr_WorldEffects.cpp:1, tr_sky.cpp:1 | qgl.h:262 #define qglPushMatrix glPushMatrix |
| 70 | `qglReadPixels` | CORE | `void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels)` | 5 | tr_backend.cpp:1, tr_draw.cpp:1, tr_init.cpp:1, tr_shadows.cpp:1, tr_surface.cpp:1 | qgl.h:289 #define qglReadPixels glReadPixels |
| 71 | `qglScissor` | CORE | `void glScissor(GLint x, GLint y, GLsizei width, GLsizei height)` | 4 | tr_backend.cpp:4 | qgl.h:303 #define qglScissor glScissor |
| 72 | `qglShadeModel` | CORE | `void glShadeModel(GLenum mode)` | 1 | tr_init.cpp:1 | qgl.h:305 #define qglShadeModel glShadeModel |
| 73 | `qglStencilFunc` | CORE | `void glStencilFunc(GLenum func, GLint ref, GLuint mask)` | 5 | tr_shadows.cpp:3, tr_cmds.cpp:1, tr_shade.cpp:1 | qgl.h:306 #define qglStencilFunc glStencilFunc |
| 74 | `qglStencilMask` | CORE | `void glStencilMask(GLuint mask)` | 1 | tr_cmds.cpp:1 | qgl.h:307 #define qglStencilMask glStencilMask |
| 75 | `qglStencilOp` | CORE | `void glStencilOp(GLenum fail, GLenum zfail, GLenum zpass)` | 10 | tr_shadows.cpp:8, tr_cmds.cpp:1, tr_shade.cpp:1 | qgl.h:308 #define qglStencilOp glStencilOp |
| 76 | `qglStencilOpSeparate` | CORE+EXT-PFN (dual) | `void (*PFNGLSTENCILOPSEPARATEPROC)(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass)` | 2 | tr_shadows.cpp:2 | qgl.h:393 extern PFNGLSTENCILOPSEPARATEPROC; glext.h typedef |
| 77 | `qglTexCoord2f` | CORE | `void glTexCoord2f(GLfloat s, GLfloat t)` | 43 | tr_backend.cpp:12, tr_draw.cpp:12, tr_shadows.cpp:8, tr_WorldEffects.cpp:7, tr_init.cpp:4 | qgl.h:322 #define qglTexCoord2f glTexCoord2f |
| 78 | `qglTexCoord2fv` | CORE | `void glTexCoord2fv(const GLfloat *v)` | 3 | tr_sky.cpp:2, tr_shade.cpp:1 | qgl.h:323 #define qglTexCoord2fv glTexCoord2fv |
| 79 | `qglTexCoordPointer` | CORE | `void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *ptr)` | 14 | tr_shade.cpp:12, tr_quicksprite.cpp:2 | qgl.h:344 #define qglTexCoordPointer glTexCoordPointer |
| 80 | `qglTexEnvf` | CORE | `void glTexEnvf(GLenum target, GLenum pname, GLfloat param)` | 4 | tr_backend.cpp:4 | qgl.h:345 #define qglTexEnvf glTexEnvf |
| 81 | `qglTexImage2D` | CORE | `void glTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels)` | 9 | tr_image.cpp:6, tr_draw.cpp:2, tr_shadows.cpp:1 | qgl.h:356 #define qglTexImage2D glTexImage2D |
| 82 | `qglTexParameterf` | CORE | `void glTexParameterf(GLenum target, GLenum pname, GLfloat param)` | 21 | tr_image.cpp:11, tr_draw.cpp:8, tr_WorldEffects.cpp:2 | qgl.h:357 #define qglTexParameterf glTexParameterf |
| 83 | `qglTexParameterfv` | CORE | `void glTexParameterfv(GLenum target, GLenum pname, const GLfloat *params)` | 1 | tr_image.cpp:1 | qgl.h:358 #define qglTexParameterfv glTexParameterfv |
| 84 | `qglTexParameteri` | CORE | `void glTexParameteri(GLenum target, GLenum pname, GLint param)` | 12 | tr_image.cpp:12 | qgl.h:359 #define qglTexParameteri glTexParameteri |
| 85 | `qglTexSubImage2D` | CORE | `void glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels)` | 2 | tr_draw.cpp:2 | qgl.h:362 #define qglTexSubImage2D glTexSubImage2D |
| 86 | `qglTranslatef` | CORE | `void glTranslatef(GLfloat x, GLfloat y, GLfloat z)` | 2 | tr_sky.cpp:2 | qgl.h:364 #define qglTranslatef glTranslatef |
| 87 | `qglUnlockArraysEXT` | EXT-PFN | `void (*PFNGLUNLOCKARRAYSEXTPROC)(void)` | 5 | tr_shade.cpp:4, tr_quicksprite.cpp:1 | qgl.h:436 extern PFNGLUNLOCKARRAYSEXTPROC; glext.h typedef |
| 88 | `qglVertex2f` | CORE | `void glVertex2f(GLfloat x, GLfloat y)` | 36 | tr_backend.cpp:16, tr_draw.cpp:8, tr_shadows.cpp:8, tr_init.cpp:4 | qgl.h:367 #define qglVertex2f glVertex2f |
| 89 | `qglVertex3f` | CORE | `void glVertex3f(GLfloat x, GLfloat y, GLfloat z)` | 17 | tr_WorldEffects.cpp:7, tr_surface.cpp:6, tr_shadows.cpp:4 | qgl.h:375 #define qglVertex3f glVertex3f |
| 90 | `qglVertex3fv` | CORE | `void glVertex3fv(const GLfloat *v)` | 23 | tr_shadows.cpp:14, tr_shade.cpp:3, tr_main.cpp:2, tr_sky.cpp:2, tr_surface.cpp:2 | qgl.h:376 #define qglVertex3fv glVertex3fv |
| 91 | `qglVertexPointer` | CORE | `void glVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *ptr)` | 7 | tr_shade.cpp:5, tr_quicksprite.cpp:2 | qgl.h:389 #define qglVertexPointer glVertexPointer |
| 92 | `qglViewport` | CORE | `void glViewport(GLint x, GLint y, GLsizei width, GLsizei height)` | 2 | tr_backend.cpp:2 | qgl.h:390 #define qglViewport glViewport |

---

## 2. M0 audits

### 2a. Tessellation index width

**Question:** what index type does rd-vanilla pass to `qglDrawElements`, and what
type are the tessellation indexes built as?

**Evidence:**

- `tr_local.h:34` — `#define GL_INDEX_TYPE GL_UNSIGNED_INT`
- `tr_local.h:35` — `typedef unsigned int glIndex_t;`
- `tr_local.h:1410` — the tessellation struct (`shaderCommands_s` / `tess`) stores
  `glIndex_t indexes[SHADER_MAX_INDEXES]`
- `code/qcommon/qfiles.h:33–34` — `SHADER_MAX_VERTEXES 1000`,
  `SHADER_MAX_INDEXES (6*SHADER_MAX_VERTEXES)`; `tr_local.h:1455`
  (`RB_CHECKOVERFLOW`) flushes tessellation before `numVertexes` reaches 1000
- `tr_shade.cpp:173` — `static void R_DrawElements( int numIndexes, const glIndex_t *indexes )`;
  its single `qglDrawElements` call at `tr_shade.cpp:189–192` passes
  `GL_TRIANGLES, numIndexes, GL_INDEX_TYPE, indexes`
- `tr_shade.cpp:176–186` — `R_DrawElements` first resolves the `r_primitives` cvar
  (default `"0"` = auto, `tr_init.cpp:1586`): auto resolves to **2** (use
  `qglDrawElements`) only if `qglLockArraysEXT` is non-NULL, else to **1**
  (strip decomposition via `R_DrawStripElements`, `tr_shade.cpp:72`, calling the
  by-name `qglArrayElement`, `tr_shade.cpp:197`)

**Answer:** rd-vanilla submits **GL_UNSIGNED_INT** indexes, built as
`unsigned int glIndex_t`. Scope §2.3's requirement (accept UINT) is therefore not
hypothetical — it is the only width the tessellation path uses. Two consequences
the scope did not state:

1. **The narrowing path is provably safe for tessellation draws:** a single tess
   batch holds < 1,000 vertexes, so every index value is < 1,000 and a
   UINT→USHORT narrowing can never overflow on this path. No draw splitting is
   ever needed for tessellation; the scope's ">65,535 verts in one draw" scenario
   cannot occur through `R_DrawElements`.
2. **Under our own capability story, `qglDrawElements` is normally never called
   at all.** Because we do not advertise `GL_EXT_compiled_vertex_array` (§2c),
   `qglLockArraysEXT` stays NULL, auto mode resolves to primitives=1, and every
   tessellation draw flows through the strip/`qglArrayElement` immediate path
   instead. `qglDrawElements` remains reachable only if the archived
   `r_primitives` cvar is forced to 2. The layer must still implement it (UINT,
   with narrowing), but the **hot path under our story is
   Begin/End + ArrayElement**, which reorders §2.2/§2.3 priorities: immediate mode
   is not merely a "compatibility path" for tessellated geometry.

### 2b. Stencil wrap ops

**Question:** any use of `GL_INCR_WRAP` / `GL_DECR_WRAP` (or EXT variants) in
rd-vanilla?

**Evidence:**

- `tr_shadows.cpp:356` — `qglStencilOpSeparate(GL_FRONT, GL_KEEP, GL_INCR_WRAP, GL_KEEP);`
- `tr_shadows.cpp:357` — `qglStencilOpSeparate(GL_BACK, GL_KEEP, GL_DECR_WRAP, GL_KEEP);`
- Context: `RB_DoShadowTessEnd`, inside `#ifdef _STENCIL_REVERSE`
  (`tr_shadows.cpp:349`), and `_STENCIL_REVERSE` is defined at
  `tr_shadows.cpp:39` — this is live code, not a dead ifdef. The branch is taken
  when `glConfig.doStencilShadowsInOneDrawcall` is true (`tr_shadows.cpp:353`),
  which our layer controls via the `glStencilOpSeparate` proc probe (§2e).
  The fallback branch (`tr_shadows.cpp:361` ff.) uses plain `GL_INCR`/`GL_DECR`
  through `qglStencilOp` in two passes.
- No other wrap-op uses; the only other hits in the tree are the constant
  definitions themselves in `glext.h:330–331` and `glext.h:7718–7719`.

**Answer:** **Yes — wrap ops are used**, exactly twice, both as the depth-fail op
in the one-drawcall Carmack's-reverse stencil-shadow path. Scope §2.6's
requirement stands and is load-bearing: if our layer advertises
`glStencilOpSeparate` (setting `doStencilShadowsInOneDrawcall`), it **must**
implement INCR_WRAP/DECR_WRAP honestly (or CPU-split); silently mapping them to
KEEP would corrupt shadow volumes. The alternative disposition exists and is
renderer-supported: return NULL for `glStencilOpSeparate` and the renderer falls
back to the two-pass INCR/DECR path — a legitimate M1 decision, but it must be
made knowingly, since it doubles the shadow-edge pass.

### 2c. LockArraysEXT conditionality

**Question:** are the 5+5 `qglLockArraysEXT` / `qglUnlockArraysEXT` call sites
conditional or unconditional?

**Evidence:**

- Init gate, `tr_init.cpp:502–514` (`GLimp_InitExtensions`): both pointers are set
  to NULL first; they are loaded via `ri.GL_GetProcAddress` **only if**
  `ri.GL_ExtensionSupported( "GL_EXT_compiled_vertex_array" )` **and** the
  `r_ext_compiled_vertex_array` cvar is on. (If the extension is advertised but
  the proc load fails, init dies with `Com_Error(ERR_FATAL, "bad getprocaddress")`
  — so a layer must never advertise the extension without providing the procs.)
- Every call site is pointer-guarded:
  `tr_shade.cpp:180` (guard decides the `R_DrawElements` mode, §2a),
  `tr_shade.cpp:345`, `tr_shade.cpp:372`, `tr_shade.cpp:981`,
  `tr_shade.cpp:2109` (locks) with unlocks at `tr_shade.cpp:353`,
  `tr_shade.cpp:379`, `tr_shade.cpp:889`, `tr_shade.cpp:2159`;
  `tr_quicksprite.cpp:115` (lock) and `tr_quicksprite.cpp:162` (unlock).
  Pattern at every site: `if ( qglLockArraysEXT ) { qglLockArraysEXT( … ); }`.

**Answer:** **Fully conditional, twice over** — once at init (extension string +
cvar control whether the pointers exist at all) and once at every call site
(NULL check). Scope §2.3's worry ("the 5+5 call sites exist in the code
regardless… if M0's audit shows the calls are unconditional, this behaviour is
load-bearing") resolves the other way: **if we do not advertise
`GL_EXT_compiled_vertex_array`, the pointers stay NULL and zero lock/unlock calls
execute.** The pin-in-vertex-cache semantics in §2.3 are *not* load-bearing and
can be dropped to a link-satisfying no-op pair. The real consequence of not
advertising is §2a's: tessellation falls to the strip/ArrayElement path.

### 2d. Clip plane

**Question:** the single `qglClipPlane` / `GL_CLIP_PLANE0` call site — what is it
clipping?

**Evidence:**

- `tr_backend.cpp:564` — `qglClipPlane (GL_CLIP_PLANE0, plane2);` in
  `RB_BeginDrawingView` (`tr_backend.cpp:443`), guarded by
  `backEnd.viewParms.isPortal` (`tr_backend.cpp:549`)
- `tr_backend.cpp:550–562` — the plane is `backEnd.viewParms.portalPlane`,
  transformed into view space (`plane2` components are dot products against
  `viewParms.ori.axis[]` / `origin`), loaded after `qglLoadMatrixf( s_flipMatrix )`
- `tr_backend.cpp:565` enables `GL_CLIP_PLANE0` immediately after; the else branch
  (`tr_backend.cpp:567`) and the view-end paths (`tr_backend.cpp:992, 1705, 1877`)
  disable it; `tr_shadows.cpp:438–472` saves/restores the enable around the
  shadow pass

**Answer:** it clips the **portal view** — when the renderer draws the scene seen
through a portal/mirror surface, everything on the far side of the portal plane
is clipped so geometry behind the portal surface cannot bleed into the portal
view. It is not a water clip and it is not handled by any substitute we already
have: scope §4.3's portal substitutes are about portal *shaders'* appearance,
whereas this plane is what makes a true portal *view* geometrically correct.
Disposition recommendation for M1: since portal views are a second scene pass
(the §4.3/R2 risk), the clip plane and the portal pass stand or fall together —
if Spike A renders portal views at all, this needs a real shader-side clip
(PICA200 has no user clip planes; a TEV/discard or projected-clamp substitute
must be designed); if portal views are substituted flat per §4.3, the plane is
never enabled with a live view behind it and a logged no-op is honest. What is
not acceptable is the silent no-op while portal views render.

### 2e. Extension-probe audit (scope R10)

**Question:** every extension/capability probe in `tr_init.cpp` (plus the GLimp
side), tabulated against scope §3's capability story — does anything probe
something §3 doesn't answer? Plus verbatim verification of the glow gate.

**Method note:** in this OpenJK fork there is no in-tree win32/linux GLimp for
rd-vanilla. `ri.GL_ExtensionSupported` is a renderer-import callback
(`code/rd-common/tr_public.h:103`), wired in `code/client/cl_main.cpp:1167` to
`WIN_GL_ExtensionSupported`, implemented in `shared/sdl/sdl_window.cpp:897–899`
as a direct wrap of `SDL_GL_ExtensionSupported` — i.e. a string match against
the GL extensions string. On our port the GLimp-equivalent is ours, so **our
`qglGetString(GL_EXTENSIONS)` answer is the entire probe surface**, and
`GL_GetProcAddress` is the second, proc-level probe surface. All probes below
are in `GLimp_InitExtensions` (`tr_init.cpp:396` ff.) unless noted; most are
additionally gated by an `r_ext_*` cvar, which is user policy, not capability.

| # | Probe | Site | Feeds | §3 answer | Verdict |
|---|---|---|---|---|---|
| 1 | `GL_ARB_texture_compression` + `GL_EXT_texture_compression_s3tc`, or `GL_S3_s3tc` | `tr_init.cpp:288–289` (`GLW_InitTextureCompression`) | `glConfig.textureCompression` (defaults `TC_NONE`, `tr_init.cpp:304,310`) | §3.1: `TC_NONE`, advertise neither | ✅ Answered — absence yields TC_NONE |
| 2 | `GL_EXT_texture_env_add` | `tr_init.cpp:413` | `glConfig.textureEnvAddAvailable` | §3.1: advertised, `qtrue` | ✅ Answered |
| 3 | `GL_EXT_texture_filter_anisotropic` (+ `qglGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT)`) | `tr_init.cpp:433, 435` | `glConfig.maxTextureFilterAnisotropy` (0 if absent) | §3.1: TO-VERIFY, "report none until verified" | ✅ Answered by omission — absence is a valid, safe answer (aniso off) |
| 4 | `GL_EXT_texture_edge_clamp` | **No probe** — `glConfig.clampToEdgeAvailable = qtrue` hard-coded, `tr_init.cpp:459–460` | clamp-to-edge availability | §3.1 doesn't mention it; §2.5 implements `CLAMP_TO_EDGE` | ⚠️ Assumed, not probed — consistent with our layer, but §3 should record that the renderer *assumes* it |
| 5 | `GL_ARB_multitexture` (+ proc loads; `qglGetIntegerv(GL_MAX_TEXTURE_UNITS_ARB)`) | `tr_init.cpp:466, 476` | `glConfig.maxActiveTextures`; pointers NULLed if result ≤ 1 (`tr_init.cpp:483–489`) | §3.1: advertised; **2** units | ✅ Answered — but note the renderer reads the unit count **through our `qglGetIntegerv`**, so that query must return 2, not only the hand-written glConfig field |
| 6 | `GL_EXT_compiled_vertex_array` | `tr_init.cpp:504` | LockArrays pointers (§2c) | §3: not advertised | ✅ Answered |
| 7 | `GL_NV_register_combiners` (+ 13 proc loads + validation, `tr_init.cpp:552–558`) | `tr_init.cpp:527` (also requires `maxActiveTextures >= 2`, `tr_init.cpp:530`) | `bNVRegisterCombiners` | §3: not advertised | ✅ Answered |
| 8 | `GL_ARB_vertex_program`, `GL_ARB_fragment_program` (+ 19 shared proc loads + validation, `tr_init.cpp:603–638`) | `tr_init.cpp:580, 592` | `bARBVertexProgram`, `bARBFragmentProgram` | §3: neither advertised | ✅ Answered |
| 9 | `GL_NV_texture_rectangle` \|\| `GL_EXT_texture_rectangle` | `tr_init.cpp:651` | `bTexRectSupported` | §3: not advertised | ✅ Answered |
| 10 | Vendor/version **string** probe: ATI texture-rectangle hack | `tr_init.cpp:643–649` | `g_bTextureRectangleHack` | §3.1 doesn't mention it | ✅ Safe by construction — triggers only if vendor starts `"ATI Technologies"` **and** version starts `"1.3.3"`; our vendor string and `"1.1"` version can never match |
| 11 | `qglGetIntegerv(GL_MAX_GENERAL_COMBINERS_NV)` | `tr_init.cpp:660` | combiner count for the glow gate | Only executed if #7 already true | ✅ Dead under our story |
| 12 | **`glStencilOpSeparate` proc probe** (`ri.GL_GetProcAddress("glStencilOpSeparate")`) | `tr_init.cpp:678` | `glConfig.doStencilShadowsInOneDrawcall` (consumed `tr_shadows.cpp:353`) | **Not in §3.1's table**; §2.6 does implement `qglStencilOpSeparate` | ⚠️ **The one probe §3 doesn't explicitly answer.** Our `GL_GetProcAddress` equivalent must return a real pointer for this name (coupled to the §2b wrap-op decision), or stencil shadows silently fall back to the two-pass path |
| 13 | `qglGetString` ×4 (VENDOR/RENDERER/VERSION/EXTENSIONS) | `tr_init.cpp:716–719` (`InitOpenGL`) | `glConfig.*_string` | §3.1 defines all four answers | ✅ Answered |
| 14 | `qglGetIntegerv(GL_MAX_TEXTURE_SIZE)` | `tr_init.cpp:722` (`InitOpenGL`) | `glConfig.maxTextureSize` | §3.1: 256 | ✅ Answered — again **through `qglGetIntegerv`**: our query must return 256; the GLimp hand-write alone does not reach this field |
| 15 | `qglGetIntegerv(GL_PACK_ALIGNMENT)` | `tr_backend.cpp:816` (`RB_ReadPixels`) | screenshot row padding | Not mentioned in §3 | ⚠️ Minor — must answer the GL default (4) or screenshot/thumbnail rows misalign; trivially answered by a correct `GetIntegerv` |

**Glow gate — verbatim verification.** Scope §3.2's claim checks out. The gate is
at `tr_init.cpp:663–673` (comment at :662, "// Only allow dynamic glows/flares if
they have the hardware"):

```cpp
	if ( bTexRectSupported && bARBVertexProgram && qglActiveTextureARB && glConfig.maxActiveTextures >= 4 &&
		( ( bNVRegisterCombiners && iNumGeneralCombiners >= 2 ) || bARBFragmentProgram ) )
	{
		g_bDynamicGlowSupported = true;
	}
	else
	{
		g_bDynamicGlowSupported = false;
		ri.Cvar_Set( "r_DynamicGlow","0" );
	}
```

All four scope clauses confirmed, plus a fifth conjunct the scope's list folds
into clause 1/2 informally: **`qglActiveTextureARB` must be non-NULL** (i.e.
multitexture must be present *and* its proc load must have succeeded). Under our
story the gate fails on at least four independent conjuncts (no rectangle
textures, no ARB vertex program, maxActiveTextures = 2 < 4, no combiners and no
ARB fragment program), and the renderer itself forces `r_DynamicGlow` to 0.
§3.2's "zero implementation" disposition for the glow subsystem is sound.
One extra early-out exists above all of this: if `r_allowExtensions` is 0,
`GLimp_InitExtensions` returns at `tr_init.cpp:398–405` with glow already forced
off — irrelevant to us, noted for completeness.

**Audit answer:** nothing probes a capability §3 answers *wrongly*. Two items
are answered only outside §3.1's table — the `glStencilOpSeparate` proc probe
(#12, answered by §2.6's implementation) and `GL_PACK_ALIGNMENT` (#15, answered
by any correct `GetIntegerv`) — and one capability is assumed without a probe
(#4, clamp-to-edge). §3.1 should absorb #12 and #4 in its next revision; neither
changes the story.

### 2f. Display lists

**Question:** what do the `tr_backend` and `tr_surface` `qglCallList` sites
actually enclose — state only, or geometry?

**Evidence:**

- The **only list ever compiled** in rd-vanilla is in `ARB_InitGlowShaders`,
  `tr_arb.cpp:156–179`: `qglGenLists(1)` (:156), `qglNewList(tr.glowPShader, GL_COMPILE)`
  (:157), then **15 NV combiner state calls and nothing else** —
  `qglCombinerParameteriNV` (:158), `qglCombinerInputNV` ×8 (:161–164, 168–171),
  `qglCombinerOutputNV` ×2 (:165, 172), `qglFinalCombinerInputNV` ×4 (:175–178) —
  `qglEndList()` (:179). No vertex, no draw, no texture call inside.
  `qglGenLists`/`qglNewList`/`qglEndList` occur **nowhere else** in the tree.
  (`qglDeleteLists` at `tr_init.cpp:1806` deletes this same glow list.)
- `tr_backend.cpp:1668` — the scope's "tr_backend UI" site is actually in
  `BeginPixelShader` (`tr_backend.cpp:1655`), `GL_REGISTER_COMBINERS_NV` case,
  under the comment "Call the list with the regcom in it" (:1666). Its only
  caller with that type is `tr_backend.cpp:1735`, passing `tr.glowPShader` —
  i.e. this site replays **the glow combiner list from `tr_arb.cpp`**. It is not
  UI, and it encloses state only (the list above).
- `tr_surface.cpp:2095` — `RB_SurfaceDisplayList` calls
  `qglCallList( surf->listNum )` under the comments "all appropriate state must
  be set in RB_BeginSurface / this isn't implemented yet…" (:2093–2094).
  `srfDisplayList_t.listNum` (`tr_local.h:605–608`) is **never assigned anywhere
  in the tree**, and no code creates a display-list surface; the
  `SF_DISPLAY_LIST` dispatch entry (`tr_surface.cpp:2120`) has no producer.
  This site encloses nothing — it is an unimplemented stub path in Raven's code.
- Total `qglCallList` call sites: **2**, not the scope's 3 (scope §2.8 counts a
  `tr_arb` CallList site that does not exist; `tr_arb` only *creates* the list).

**Answer:** **state only, and barely even that.** Every display-list touchpoint
in rd-vanilla is either (a) the NV-combiner glow list — dead-by-capability under
§3, since `ARB_InitGlowShaders` only runs on the glow path and
`BeginPixelShader(GL_REGISTER_COMBINERS_NV)` is only reached with combiners
present — or (b) a never-fed stub (`RB_SurfaceDisplayList`). No list anywhere
encloses geometry. **Consequence: scope §2.8's record/replay display-list
fallback is unnecessary.** Link-satisfying no-ops for the 5 list entry points
(`qglGenLists`, `qglNewList`, `qglEndList`, `qglCallList`, `qglDeleteLists`)
are honest under our capability story, and the M1 "display-list record/replay"
work item can be cut. This also corrects scope §2.8's premise that "rd-vanilla
SP *does* use lists" in a way an empty stub would visibly break — it writes one
list, on a path our story disables, containing only combiner state for a
subsystem that does not exist on our layer.

---

## 3. picaGL design-lessons verification (scope §5.1 vs Round 2 task2)

Source checked: `~/workspace/research_notes/jedi-knight-deep/round2/task2-picagl.md`
(the Round 2 task2 document). Per the ideas-not-expression line, **no picaGL
source was opened**; every check below is against task2's document only.

| Scope §5.1 claim | task2 support | Verdict |
|---|---|---|
| Raw `GPUREG_*` backend, own GX queue/command buffers, predates/bypasses citro3d | §2.3: "Not citro3d… writes PICA200 registers directly through libctru's raw `GPUCMD_AddWrite(GPUREG_*)`… manages its own GX command queue, double command buffers" | ✅ Supported |
| One MVP vertex shader; TEV for fragment side; texture units 0–1 real, TEV 2–5 dummy/pass | §2.3: one picasso shader, "MVP uniform × position, passthrough colour + texcoord0 + texcoord1"; "texture units 0 and 1 are real, TEV stages 2–5 are set to a dummy/pass config" | ✅ Supported |
| Immediate mode as fixed attributes; non-triangle primitives silently fall through to TRIANGLE_FAN | §2.3/§4 #6: fixed attributes; "any other mode (QUADS, POLYGON, LINES, POINTS) silently falls through to TRIANGLE_FAN (master)" | ✅ Supported as a picaGL fact — **but see flag F3 below**: the live QUADS exposure in rd-vanilla is via `qglDrawArrays`, which task2's table does not caveat |
| State cached in a central struct, flushed at draw | §2.2 file map: `state.c` — "state cache + `_stateFlush()`" | ✅ Supported |
| Gap: no GL_COMBINE (silently ignored) | §4 #5: "Not implemented… COMBINE parameters are silently ignored" | ✅ Supported. Independently confirmed from our side: no `GL_COMBINE` token and no COMBINE TexEnv call exists anywhere in rd-vanilla — `GL_TexEnv` (`tr_backend.cpp:174–199`) only ever passes MODULATE/REPLACE/DECAL/ADD, matching §3.2's "never requested" claim |
| Gap: USHORT indices only, other types silently return | §4 #8, same wording in substance | ✅ Supported as a picaGL fact — **but see flag F1**: task2's reassurance attached to it does not transfer to rd-vanilla |
| Gap: stencil wrap ops → KEEP | §4 #10: "INCR_WRAP/DECR_WRAP are not converted (→ KEEP)" | ✅ Supported — and §2b shows JK *does* use wrap ops, against task2 #10's aside that "JK's stencil use must not assume them" (it does, in the one-drawcall path) |
| Gap: no mipmaps; min filters collapse; one extra level via display transfer for ≥128px | §4 #15, same substance | ✅ Supported |
| Gap: texture upload narrowness (level 0 only; RGB/RGBA+UBYTE; other pairs silently never exist) | §4 #14 (also notes RGB+USHORT_565 accepted on revamp, which scope §2.5 already reflects) | ✅ Supported |
| Gap: ReadPixels stubbed empty; consumer commented its callers out | §4 #21 | ✅ Supported |
| Gap: fog LUT hard-codes near=0.1/far=2000 | §4 #12 | ✅ Supported, with a branch caveat task2 states and the scope omits: fog exists only on the **revamp** line; on master `glFog*` are stubs entirely |
| Gap: `GetFloatv` returns modelview only | §4 #22 (revamp; master stubbed) | ✅ Supported — and our inventory softens the scope's derived requirement: the only live `qglGetFloatv` call in rd-vanilla asks for `GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT` (`tr_init.cpp:435`), not a matrix, and `qglGetDoublev` has no live calls at all (§1.2). Full matrix queries remain the right implementation, but they are not on any live path |
| Gap: display lists stubbed | §4 #19 (stubbed in `stubs.c`) | ✅ Supported as a picaGL fact — **but see flag F2**: task2's attached premise about rd-vanilla is wrong |
| Gap: no stereo in stock form; a consumer fork added it | §4 #24; §5 (DXX-3DS `pglSetStereo`) | ✅ Supported |
| Texture objects in a hash/fixed table (4,096 on revamp), VRAM-first, Morton tiling on CPU | §2.3 (hash table master / 4096-entry revamp; VRAM else linear; Morton at upload); §4 #14 | ✅ Supported |
| `GL_MAX_TEXTURE_SIZE` 256 (revamp) as the ecosystem cap | §4 #16 | ✅ Supported |
| ActiveTexture unit masked `& 0x01` (scope rejects this behaviour) | §4 #1: "mask the unit with `& 0x01` (a unit ≥2 silently wraps)" | ✅ Supported |
| `GL_VERSION` reported as `"1.1"` | §4 #23 | ✅ Supported |

**Flags — claims the round-2 document does NOT support, or supports only with a
wrong premise:**

- **F1 (load-bearing).** task2 §4 #8 says ioQuake3DS shipping "proves
  renderergl1's tessellation indices are compatible" with USHORT-only indices.
  Whatever is true of ioquake3's renderergl1, it is **not true of rd-vanilla**:
  §2a proves rd-vanilla submits `GL_UNSIGNED_INT` (`tr_local.h:34–35`). Any
  comfort the scope or later lanes take from task2 on index width must come
  from §2a's narrowing-safety argument (< 1,000 verts/batch), not from task2's
  ioQuake precedent.
- **F2.** task2 §4 #19 justifies "display lists not needed" with "rd-vanilla SP
  classic path uses neither lists nor VBOs (round-1 finding)". The tree
  contradicts the premise: rd-vanilla compiles one display list and calls
  `qglCallList` at 2 sites (§2f). The *conclusion* (no display-list work needed)
  survives, but only via §3's capability story — the glow path is dead — not
  via non-use. Scope §2.8 already half-corrected this (it kept a record/replay
  fallback); §2f completes the correction in the opposite direction (even the
  fallback is unnecessary).
- **F3.** task2's primitive caveat (§4 #6) is framed around `glBegin` modes.
  rd-vanilla's live non-triangle exposure is **`qglDrawArrays(GL_QUADS, …)`** at
  `tr_quicksprite.cpp:121` and `:153` — the quicksprite (surface-sprite) flush,
  including its fog pass — a shipping path, not a debug stray. Scope §2.2's
  "assert-and-log on QUADS" is therefore the wrong disposition for the
  client-array path: `DrawArrays` must **convert QUADS to triangle pairs**.
  (No non-triangle `qglBegin` mode was found in the inventory's call sites'
  arguments spot-check of the immediate path; Begin modes are
  TRIANGLES/STRIP/FAN as the scope expects.)

No other §5.1 row was found unsupported. In particular the three ideas the
scope builds its architecture on — citro3d instead of raw registers, one MVP
shader + TEV, shadow-state caching — are all accurately attributed to task2's
document at the idea level.

---

## 4. Net changes to implementation priorities (for the parent lane)

1. **Immediate mode is the tessellation hot path under our capability story**
   (§2a/§2c): prioritise `qglBegin`/`qglEnd`/`qglArrayElement` + vertex/colour/
   texcoord snapshot correctness ahead of `qglDrawElements` throughput.
2. **Cut the display-list record/replay fallback** (§2f) and the
   **LockArrays pin semantics** (§2c) — both reduce to link-satisfying no-ops
   under §3's story. M1 gets smaller.
3. **`qglDrawArrays` must convert GL_QUADS** (§3 F3) — quicksprites are a live
   shipping path.
4. **Stencil wrap is a real M1 decision, coupled to the `glStencilOpSeparate`
   proc probe** (§2b/§2e #12): advertise the proc + implement wrap ops, or
   withhold the proc and accept the renderer's two-pass fallback. Either is
   defensible; silence is not.
5. **`qglGetIntegerv` is a capability channel, not a formality** (§2e #5/#14):
   `GL_MAX_TEXTURE_UNITS_ARB` → 2 and `GL_MAX_TEXTURE_SIZE` → 256 must be
   answered by the query itself; the hand-written glConfig does not cover them.
