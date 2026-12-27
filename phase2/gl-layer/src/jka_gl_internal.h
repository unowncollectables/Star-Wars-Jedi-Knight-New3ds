/*
 * jka_gl_internal.h — shared internals for the clean-room GL subset layer.
 * Not part of the public API. Written from the GL 1.x specification and
 * the layer design in phase1/spike-a-gl-scope.md §2.9.
 */
#ifndef JKA_GL_INTERNAL_H
#define JKA_GL_INTERNAL_H

#include "jka_gl.h"
#include "jka_gl_platform.h" /* JkaGlSubmitStats + submit-debug API */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>

#define JKA_MAX_UNITS   2
#define JKA_TEX_SLOTS   4096   /* open-addressing texture table (names hashed) */

/* M4-2 texture row flip (phase2/m4-2-impl.md): GL texture data is
 * row 0 = top; the PICA sampler in this layer's present path reads
 * it back vertically inverted, so when this macro is 1 the staging
 * path in gl_texture.c reverses row order as data is staged for
 * C3D_TexLoadImage (retained CPU copies stay in caller order).
 * DEFAULT OFF: only the M4 build defines it (m4/Makefile +
 * build-m4-2.sh pass -DJKA_GL_FLIP_UPLOAD_ROWS=1 to the layer);
 * every harness build is bit-unaffected. The flip's scope
 * (global vs cinematic-only) is NOT yet proven for the harness
 * world — M4-2's hardware run is the discriminator. */
#ifndef JKA_GL_FLIP_UPLOAD_ROWS
#define JKA_GL_FLIP_UPLOAD_ROWS 0
#endif

/* Log once per call site (house rule: no silent no-ops; stubs log once). */
#define JKA_PASTE_(a,b) a##b
#define JKA_PASTE(a,b)  JKA_PASTE_(a,b)
#define JKA_LOG_ONCE(...) do { \
    static int JKA_PASTE(jka_once_, __LINE__); \
    if (!JKA_PASTE(jka_once_, __LINE__)) { \
        JKA_PASTE(jka_once_, __LINE__) = 1; \
        jkaGL_Log(__VA_ARGS__); \
    } } while (0)

/* One interleaved vertex format for every submission path (§2.9). */
typedef struct
{
    float pos[3];
    unsigned char col[4]; /* JK M5B57 BYTECOLOR: 0..255; the vertex shader scales by 1/255 */
    float tc[2][2];
} JkaVertex; /* 32 bytes (44 with float colours before M5B57) */

/* Array pointer record (client arrays, §2.3). */
typedef struct
{
    const GLvoid *ptr;
    GLint   size;
    GLenum  type;
    GLsizei stride;
} JkaArrayPtr;

/* Shadow state (§2.9): every §2.1/2.5/2.6 value lives here. GPU commands
 * are emitted at draw time by diffing against jkaEmitted. */
typedef struct
{
    /* enables */
    GLboolean tex2d[JKA_MAX_UNITS];
    GLboolean depthTest, blend, alphaTest, stencilTest, cullFace;
    GLboolean scissorTest, fog, polyOffsetFill, polyOffsetLine, clipPlane0;
    /* fixed-function */
    GLenum blendSrc, blendDst;
    GLenum depthFunc; GLboolean depthMask;
    GLenum alphaFunc; GLfloat alphaRef;
    GLenum stencilFunc; GLint stencilRef; GLuint stencilFuncMask;
    GLenum stFail, stZFail, stZPass;                 /* front / default */
    GLenum stFailB, stZFailB, stZPassB; GLboolean stencilSeparate;
    GLuint stencilWriteMask;
    GLenum cullMode, frontFace;
    GLenum polyMode; GLfloat polyFactor, polyUnits;
    GLint scissor[4];
    GLboolean colorMask[4];
    GLenum shadeModel; GLfloat lineWidth;
    /* fog */
    GLenum fogMode; GLfloat fogDensity, fogStart, fogEnd; GLfloat fogColor[4];
    /* texenv per unit */
    GLenum texEnvMode[JKA_MAX_UNITS];
    GLfloat texEnvColor[JKA_MAX_UNITS][4];
    GLint activeUnit, clientActiveUnit;
    /* viewport / depth range */
    GLint viewport[4]; GLdouble depthNear, depthFar;
    /* clear values */
    GLfloat clearColor[4]; GLdouble clearDepth; GLint clearStencil;
    GLenum drawBuffer;
    /* clip plane 0 (recorded fallback, §2.1) */
    GLdouble clipPlaneEq[4];
    /* client arrays */
    GLboolean vertexArray, colorArray, texCoordArray[JKA_MAX_UNITS];
    JkaArrayPtr vptr, cptr, tptr[JKA_MAX_UNITS];
    GLint lockFirst; GLsizei lockCount; GLboolean locked;
} JkaState;

extern JkaState jkaState;
extern JkaState jkaEmitted;
extern GLboolean jkaEmittedValid;

void jkaSetError(GLenum e);
void jkaStateReset(void);

/* Matrices (gl_matrix.c) */
void jkaMtxReset(void);
void jkaMtxGet(GLenum mode, GLfloat out[16]);       /* column-major top of stack */
void jkaMtxGetMVP(GLfloat out[16]);                 /* column-major P * MV */

/* Textures (gl_texture.c) */
void  jkaTexReset(void);
void *jkaTexBoundC3D(int unit);                     /* C3D_Tex* or NULL (opaque) */
int   jkaTexBoundHasImage(int unit);
GLuint jkaTexDebugBoundName(int unit);              /* Build 12 state log */
int    jkaTexDebugMean(GLuint name, float outRGBA[4], int *outW, int *outH); /* M4-3 census: mean colour of the retained level-0 CPU copy (GL order), 0 if none */
int    jkaTexDebugBoundLevels(int unit);            /* allocated mip levels, -1 if none */
GLenum jkaTexDebugBoundMinFilter(int unit);         /* M4-4 CENSUS2: bound texture's recorded min filter, 0 if none */
/* M4-2: TexSubImage2D counters (gl_texture.c) — applied = merged
 * into the retained CPU copy + full level-0 re-upload staged;
 * dropped = level != 0, no CPU copy, or bad format (logged). */
extern volatile unsigned int jkaGlTexSubApplied;
extern volatile unsigned int jkaGlTexSubDropped;
void   jkaTexReassert(int unit);                    /* Build 15: rewrite the bound texture's C3D_Tex GPU-visible fields from layer records (bind-time, in emitState) */
int    jkaTexVramDue(void);                         /* M5B62 VRAMTEX (gl_texture.c) */
void   jkaTexVramPromote(void);                     /* M5B62 VRAMTEX */
void   jkaTexMipStep(void);                         /* M5B63 MIPS (gl_texture.c) */
int    jkaPtrInWcArena(const void *p);               /* M5B63 WORLDCACHE (gl_core.c) */
JkaVertex *jkaGLWcArena(int wantVerts, int *gotVerts); /* M5B63 WORLDCACHE */
void   jkaTexFrameTick(void);                       /* M4-5: advance the frame counter that ages the retired GPU-object/staging-buffer list (gl_texture.c); called from jkaBackend_BeginFrame */
void   jkaTexFloorLog(int unit, const char *when);  /* Build 15 FLOORLOG/TEXLIVE readback for watched textures 2097/2098 */
/* M4-7: jkaSentinelPresentHook deleted with the sentinel section. */

/* Backend (gl_core.c; citro3d under __3DS__, no-op recording under
 * JKA_GL_NO_BACKEND for host syntax/symbol checks) */
int      jkaBackend_Init(void);
void     jkaBackend_Shutdown(void);
void     jkaBackend_BeginFrame(void);
int      jkaBackend_TexMaybeInFlight(const void *c3dTex); /* M5B59 EARLYKICK: a queued draw may read this texture */
void     jkaBackend_KickSync(void); /* M5B59 EARLYKICK: wait for the work already handed to the GPU this frame */
void     jkaBackend_EnsureFrame(void); /* M5B54 LATEBEGIN: open a deferred frame now (texture changes, draws) */
extern volatile unsigned jkaTexUploadGen; /* JK M5B55 TEXUNIT: bumped by every GPU texture write (gl_texture.c) */
void     jkaBackend_Present(int eye);
void     jkaBackend_Clear(GLbitfield mask);
void     jkaBackend_Finish(void);
void     jkaBackend_Submit(const JkaVertex *verts, int count); /* triangles only */
/* Night-shift perf (candidates 1+3): indexed submission + direct
 * buffer access. SubmitIndexed submits vertCount unique verts with
 * indexCount u16 indices (triangle list); the submit census counts
 * indexCount verts so lvert stays comparable with the expanded
 * path. DirectVerts/DirectIndices RESERVE space in the backend's
 * geometry staging rings when the requested count fits (3DS only;
 * NULL on host builds), letting gl_draw.c fetch straight into ring
 * memory and deleting the drawChunks memcpy; the submit then draws
 * from the reserved offset in place. M5B4: the rings are
 * append-allocated under a flush-before-reuse fence (see gl_core.c's
 * ring note) — the returned pointer is a reservation, not the base
 * of a per-draw rewrite buffer. */
void     jkaBackend_SubmitIndexed(const JkaVertex *verts, int vertCount,
                                  const unsigned short *indices, int indexCount);
JkaVertex *jkaBackend_DirectVerts(int vertCount);
unsigned short *jkaBackend_DirectIndices(int indexCount);
unsigned jkaBackend_FrameCount(void);
int      jkaBackend_InFrame(void);

/* Submit instrumentation (Build 13, Lane B — m3-ghoul2-flush-audit.md):
 * pure timing/count accumulators inside jkaBackend_Submit, split by a
 * caller-supplied class hint (0 = world/other, 1 = ghoul2). emitTicks
 * covers emitState() calls only; drawTicks covers drawChunks() calls
 * only; the rest of Submit (state memcmp, uploadMvp, citro3d's
 * UpdateContext inside C3D_DrawArrays is inside drawChunks' call) is
 * the derivable residual totalSubmit - emit - draw when compared
 * against the renderer's RB_EndSurface brackets. No behaviour change.
 * JkaGlSubmitStats itself is defined in jka_gl_platform.h (the public
 * debug surface, same pattern as the clip/state log arms). */
extern volatile unsigned long long jkaGlSubmitEmitTicks;
extern volatile unsigned long long jkaGlSubmitDrawTicks;
extern volatile unsigned int jkaGlSubmitCount[2];
extern volatile unsigned int jkaGlEmitCount[2];
extern volatile unsigned int jkaGlSubmitVerts[2];
extern volatile int jkaGlSubmitClass;

/* Build 14 fetch instrumentation (gl_draw.c, m3-flush2-lane-b.md):
 * ticks + vertex counts for the DrawElements/DrawArrays fetch loops
 * (the per-index vertex fetch/conversion that runs BEFORE
 * jkaBackend_Submit, hence outside the emit/draw brackets above),
 * split generic vs fast path. */
extern volatile unsigned long long jkaGlFetchTicks;
extern volatile unsigned int jkaGlFetchVerts;
extern volatile unsigned int jkaGlFetchFastVerts;
extern volatile unsigned int jkaGlFetchUniqueVerts;

void jkaGLDebugSetSubmitClass(int cls);
void jkaGLDebugGetSubmitStats(JkaGlSubmitStats *out);
void jkaGLDebugResetSubmitStats(void);

#endif /* JKA_GL_INTERNAL_H */
