/*
 * gl_core.c — log hook, error flag, capability strings, clear/finish,
 * platform seam, and the citro3d backend (frame management, draw-time
 * state emission, TEV programming, triangle submission).
 *
 * Key backend decisions, all from the scope doc + citro3d docs:
 *  - Shadow state is diffed against the last-emitted copy at draw time;
 *    redundant GL state changes cost a struct write only (§2.9).
 *  - GL clip space is folded into PICA200's conventions on the CPU
 *    (jkaClipRows): clip.x takes the GL MVP's Y row verbatim and
 *    clip.y takes the negated X row (the fixed framebuffer tilt —
 *    the same construction as citro3d's Mtx_OrthoTilt/PerspTilt),
 *    and the Z row is remapped so GL NDC z in [-1,1] lands in
 *    PICA200's clip-z range [-1, 0] (near = -1, far = 0; verified
 *    against citro3d's own tilt matrices — see
 *    phase2/clip-space-analysis-build6.md). Buffer depth is -z/w
 *    (1.0 at the near plane), so depth-test functions are emitted
 *    flipped (GL_LESS -> GPU_GREATER, etc.). Alpha/stencil compares
 *    are value-based and are NOT flipped. The transformed rows are
 *    uploaded verbatim as the shader's uniform rows:
 *    C3D_FVUnifMtxNx4 is a plain struct copy (ptr[i] = mtx->r[i]),
 *    so no transposition may happen on this side either.
 *  - Stencil wrap ops are REAL: GPU_STENCIL_INCR_WRAP / DECR_WRAP
 *    exist in the PICA200 stencil-op encoding. Front/back-separate
 *    stencil ops are NOT in the hardware (a single GPUREG_STENCIL_OP
 *    register) — when separate ops differ, the draw is split into two
 *    cull-separated passes at submission time, which reproduces
 *    two-sided stencil exactly (scope §2.6's "split the pass" route).
 *    This matters: the renderer's StencilOpSeparate proc probe
 *    resolves under our static retarget, so the one-drawcall
 *    Carmack's-reverse path (INCR_WRAP front / DECR_WRAP back) is
 *    live and depends on this (audit §2b/§2e #12).
 *  - citro3d exposes no polygon-offset / depth-bias call, so the
 *    PolygonOffset UNITS term is folded into the MVP Z row in
 *    jkaClipRows (M1); the factor term stays recorded-only (it needs
 *    per-fragment depth slope). DepthRange is folded the same way.
 */
#include "jka_gl_internal.h"
#include "jka_gl_platform.h"

#ifndef JKA_GL_NO_BACKEND
#include <3ds.h>
#include <citro3d.h>
#include "vshader_shbin.h"
#define JKA_HAVE_C3D 1
#endif

/* ------------------------------------------------------------------ */
/* Log hook + sticky error                                             */
/* ------------------------------------------------------------------ */
static void jkaDefaultLog(const char *line)
{
    fprintf(stderr, "%s\n", line);
    fflush(stderr);
}

static jkaGLLogFn jkaLogFn = jkaDefaultLog;
static GLenum     jkaErrorFlag = GL_NO_ERROR;

void jkaGL_SetLogFn(jkaGLLogFn fn) { jkaLogFn = fn ? fn : jkaDefaultLog; }

void jkaGL_Log(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    jkaLogFn(buf);
}

void jkaSetError(GLenum e)
{
    if (jkaErrorFlag == GL_NO_ERROR) jkaErrorFlag = e; /* first error sticks */
}

GLenum jkaGLGetError(void)
{
    GLenum e = jkaErrorFlag;
    jkaErrorFlag = GL_NO_ERROR;
    return e;
}

/* ------------------------------------------------------------------ */
/* Capability story (§3.1) — verbatim strings.                         */
/* ------------------------------------------------------------------ */
const GLubyte *jkaGLGetString(GLenum name)
{
    switch (name)
    {
    case GL_VERSION:    return (const GLubyte*)"1.1";
    case GL_VENDOR:     return (const GLubyte*)"Jedi Knight 3DS Project";
    case GL_RENDERER:   return (const GLubyte*)"DMP PICA200 (clean-room GL subset)";
    /* Build 13: GL_EXT_compiled_vertex_array advertised deliberately
     * (m3-ghoul2-flush-audit.md §5): the layer's DrawElements path is
     * fully implemented and LockArrays is bookkeeping-only by design,
     * which the extension's contract permits; advertising it flips
     * rd-vanilla's R_DrawElements from the per-triangle strip path
     * (~1 submit per triangle) to one DrawElements per stage. */
    case GL_EXTENSIONS: return (const GLubyte*)"GL_ARB_multitexture GL_EXT_texture_env_add GL_EXT_compiled_vertex_array";
    default:
        jkaSetError(GL_INVALID_ENUM);
        return NULL;
    }
}

/* ------------------------------------------------------------------ */
/* Clear family (§2.7)                                                 */
/* ------------------------------------------------------------------ */
static GLbitfield jkaPendingClear = 0;

void jkaGLClearColor(GLclampf r, GLclampf g, GLclampf b, GLclampf a)
{
    jkaState.clearColor[0] = r; jkaState.clearColor[1] = g;
    jkaState.clearColor[2] = b; jkaState.clearColor[3] = a;
}
void jkaGLClearDepth(GLclampd depth)
{
    if (depth < 0.0) depth = 0.0;
    if (depth > 1.0) depth = 1.0;
    jkaState.clearDepth = depth;
}
void jkaGLClearStencil(GLint s) { jkaState.clearStencil = s; }

void jkaGLClear(GLbitfield mask)
{
    if (mask & ~(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT))
    { jkaSetError(GL_INVALID_VALUE); return; }
    if (jkaBackend_InFrame())
        jkaBackend_Clear(mask);
    else
        jkaPendingClear |= mask; /* applied at next BeginFrame */
}

void jkaGLFinish(void)
{
    jkaBackend_Finish();
}

/* ------------------------------------------------------------------ */
/* Platform seam (jka_gl_platform.h)                                   */
/* ------------------------------------------------------------------ */
int jkaGL_PlatformInit(void)
{
    jkaStateReset();
    jkaMtxReset();
    jkaTexReset();
    jkaErrorFlag = GL_NO_ERROR;
    jkaPendingClear = 0;
    if (!jkaBackend_Init())
    {
        jkaGL_Log("jkaGL: platform init FAILED (backend)");
        return 0;
    }
    jkaGL_Log("jkaGL: init ok — GL_VERSION=%s RENDERER=%s EXTENSIONS=%s MAX_TEXTURE_SIZE=512 MAX_TEXTURE_UNITS=2",
              jkaGLGetString(GL_VERSION), jkaGLGetString(GL_RENDERER), jkaGLGetString(GL_EXTENSIONS));
#if JKA_GL_FLIP_UPLOAD_ROWS
    jkaGL_Log("jkaGL: JKA_GL_FLIP_UPLOAD_ROWS=1 compiled in (M4-2): texture rows reversed at upload staging; CPU copies stay in caller order");
#endif
    return 1;
}

void jkaGL_PlatformBeginFrame(void)
{
    jkaBackend_BeginFrame();
    if (jkaPendingClear)
    {
        jkaBackend_Clear(jkaPendingClear);
        jkaPendingClear = 0;
    }
}

void jkaGL_PlatformPresent(int eye) { jkaBackend_Present(eye); }

void jkaGL_PlatformShutdown(void)
{
    jkaBackend_Shutdown();
    jkaTexReset();
}

unsigned jkaGL_PlatformFrameCount(void) { return jkaBackend_FrameCount(); }

/* ------------------------------------------------------------------ */
/* Submit instrumentation (Build 13, Lane B — pure accumulators;     */
/* see jka_gl_internal.h. Incremented only in the citro3d backend's  */
/* jkaBackend_Submit; the NO_BACKEND host stub leaves them zero.     */
/* Build 14: the fetch accumulators (jkaGlFetch*, defined in         */
/* gl_draw.c) are read/reset here through the same getter/reset.)    */
/* ------------------------------------------------------------------ */
volatile unsigned long long jkaGlSubmitEmitTicks = 0;
volatile unsigned long long jkaGlSubmitDrawTicks = 0;
volatile unsigned int jkaGlSubmitCount[2] = { 0, 0 };
volatile unsigned int jkaGlEmitCount[2] = { 0, 0 };
volatile unsigned int jkaGlSubmitVerts[2] = { 0, 0 };
volatile int jkaGlSubmitClass = 0;

/* M5B5 PREVIEWDRAW counters (see jkaSubmitInternal): submits
 * that arrived under a sub-rect viewport — the character
 * preview's signature — and their vertex total, since boot.
 * Never reset by jkaGLDebugResetSubmitStats: the host report
 * reads them as since-boot totals. */
volatile unsigned int jkaPreviewSubmits = 0;
volatile unsigned int jkaPreviewVerts = 0;

void jkaGLDebugPreviewDraws(unsigned *submits, unsigned *verts)
{
    if (submits) *submits = jkaPreviewSubmits;
    if (verts) *verts = jkaPreviewVerts;
}

void jkaGLDebugSetSubmitClass(int cls) { jkaGlSubmitClass = cls ? 1 : 0; }

void jkaGLDebugGetSubmitStats(JkaGlSubmitStats *out)
{
    if (!out) return;
    out->emitTicks = jkaGlSubmitEmitTicks;
    out->drawTicks = jkaGlSubmitDrawTicks;
    out->submits[0] = jkaGlSubmitCount[0];
    out->submits[1] = jkaGlSubmitCount[1];
    out->emits[0] = jkaGlEmitCount[0];
    out->emits[1] = jkaGlEmitCount[1];
    out->verts[0] = jkaGlSubmitVerts[0];
    out->verts[1] = jkaGlSubmitVerts[1];
    out->fetchTicks = jkaGlFetchTicks;
    out->fetchVerts = jkaGlFetchVerts;
    out->fetchFastVerts = jkaGlFetchFastVerts;
    out->fetchUniqueVerts = jkaGlFetchUniqueVerts;
}

void jkaGLDebugResetSubmitStats(void)
{
    jkaGlSubmitEmitTicks = 0;
    jkaGlSubmitDrawTicks = 0;
    jkaGlSubmitCount[0] = jkaGlSubmitCount[1] = 0;
    jkaGlEmitCount[0] = jkaGlEmitCount[1] = 0;
    jkaGlSubmitVerts[0] = jkaGlSubmitVerts[1] = 0;
    jkaGlFetchTicks = 0;
    jkaGlFetchVerts = 0;
    jkaGlFetchFastVerts = 0;
    jkaGlFetchUniqueVerts = 0;
}

/* ================================================================== */
/* Backend                                                             */
/* ================================================================== */
#ifdef JKA_HAVE_C3D

#define JKA_SCREEN_W 400
#define JKA_SCREEN_H 240
#define JKA_VBUF_VERTS 65536
#define JKA_IBUF_INDICES 65536 /* u16 index buffer for the indexed path */

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

static C3D_RenderTarget *jkaTarget = NULL;
static DVLB_s           *jkaDvlb = NULL;
static shaderProgram_s   jkaProgram;
static int               jkaULocMvp = -1;
static JkaVertex        *jkaVBuf = NULL;
static unsigned short   *jkaIBuf = NULL;
/* M5B4 GEOMETRY STAGING RING (phase2/cheatsheet-quake3ds-audit.md
 * §2/§6): jkaVBuf/jkaIBuf are no longer rewritten from offset 0 by
 * every submission. They are append rings: within a frame, each
 * submission's geometry is placed at the cursor and the cursor
 * advances; a region is reused only after a fence that postdates
 * every draw referencing it. The two cursors are INDEPENDENT — a
 * wrap of one ring flushes (frame end + SYNCDRAW restart) and
 * resets only its own cursor; the other ring's contents and cursor
 * are untouched, so an indexed draw's vertices survive the fences
 * its own index chunks force. Cursors reset at BeginFrame (whose
 * SYNCDRAW fences the previous frame). High-waters and the flush
 * count are the hardware log's proof the discipline engaged
 * (jkaGLDebugRingStats, read by the host at MAP REACHED and in its
 * periodic report). */
static int               jkaVCursor = 0;     /* next free vertex slot in jkaVBuf */
static int               jkaICursor = 0;     /* next free index slot in jkaIBuf */
static unsigned          jkaRingVHigh = 0;   /* high-water of jkaVCursor since boot */
static unsigned          jkaRingIHigh = 0;   /* high-water of jkaICursor since boot */
static unsigned          jkaRingFlushes = 0; /* ring fences since boot */
static int               jkaInFrame = 0;
static unsigned          jkaFrames = 0;
static C3D_FogLut        jkaFogLut;
static int               jkaFogLutValid = 0;
static GLfloat           jkaFogKey[9]; /* every input the LUT data depends on */

/* M4-4 probe arms (phase2/m4-3-artabsence.md §7): host-set, one menu
 * frame each, sequenced by the host (client_boot.cpp). Declared here
 * because BeginFrame (ordinal reset), emitState (depth kill) and
 * jkaSubmitInternal (emit-all / isolation) all consume them; the
 * setters + CENSUS2 logger live with the census section below. All
 * zero/off unless the M4-4 host arms them — harness builds never do,
 * so their behaviour is bit-unaffected. */
static int               jkaProbeDepthKill = 0;   /* emitState: force depthTest off */
static int               jkaProbeEmitAll = 0;     /* submit: full emitState per submit */
static int               jkaProbeIsolate = -1;    /* submit ordinal to keep; -1 = off */
static int               jkaProbeFrameSubmitIdx = 0; /* submits seen in the current frame */

static u32 packRGBA8(float r, float g, float b, float a)
{
    if (r < 0) r = 0;
    if (r > 1) r = 1;
    if (g < 0) g = 0;
    if (g > 1) g = 1;
    if (b < 0) b = 0;
    if (b > 1) b = 1;
    if (a < 0) a = 0;
    if (a > 1) a = 1;
    return ((u32)(r * 255.0f) << 24) | ((u32)(g * 255.0f) << 16) |
           ((u32)(b * 255.0f) << 8) | (u32)(a * 255.0f);
}

int jkaBackend_Init(void)
{
    C3D_AttrInfo *attr;
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
    { jkaGL_Log("jkaGL: C3D_Init failed"); return 0; }

    jkaTarget = C3D_RenderTargetCreate(JKA_SCREEN_H, JKA_SCREEN_W, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (!jkaTarget)
    { jkaGL_Log("jkaGL: C3D_RenderTargetCreate failed"); C3D_Fini(); return 0; }
    C3D_RenderTargetSetOutput(jkaTarget, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

    jkaDvlb = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
    if (!jkaDvlb)
    { jkaGL_Log("jkaGL: DVLB_ParseFile failed"); return 0; }
    shaderProgramInit(&jkaProgram);
    shaderProgramSetVsh(&jkaProgram, &jkaDvlb->DVLE[0]);
    C3D_BindProgram(&jkaProgram);
    jkaULocMvp = shaderInstanceGetUniformLocation(jkaProgram.vertexShader, "mvp");
    if (jkaULocMvp < 0)
    { jkaGL_Log("jkaGL: vertex shader has no 'mvp' uniform"); return 0; }

    attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 3); /* v0 position */
    AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 4); /* v1 colour */
    AttrInfo_AddLoader(attr, 2, GPU_FLOAT, 2); /* v2 texcoord0 */
    AttrInfo_AddLoader(attr, 3, GPU_FLOAT, 2); /* v3 texcoord1 */

    C3D_FragOpMode(GPU_FRAGOPMODE_GL);

    jkaVBuf = (JkaVertex*)linearAlloc(JKA_VBUF_VERTS * sizeof(JkaVertex));
    if (!jkaVBuf)
    { jkaGL_Log("jkaGL: linearAlloc of vertex buffer (%d verts) failed", JKA_VBUF_VERTS); return 0; }

    jkaIBuf = (unsigned short*)linearAlloc(JKA_IBUF_INDICES * sizeof(unsigned short));
    if (!jkaIBuf)
    { jkaGL_Log("jkaGL: linearAlloc of index buffer (%d indices) failed", JKA_IBUF_INDICES); return 0; }

    jkaFogLutValid = 0;
    jkaInFrame = 0;
    jkaFrames = 0;
    jkaVCursor = 0;
    jkaICursor = 0;
    jkaRingVHigh = 0;
    jkaRingIHigh = 0;
    jkaRingFlushes = 0;
    return 1;
}

void jkaBackend_Shutdown(void)
{
    if (jkaVBuf) { linearFree(jkaVBuf); jkaVBuf = NULL; }
    if (jkaIBuf) { linearFree(jkaIBuf); jkaIBuf = NULL; }
    if (jkaTarget) { C3D_RenderTargetDelete(jkaTarget); jkaTarget = NULL; }
    shaderProgramFree(&jkaProgram);
    if (jkaDvlb) { DVLB_Free(jkaDvlb); jkaDvlb = NULL; }
    C3D_Fini();
    jkaInFrame = 0;
}

void jkaBackend_BeginFrame(void)
{
    if (!jkaTarget) return;
    /* Registry class 13 (programme-support/audit-greps-jk.md), fixed
     * in M4-4: begin is now IDEMPOTENT and the C3D_FrameBegin return
     * is TESTED. Previously the return was discarded and a re-entrant
     * begin on an open frame proceeded exactly as if a new frame had
     * begun (DrawOn re-issued, jkaEmittedValid reset) — Sam's queue-
     * accumulation shape, kept symptom-free only by caller
     * discipline. Callers that deliberately re-entered begin on an
     * open frame (WIN_Present's double-begin, LoadScreen's interleave)
     * now get a well-defined no-op; the double-begin itself is
     * removed in sys_3ds_window.cpp. */
    if (jkaInFrame) return; /* a frame is already open: nothing to do */
    if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW))
    {
        /* citro3d says a frame IS in progress although jkaInFrame was
         * 0 — the two frame states have desynced. Do not pretend a
         * fresh frame began (no queue reset happened); re-sync to
         * the frame that demonstrably exists and log it (once), so
         * the desync is evidence, not a silent Sam-shaped trap. */
        JKA_LOG_ONCE("jkaGL: C3D_FrameBegin returned FALSE with no frame open in the layer — frame-state desync; re-syncing to citro3d's open frame (class 13)");
        C3D_FrameDrawOn(jkaTarget);
        jkaTexFrameTick(); /* M4-5: age the retired GPU-object/stage list */
        jkaInFrame = 1;
        jkaEmittedValid = GL_FALSE;
        jkaProbeFrameSubmitIdx = 0;
        jkaVCursor = 0; /* M5B4 ring: SYNCDRAW above fenced the previous frame */
        jkaICursor = 0;
        return;
    }
    C3D_FrameDrawOn(jkaTarget);
    jkaTexFrameTick(); /* M4-5: age the retired GPU-object/stage list */
    jkaInFrame = 1;
    jkaEmittedValid = GL_FALSE; /* re-emit all state on the frame's first draw */
    jkaProbeFrameSubmitIdx = 0; /* M4-4 probe: per-frame submit ordinal */
    jkaVCursor = 0; /* M5B4 ring: the SYNCDRAW begin fenced the previous
                     * frame, so both rings restart at offset 0 */
    jkaICursor = 0;
}

void jkaBackend_Present(int eye)
{
    if (eye != 0)
        JKA_LOG_ONCE("jkaGL: Present(eye=%d) — Spike A is mono; rendering eye 0 only (scope R6)", eye);
    if (!jkaInFrame) return;
    /* M4-7: the M4-6 sentinel present hook that ran here is deleted
     * with the sentinel section (gl_texture.c). */
    C3D_FrameEnd(0);
    jkaInFrame = 0;
    jkaFrames++;
}

int jkaBackend_InFrame(void) { return jkaInFrame; }
unsigned jkaBackend_FrameCount(void) { return jkaFrames; }

void jkaBackend_Finish(void)
{
    /* Real fence when outside a frame (C3D_FrameSync waits for the GPU
     * frame-completion signal). Inside a frame citro3d offers no
     * mid-frame fence; commands flush at FrameEnd — logged once. */
    if (jkaInFrame)
        JKA_LOG_ONCE("jkaGL: Finish inside a frame: citro3d has no mid-frame fence; commands flush at FrameEnd (frame-granularity Finish)");
    else if (jkaTarget)
        C3D_FrameSync();
}

void jkaBackend_Clear(GLbitfield mask)
{
    C3D_ClearBits bits = 0;
    u32 depthWord;
    if (!jkaTarget || !jkaInFrame) return;
    if (mask & GL_COLOR_BUFFER_BIT) bits |= C3D_CLEAR_COLOR;
    if (mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT)) bits |= C3D_CLEAR_DEPTH;
    if (!bits) return;
    /* Depth buffer word: inverted depth (1.0 at near) in the top 24 bits,
     * stencil in the low 8 (PICA200 DEPTH24_STENCIL8 layout). */
    depthWord = ((u32)((1.0 - jkaState.clearDepth) * 16777215.0) << 8) |
                (u32)(jkaState.clearStencil & 0xFF);
    C3D_RenderTargetClear(jkaTarget, bits,
                          packRGBA8(jkaState.clearColor[0], jkaState.clearColor[1],
                                    jkaState.clearColor[2], jkaState.clearColor[3]),
                          depthWord);
}

/* --- enum mapping ------------------------------------------------- */
static GPU_TESTFUNC mapTestFunc(GLenum f)
{
    switch (f)
    {
    case GL_NEVER: return GPU_NEVER;   case GL_LESS: return GPU_LESS;
    case GL_EQUAL: return GPU_EQUAL;   case GL_LEQUAL: return GPU_LEQUAL;
    case GL_GREATER: return GPU_GREATER; case GL_NOTEQUAL: return GPU_NOTEQUAL;
    case GL_GEQUAL: return GPU_GEQUAL; default: return GPU_ALWAYS;
    }
}
/* Depth compares flip: GL z (near=-1) vs buffer depth (near=1). */
static GPU_TESTFUNC mapDepthFunc(GLenum f)
{
    switch (f)
    {
    case GL_NEVER: return GPU_NEVER;   case GL_LESS: return GPU_GREATER;
    case GL_EQUAL: return GPU_EQUAL;   case GL_LEQUAL: return GPU_GEQUAL;
    case GL_GREATER: return GPU_LESS;  case GL_NOTEQUAL: return GPU_NOTEQUAL;
    case GL_GEQUAL: return GPU_LEQUAL; default: return GPU_ALWAYS;
    }
}
static GPU_STENCILOP mapStencilOp(GLenum op)
{
    switch (op)
    {
    case GL_ZERO: return GPU_STENCIL_ZERO;
    case GL_REPLACE: return GPU_STENCIL_REPLACE;
    case GL_INCR: return GPU_STENCIL_INCR;         /* saturating, as GL */
    case GL_DECR: return GPU_STENCIL_DECR;         /* saturating, as GL */
    case GL_INVERT: return GPU_STENCIL_INVERT;
    case GL_INCR_WRAP: return GPU_STENCIL_INCR_WRAP; /* REAL wrap op */
    case GL_DECR_WRAP: return GPU_STENCIL_DECR_WRAP; /* REAL wrap op */
    default: return GPU_STENCIL_KEEP;
    }
}
static GPU_BLENDFACTOR mapBlendFactor(GLenum f, int isAlpha)
{
    switch (f)
    {
    case GL_ZERO: return GPU_ZERO;
    case GL_SRC_COLOR: return GPU_SRC_COLOR;
    case GL_ONE_MINUS_SRC_COLOR: return GPU_ONE_MINUS_SRC_COLOR;
    case GL_SRC_ALPHA: return GPU_SRC_ALPHA;
    case GL_ONE_MINUS_SRC_ALPHA: return GPU_ONE_MINUS_SRC_ALPHA;
    case GL_DST_ALPHA: return GPU_DST_ALPHA;
    case GL_ONE_MINUS_DST_ALPHA: return GPU_ONE_MINUS_DST_ALPHA;
    case GL_DST_COLOR: return GPU_DST_COLOR;
    case GL_ONE_MINUS_DST_COLOR: return GPU_ONE_MINUS_DST_COLOR;
    case GL_SRC_ALPHA_SATURATE: return isAlpha ? GPU_ONE : GPU_SRC_ALPHA_SATURATE;
    default: return GPU_ONE;
    }
}
/* GPU cull mode that culls the given GL face class, honouring FrontFace. */
static GPU_CULLMODE gpuCullFor(GLenum glFaceToCull, GLenum frontFace)
{
    int physicalFront = (glFaceToCull == GL_FRONT) == (frontFace == GL_CCW);
    return physicalFront ? GPU_CULL_FRONT_CCW : GPU_CULL_BACK_CCW;
}

/* --- fog LUT -------------------------------------------------------- */
static void extractNearFar(float *nearOut, float *farOut, int *isPersp)
{
    GLfloat p[16];
    jkaMtxGet(GL_PROJECTION, p);
    *isPersp = (p[11] == -1.0f);
    if (*isPersp)
    {
        float n = p[14] / (p[10] - 1.0f);
        float f = p[14] / (p[10] + 1.0f);
        if (f > n && n > 0.0f) { *nearOut = n; *farOut = f; return; }
    } else if (p[10] != 0.0f) {
        /* Ortho: A = m[10] = -2/(f-n), B = m[14] = -(f+n)/(f-n),
         * so n = (B+1)/A and f = (B-1)/A. */
        float n = (p[14] + 1.0f) / p[10];
        float f = (p[14] - 1.0f) / p[10];
        if (f > n && n >= 0.0f) { *nearOut = n; *farOut = f; return; }
    }
    /* Fall back to the fog window itself rather than invented constants. */
    *nearOut = jkaState.fogStart;
    *farOut = jkaState.fogEnd > jkaState.fogStart ? jkaState.fogEnd : jkaState.fogStart + 1.0f;
    *isPersp = 0;
}

static void fogEmit(void)
{
    float nearZ, farZ;
    int persp;
    float key[9];
    if (!jkaState.fog)
    {
        if (!jkaEmittedValid || jkaEmitted.fog)
            C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
        return;
    }
    extractNearFar(&nearZ, &farZ, &persp);
    key[0] = (float)jkaState.fogMode; key[1] = jkaState.fogDensity;
    key[2] = jkaState.fogStart; key[3] = jkaState.fogEnd;
    key[4] = nearZ; key[5] = farZ; key[6] = (float)persp;
    key[7] = (float)jkaState.depthNear; key[8] = (float)jkaState.depthFar;
    if (!jkaFogLutValid || memcmp(key, jkaFogKey, sizeof(key)) != 0)
    {
        /* The hardware table is 128 entries of (value, difference):
         * FogLut_FromArray reads data[0..127] as the values at buffer
         * depths k/128 and data[128..255] as the per-step differences
         * — the layout FogLut_Exp builds (verified against the
         * installed libcitro3d.a; m1-audit-fog.md §1c). Stored values
         * are GL VISIBILITY factors, the weight the hardware puts on
         * the fragment colour: 1 = unfogged, 0 = fully fogged (§1b).
         * Entry k serves buffer depth B = k/128; because the layer
         * folds glDepthRange into the MVP, B is first renormalised
         * back to the standard depth coordinate (B-dn)/(df-dn)
         * before the eye-z inversion (§5). The fog colour is NOT a
         * LUT input (emitted separately below); persp and the depth
         * range ARE, and are in the key (§3). */
        float data[256];
        float v[129];
        float dn = (float)jkaState.depthNear, df = (float)jkaState.depthFar;
        int k;
        for (k = 0; k <= 128; k++)
        {
            float B = k / 128.0f;
            float s01 = (df - dn > 1e-6f) ? (B - dn) / (df - dn) : B;
            float z, f;
            if (s01 < 0.0f) s01 = 0.0f;
            if (s01 > 1.0f) s01 = 1.0f;
            z = persp ? FogLut_CalcZ(s01, nearZ, farZ)
                      : farZ - s01 * (farZ - nearZ);
            if (jkaState.fogMode == GL_LINEAR)
            {
                float span = jkaState.fogEnd - jkaState.fogStart;
                f = span > 0.0f ? (jkaState.fogEnd - z) / span : 0.0f;
            } else if (jkaState.fogMode == GL_EXP2) {
                float e = jkaState.fogDensity * z;
                f = expf(-e * e);
            } else { /* GL_EXP */
                f = expf(-jkaState.fogDensity * z);
            }
            if (f < 0.0f) f = 0.0f;
            if (f > 1.0f) f = 1.0f;
            v[k] = f;
        }
        for (k = 0; k < 128; k++)
        {
            data[k] = v[k];
            data[128 + k] = v[k + 1] - v[k];
        }
        FogLut_FromArray(&jkaFogLut, data);
        memcpy(jkaFogKey, key, sizeof(key));
        jkaFogLutValid = 1;
        /* Rebuilds happen only on a parameter change, so this line is
         * naturally bounded — the log corroboration for the M1 fog
         * scene: entry 0 is the far end (buffer depth 0), entry 127
         * the near end, and visibility factors run low -> high. */
        jkaGL_Log("jkaGL FOGLUT mode=0x%x density=%.3f start=%.2f end=%.2f near=%.2f far=%.2f persp=%d lut[0]=%.3f lut[32]=%.3f lut[64]=%.3f lut[96]=%.3f lut[127]=%.3f",
                  jkaState.fogMode, jkaState.fogDensity, jkaState.fogStart, jkaState.fogEnd,
                  nearZ, farZ, persp, data[0], data[32], data[64], data[96], data[127]);
    }
    C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false);
    C3D_FogColor(packRGBA8(jkaState.fogColor[0], jkaState.fogColor[1],
                           jkaState.fogColor[2], jkaState.fogColor[3]));
    C3D_FogLutBind(&jkaFogLut);
}

/* --- TEV programming -------------------------------------------------- */
static void tevStage(int stage, int unit)
{
    C3D_TexEnv env;
    GPU_TEVSRC texSrc = unit == 0 ? GPU_TEXTURE0 : GPU_TEXTURE1;
    GPU_TEVSRC prevSrc = stage == 0 ? GPU_PRIMARY_COLOR : GPU_PREVIOUS;
    int usable = jkaState.tex2d[unit] && jkaTexBoundHasImage(unit);
    C3D_TexEnvInit(&env);
    if (!usable)
    {
        /* Passthrough: stage outputs the previous value untouched. */
        C3D_TexEnvSrc(&env, C3D_Both, prevSrc, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_Both, GPU_REPLACE);
        C3D_SetTexEnv(stage, &env);
        return;
    }
    switch (jkaState.texEnvMode[unit])
    {
    case GL_REPLACE:
        C3D_TexEnvSrc(&env, C3D_Both, texSrc, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_Both, GPU_REPLACE);
        break;
    case GL_ADD:
        C3D_TexEnvSrc(&env, C3D_RGB, prevSrc, texSrc, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_RGB, GPU_ADD);
        C3D_TexEnvSrc(&env, C3D_Alpha, prevSrc, texSrc, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_Alpha, GPU_MODULATE);
        break;
    case GL_DECAL:
        C3D_TexEnvSrc(&env, C3D_RGB, texSrc, prevSrc, texSrc);
        C3D_TexEnvOpRgb(&env, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
        C3D_TexEnvFunc(&env, C3D_RGB, GPU_INTERPOLATE);
        C3D_TexEnvSrc(&env, C3D_Alpha, prevSrc, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_Alpha, GPU_REPLACE);
        break;
    case GL_BLEND:
        C3D_TexEnvColor(&env, packRGBA8(jkaState.texEnvColor[unit][0], jkaState.texEnvColor[unit][1],
                                        jkaState.texEnvColor[unit][2], jkaState.texEnvColor[unit][3]));
        C3D_TexEnvSrc(&env, C3D_RGB, GPU_CONSTANT, prevSrc, texSrc);
        C3D_TexEnvOpRgb(&env, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
        C3D_TexEnvFunc(&env, C3D_RGB, GPU_INTERPOLATE);
        C3D_TexEnvSrc(&env, C3D_Alpha, prevSrc, texSrc, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_Alpha, GPU_MODULATE);
        break;
    case GL_MODULATE:
    default:
        C3D_TexEnvSrc(&env, C3D_Both, prevSrc, texSrc, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(&env, C3D_Both, GPU_MODULATE);
        break;
    }
    C3D_SetTexEnv(stage, &env);
}

/* --- state emission --------------------------------------------------- */
/* stOps: NULL for the state's front/default ops, else {fail,zfail,zpass}.
 * cullOverride: -1 for state cull, else a GPU_CULLMODE to force. */
static void emitState(const GLenum *stOps, int cullOverride)
{
    int u;
    /* viewport: GL (x,y,w,h) bottom-left -> framebuffer coords (axes swapped by the tilt) */
    C3D_SetViewport((u32)jkaState.viewport[1], (u32)jkaState.viewport[0],
                    (u32)jkaState.viewport[3], (u32)jkaState.viewport[2]);
    if (jkaState.scissorTest)
        C3D_SetScissor(GPU_SCISSOR_NORMAL,
                       (u32)jkaState.scissor[1], (u32)jkaState.scissor[0],
                       (u32)(jkaState.scissor[1] + jkaState.scissor[3]),
                       (u32)(jkaState.scissor[0] + jkaState.scissor[2]));
    else
        C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);

    if (cullOverride >= 0)
        C3D_CullFace((GPU_CULLMODE)cullOverride);
    else if (!jkaState.cullFace)
        C3D_CullFace(GPU_CULL_NONE);
    else
        C3D_CullFace(gpuCullFor(jkaState.cullMode == GL_FRONT ? GL_FRONT : GL_BACK, jkaState.frontFace));

    {
        u32 wm = 0;
        /* M4-4 arm B (depth kill-switch): while armed, the depth test
         * is forced off for every submit (and no depth is written).
         * If art lands only under this arm, the depth channel is
         * convicted; if art stays absent, depth is dead for good —
         * including the emitted-func-deviation variant (art-absence
         * §7 P2). Shadow state is untouched; CENSUS2 logs both. */
        const int depthTestEff = jkaState.depthTest && !jkaProbeDepthKill;
        if (jkaState.colorMask[0]) wm |= GPU_WRITE_RED;
        if (jkaState.colorMask[1]) wm |= GPU_WRITE_GREEN;
        if (jkaState.colorMask[2]) wm |= GPU_WRITE_BLUE;
        if (jkaState.colorMask[3]) wm |= GPU_WRITE_ALPHA;
        if (depthTestEff && jkaState.depthMask) wm |= GPU_WRITE_DEPTH;
        C3D_DepthTest(depthTestEff ? true : false, mapDepthFunc(jkaState.depthFunc), (GPU_WRITEMASK)wm);
    }
    C3D_AlphaTest(jkaState.alphaTest ? true : false,
                  mapTestFunc(jkaState.alphaFunc), (int)(jkaState.alphaRef * 255.0f));
    C3D_StencilTest(jkaState.stencilTest ? true : false,
                    mapTestFunc(jkaState.stencilFunc),
                    jkaState.stencilRef & 0xFF,
                    (int)(jkaState.stencilFuncMask & 0xFF),
                    (int)(jkaState.stencilWriteMask & 0xFF));
    {
        const GLenum *ops = stOps ? stOps : &jkaState.stFail; /* stFail/stZFail/stZPass are contiguous */
        C3D_StencilOp(mapStencilOp(ops[0]), mapStencilOp(ops[1]), mapStencilOp(ops[2]));
    }
    if (jkaState.blend)
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
                       mapBlendFactor(jkaState.blendSrc, 0), mapBlendFactor(jkaState.blendDst, 0),
                       mapBlendFactor(jkaState.blendSrc, 1), mapBlendFactor(jkaState.blendDst, 1));
    else
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);

    fogEmit();

    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        C3D_Tex *tex;
        /* Build 15 (floor hunt): re-assert the bound texture's
         * GPU-visible C3D_Tex fields (data, fmt, size, dim, lod,
         * wrap/filter param) from the layer's own records
         * immediately before the bind, so the register block
         * citro3d's C3Di_SetTex emits for this draw is built from
         * authoritative values even if the struct was disturbed
         * after upload. Pure field writes; cost is noise next to
         * the rest of emitState. */
        jkaTexReassert(u);
        tex = (C3D_Tex*)jkaTexBoundC3D(u);
        if (tex) C3D_TexBind(u, tex);
    }
    tevStage(0, 0);
    tevStage(1, 1);
    {
        int s;
        for (s = 2; s < 6; s++)
        {
            C3D_TexEnv env;
            C3D_TexEnvInit(&env);
            C3D_TexEnvSrc(&env, C3D_Both, GPU_PREVIOUS, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
            C3D_TexEnvFunc(&env, C3D_Both, GPU_REPLACE);
            C3D_SetTexEnv(s, &env);
        }
    }
    /* NOTE: PolygonOffset has no citro3d call to emit here — its units
     * term is folded into the MVP z-row in jkaClipRows (see there);
     * the factor term stays recorded-only. */
}

/* --- submission -------------------------------------------------------- */
/* Build the four clip-space rows the vertex shader consumes, from
 * the GL MVP (column-major storage: row i = m[i], m[4+i], m[8+i],
 * m[12+i]). The transform, matching citro3d's Mtx_*Tilt family:
 *   clip.x row =  GL y row            (framebuffer tilt)
 *   clip.y row = -(GL x row)          (framebuffer tilt)
 *   clip.z row = a*(GL z row) + b*(GL w row), mapping GL NDC z
 *                [-1,1] through glDepthRange into PICA200's clip-z
 *                range [-1, 0] (near = -1, far = 0):
 *                a = (depthFar-depthNear)/2, b = -(depthFar+depthNear)/2
 *   clip.w row =  GL w row
 * Build 5 shipped three defects here (fold targeted [0,1] instead of
 * [-1,0], so every fragment was z-clipped; the tilt permuted
 * components within rows instead of swapping rows; and the upload
 * scattered components across rows, transposing the matrix) — full
 * analysis in phase2/clip-space-analysis-build6.md. */
static void jkaClipRows(const GLfloat m[16], float rows[4][4])
{
    float r[4][4];
    float a, b;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            r[i][j] = m[j * 4 + i];
    for (j = 0; j < 4; j++)
    {
        rows[0][j] = r[1][j];
        rows[1][j] = -r[0][j];
    }
    a = (float)((jkaState.depthFar - jkaState.depthNear) * 0.5);
    b = (float)(-(jkaState.depthNear + jkaState.depthFar) * 0.5);
    for (j = 0; j < 4; j++)
        rows[2][j] = a * r[2][j] + b * r[3][j];
    /* PolygonOffset, units term (M1): GL adds offset = factor*maxSlope
     * + units*r to window depth, r = one 24-bit depth LSB. Window depth
     * and our buffer depth are reflections of each other about the
     * depth-range midpoint (buffer = dn+df - window), so the offset
     * enters clip z with the opposite sign: clip.z += offset * w.
     * Negative units (the renderer's decal setting) therefore raise
     * buffer depth — closer, under our flipped compares — exactly as
     * GL pulls the fragment toward the eye. Only the units term is
     * applied: the factor term needs the per-fragment screen-space
     * depth slope, which a matrix fold cannot express, so polyFactor
     * stays recorded-only (docs/implementation-status.md). Gated on
     * GL_POLYGON_OFFSET_FILL, the enable rd-vanilla sets for every
     * `polygonOffset` shader (tr_shade.cpp); the LINE enable only
     * feeds the r_showtris wireframe path, which degrades to FILL. */
    if (jkaState.polyOffsetFill && jkaState.polyUnits != 0.0f)
    {
        float off = jkaState.polyUnits * (1.0f / 16777216.0f);
        for (j = 0; j < 4; j++)
            rows[2][j] += off * r[3][j];
    }
    for (j = 0; j < 4; j++)
        rows[3][j] = r[3][j];
}

static void uploadMvp(void)
{
    GLfloat m[16];
    C3D_Mtx out;
    float rows[4][4];
    int i;
    jkaMtxGetMVP(m);
    jkaClipRows(m, rows);
    /* C3D_FVUnifMtxNx4 copies mtx->r[i] verbatim into uniform register
     * (id+i), and the shader's dp4 consumes r[i] as clip row i — so
     * assign each transformed row to its own FVec through the named
     * fields (C3D_FVec stores components reversed in memory,
     * w,z,y,x; the named fields carry the logical x,y,z,w). */
    for (i = 0; i < 4; i++)
    {
        out.r[i].x = rows[i][0];
        out.r[i].y = rows[i][1];
        out.r[i].z = rows[i][2];
        out.r[i].w = rows[i][3];
    }
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, jkaULocMvp, &out);
}

/* --- clip-space debug arm (Build 6 ladder) -------------------------
 * jkaGLDebugArmClipLog() arms a one-shot log: the next Submit prints
 * its vertex count, the cull/depth state it will be emitted with,
 * and the clip coordinates of its first vertices as computed by
 * jkaClipRows — the same numbers the shader will produce. Kept in
 * the layer permanently: it is the cheapest possible discriminator
 * for "geometry submitted but not visible" reports. */
static int jkaClipLogArm = 0;

void jkaGLDebugArmClipLog(void) { jkaClipLogArm = 1; }

static void clipLogSubmit(const JkaVertex *verts, int count)
{
    GLfloat m[16];
    float rows[4][4];
    int i, n = count < 3 ? count : 3;
    jkaMtxGetMVP(m);
    jkaClipRows(m, rows);
    jkaGL_Log("jkaGL CLIPLOG submit count=%d cullFace=%d cullMode=0x%x frontFace=0x%x depthTest=%d depthFunc=0x%x (emitted GPU func %d)",
              count, (int)jkaState.cullFace, jkaState.cullMode, jkaState.frontFace,
              (int)jkaState.depthTest, jkaState.depthFunc,
              jkaState.depthTest ? (int)mapDepthFunc(jkaState.depthFunc) : -1);
    for (i = 0; i < n; i++)
    {
        const float *p = verts[i].pos;
        float cx = rows[0][0]*p[0] + rows[0][1]*p[1] + rows[0][2]*p[2] + rows[0][3];
        float cy = rows[1][0]*p[0] + rows[1][1]*p[1] + rows[1][2]*p[2] + rows[1][3];
        float cz = rows[2][0]*p[0] + rows[2][1]*p[1] + rows[2][2]*p[2] + rows[2][3];
        float cw = rows[3][0]*p[0] + rows[3][1]*p[1] + rows[3][2]*p[2] + rows[3][3];
        jkaGL_Log("jkaGL CLIPLOG v%d pos=(%.3f %.3f %.3f) clip=(%.3f %.3f %.3f %.3f) ndc=(%.3f %.3f %.3f) inrange=%d",
                  i, p[0], p[1], p[2], cx, cy, cz, cw,
                  cw != 0.0f ? cx / cw : 0.0f, cw != 0.0f ? cy / cw : 0.0f, cw != 0.0f ? cz / cw : 0.0f,
                  (cw > 0.0f && cx >= -cw && cx <= cw && cy >= -cw && cy <= cw && cz >= -cw && cz <= 0.0f) ? 1 : 0);
    }
}

/* --- multitexture state debug arm (Build 12 red-smear ladder) -----
 * jkaGLDebugArmStateLog() arms a one-shot log: the next Submit prints
 * the bound texture per unit, per-unit texenv mode/enable, the client
 * texcoord-array pointers (identical pointers = cross-feed proven in
 * the log), and the tc0/tc1 value ranges of the submitted vertices
 * (lightmap sets live in a small atlas subrange; diffuse sets span
 * [0,1]+ — swapped sets are visible numerically). */
static int jkaStateLogArm = 0;

void jkaGLDebugArmStateLog(void) { jkaStateLogArm = 1; }

static void stateLogSubmit(const JkaVertex *verts, int count)
{
    int u, i;
    float mn[2][2], mx[2][2];
    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        mn[u][0] = mn[u][1] = 1e30f; mx[u][0] = mx[u][1] = -1e30f;
        jkaGL_Log("jkaGL STATELOG unit%d boundTex=%u allocLevels=%d tex2d=%d texEnvMode=0x%x texCoordArray=%d tptr=%p size=%d stride=%d tcSwap=%d",
                  u, (unsigned)jkaTexDebugBoundName(u), jkaTexDebugBoundLevels(u),
                  (int)jkaState.tex2d[u], jkaState.texEnvMode[u],
                  (int)jkaState.texCoordArray[u], (const void*)jkaState.tptr[u].ptr,
                  (int)jkaState.tptr[u].size, (int)jkaState.tptr[u].stride,
                  jkaGLDebugTcSwap());
    }
    for (i = 0; i < count; i++)
        for (u = 0; u < JKA_MAX_UNITS; u++)
        {
            if (verts[i].tc[u][0] < mn[u][0]) mn[u][0] = verts[i].tc[u][0];
            if (verts[i].tc[u][0] > mx[u][0]) mx[u][0] = verts[i].tc[u][0];
            if (verts[i].tc[u][1] < mn[u][1]) mn[u][1] = verts[i].tc[u][1];
            if (verts[i].tc[u][1] > mx[u][1]) mx[u][1] = verts[i].tc[u][1];
        }
    if (count > 0)
        jkaGL_Log("jkaGL STATELOG submit count=%d tc0 s=[%.4f,%.4f] t=[%.4f,%.4f] | tc1 s=[%.4f,%.4f] t=[%.4f,%.4f]",
                  count, mn[0][0], mx[0][0], mn[0][1], mx[0][1],
                  mn[1][0], mx[1][0], mn[1][1], mx[1][1]);
}

/* --- submit census arm (M4-3) --------------------------------------
 * jkaGLDebugArmCensus(n) logs the next n submits, ONE line each:
 * index, vertex count, the submit's bounds mapped to menu space
 * (640x480; x=(ndc+1)/2*640, y=(1-ndc)/2*480, computed from the
 * submitted verts through jkaClipRows exactly as clipLogSubmit
 * does), the unit-0 texture's name/size/mean colour (retained CPU
 * copy, via jkaTexDebugMean), verts[0]'s colour, and the blend /
 * alpha-test / depth state the submit will be emitted with. This
 * replaces the M4-2 one-shot CLIPLOG/STATELOG probe for the menu
 * investigation: those arms were consumed by a frame's FIRST submit
 * (the fullscreen background quad), so no art/glyph submit was ever
 * captured. The census names EVERY submit in the frame. Verts with
 * w<=0 cannot be projected; they are skipped and the rect is marked
 * approximate with a trailing '~'. Inert unless armed; only the M4
 * host arms it. */
static int jkaCensusLeft = 0;
static int jkaCensusIdx = 0;

void jkaGLDebugArmCensus(int submits) { jkaCensusLeft = submits; jkaCensusIdx = 0; }

static void censusLogSubmit(const JkaVertex *verts, int count, int censusVerts)
{
    GLfloat m[16];
    float rows[4][4];
    float nx0 = 1e30f, ny0 = 1e30f, nx1 = -1e30f, ny1 = -1e30f;
    int i, approx = 0, any = 0;
    GLuint tname;
    float mean[4];
    int tw = 0, th = 0, haveMean;
    jkaMtxGetMVP(m);
    jkaClipRows(m, rows);
    for (i = 0; i < count; i++)
    {
        const float *p = verts[i].pos;
        float cx = rows[0][0]*p[0] + rows[0][1]*p[1] + rows[0][2]*p[2] + rows[0][3];
        float cy = rows[1][0]*p[0] + rows[1][1]*p[1] + rows[1][2]*p[2] + rows[1][3];
        float cw = rows[3][0]*p[0] + rows[3][1]*p[1] + rows[3][2]*p[2] + rows[3][3];
        float nx, ny;
        if (cw <= 0.0f) { approx = 1; continue; }
        nx = cx / cw; ny = cy / cw;
        if (nx < nx0) nx0 = nx;
        if (nx > nx1) nx1 = nx;
        if (ny < ny0) ny0 = ny;
        if (ny > ny1) ny1 = ny;
        any = 1;
    }
    if (!any) { nx0 = ny0 = nx1 = ny1 = 0.0f; approx = 1; }
    tname = jkaTexDebugBoundName(0);
    mean[0] = mean[1] = mean[2] = mean[3] = -1.0f;
    haveMean = tname ? jkaTexDebugMean(tname, mean, &tw, &th) : 0;
    (void)haveMean; /* mean stays -1s and dims 0x0 when no CPU copy is retained */
    jkaGL_Log("jkaGL CENSUS #%d count=%d rect=(%.0f,%.0f)-(%.0f,%.0f)%s tex0=%u %dx%d mean=(%.3f,%.3f,%.3f,%.3f) col0=(%.3f,%.3f,%.3f,%.3f) tex2d=%d texEnv=0x%x blend=%d src=0x%x dst=0x%x aTest=%d aFunc=0x%x aRef=%.3f depthTest=%d",
              jkaCensusIdx, censusVerts,
              (nx0 + 1.0f) * 0.5f * 640.0f, (1.0f - ny1) * 0.5f * 480.0f,
              (nx1 + 1.0f) * 0.5f * 640.0f, (1.0f - ny0) * 0.5f * 480.0f,
              approx ? "~" : "",
              (unsigned)tname, tw, th,
              mean[0], mean[1], mean[2], mean[3],
              count > 0 ? verts[0].col[0] : 0.0f,
              count > 0 ? verts[0].col[1] : 0.0f,
              count > 0 ? verts[0].col[2] : 0.0f,
              count > 0 ? verts[0].col[3] : 0.0f,
              (int)jkaState.tex2d[0], jkaState.texEnvMode[0],
              (int)jkaState.blend, jkaState.blendSrc, jkaState.blendDst,
              (int)jkaState.alphaTest, jkaState.alphaFunc, jkaState.alphaRef,
              (int)jkaState.depthTest);
    jkaCensusIdx++;
    if (--jkaCensusLeft <= 0)
    {
        jkaCensusLeft = 0;
        jkaGL_Log("jkaGL CENSUS DONE submits=%d", jkaCensusIdx);
    }
}

/* --- M4-4 probe arms: CENSUS2 + frame arms -------------------------
 * CENSUS2 (art-absence §7 P1 + textslab §7.2 item 1 + verdict §9a(b)
 * / §9b(a)): the census line PLUS every state channel the M4-3 census
 * never logged — depthFunc (GL + emitted GPU func), depthMask,
 * colorMask, scissor + rect, viewport, cull/frontFace, fog,
 * stencilTest, unit-1 bound name / tex2d / texEnv, unit-0 texture
 * allocLevels + minFilter, both units' tc ranges (the §9a strip /
 * cursor discriminator), verts[0]'s clip coordinates, and — for the
 * tex-2056 cinematic submit only — the full clip rows the MVP upload
 * is built from (§9b(a): the emitted transform for that submit, from
 * the same jkaClipRows math uploadMvp consumes). If a field differs
 * between the victims (#0–#13) and the survivors (#14–#16) in a
 * killing direction, it names the channel; if all are clean, the
 * fault is below the shadow state. Inert unless armed. */
static int jkaCensus2Left = 0;
static int jkaCensus2Idx = 0;

void jkaGLDebugArmCensus2(int submits) { jkaCensus2Left = submits; jkaCensus2Idx = 0; }
void jkaGLDebugSetDepthKill(int on) { jkaProbeDepthKill = on ? 1 : 0; }
void jkaGLDebugSetEmitAll(int on) { jkaProbeEmitAll = on ? 1 : 0; }
void jkaGLDebugSetIsolateSubmit(int idx) { jkaProbeIsolate = idx; }

static void census2LogSubmit(const JkaVertex *verts, int count, int censusVerts)
{
    GLfloat m[16];
    float rows[4][4];
    float nx0 = 1e30f, ny0 = 1e30f, nx1 = -1e30f, ny1 = -1e30f;
    float tmn[2][2], tmx[2][2];
    int i, u, approx = 0, any = 0;
    GLuint tname, tname1;
    float mean[4];
    int tw = 0, th = 0;
    float c0x = 0.0f, c0y = 0.0f, c0z = 0.0f, c0w = 0.0f;
    jkaMtxGetMVP(m);
    jkaClipRows(m, rows);
    for (u = 0; u < 2; u++) { tmn[u][0] = tmn[u][1] = 1e30f; tmx[u][0] = tmx[u][1] = -1e30f; }
    for (i = 0; i < count; i++)
    {
        const float *p = verts[i].pos;
        float cx = rows[0][0]*p[0] + rows[0][1]*p[1] + rows[0][2]*p[2] + rows[0][3];
        float cy = rows[1][0]*p[0] + rows[1][1]*p[1] + rows[1][2]*p[2] + rows[1][3];
        float cz = rows[2][0]*p[0] + rows[2][1]*p[1] + rows[2][2]*p[2] + rows[2][3];
        float cw = rows[3][0]*p[0] + rows[3][1]*p[1] + rows[3][2]*p[2] + rows[3][3];
        float nx, ny;
        if (i == 0) { c0x = cx; c0y = cy; c0z = cz; c0w = cw; }
        for (u = 0; u < 2; u++)
        {
            if (verts[i].tc[u][0] < tmn[u][0]) tmn[u][0] = verts[i].tc[u][0];
            if (verts[i].tc[u][0] > tmx[u][0]) tmx[u][0] = verts[i].tc[u][0];
            if (verts[i].tc[u][1] < tmn[u][1]) tmn[u][1] = verts[i].tc[u][1];
            if (verts[i].tc[u][1] > tmx[u][1]) tmx[u][1] = verts[i].tc[u][1];
        }
        if (cw <= 0.0f) { approx = 1; continue; }
        nx = cx / cw; ny = cy / cw;
        if (nx < nx0) nx0 = nx;
        if (nx > nx1) nx1 = nx;
        if (ny < ny0) ny0 = ny;
        if (ny > ny1) ny1 = ny;
        any = 1;
    }
    if (!any) { nx0 = ny0 = nx1 = ny1 = 0.0f; approx = 1; }
    if (count <= 0) { tmn[0][0] = tmn[0][1] = tmn[1][0] = tmn[1][1] = 0.0f; tmx[0][0] = tmx[0][1] = tmx[1][0] = tmx[1][1] = 0.0f; }
    tname = jkaTexDebugBoundName(0);
    tname1 = jkaTexDebugBoundName(1);
    mean[0] = mean[1] = mean[2] = mean[3] = -1.0f;
    if (tname) (void)jkaTexDebugMean(tname, mean, &tw, &th);
    jkaGL_Log("jkaGL CENSUS2 #%d count=%d rect=(%.0f,%.0f)-(%.0f,%.0f)%s tex0=%u %dx%d mean=(%.3f,%.3f,%.3f,%.3f) col0=(%.3f,%.3f,%.3f,%.3f) tex2d=%d texEnv=0x%x blend=%d src=0x%x dst=0x%x aTest=%d aFunc=0x%x aRef=%.3f depthTest=%d depthFunc=0x%x gpuDepthFunc=%d depthMask=%d depthKill=%d colorMask=%d%d%d%d scissor=%d sc=(%d,%d,%d,%d) vp=(%d,%d,%d,%d) cull=%d front=0x%x fog=%d stencil=%d tex1=%u tex2d1=%d texEnv1=0x%x levels0=%d minFilter0=0x%x tc0=[%.3f,%.3f]x[%.3f,%.3f] tc1=[%.3f,%.3f]x[%.3f,%.3f] v0clip=(%.2f,%.2f,%.2f,%.2f)",
              jkaCensus2Idx, censusVerts,
              (nx0 + 1.0f) * 0.5f * 640.0f, (1.0f - ny1) * 0.5f * 480.0f,
              (nx1 + 1.0f) * 0.5f * 640.0f, (1.0f - ny0) * 0.5f * 480.0f,
              approx ? "~" : "",
              (unsigned)tname, tw, th,
              mean[0], mean[1], mean[2], mean[3],
              count > 0 ? verts[0].col[0] : 0.0f,
              count > 0 ? verts[0].col[1] : 0.0f,
              count > 0 ? verts[0].col[2] : 0.0f,
              count > 0 ? verts[0].col[3] : 0.0f,
              (int)jkaState.tex2d[0], jkaState.texEnvMode[0],
              (int)jkaState.blend, jkaState.blendSrc, jkaState.blendDst,
              (int)jkaState.alphaTest, jkaState.alphaFunc, jkaState.alphaRef,
              (int)jkaState.depthTest, jkaState.depthFunc,
              jkaState.depthTest ? (int)mapDepthFunc(jkaState.depthFunc) : -1,
              (int)jkaState.depthMask, jkaProbeDepthKill,
              (int)jkaState.colorMask[0], (int)jkaState.colorMask[1],
              (int)jkaState.colorMask[2], (int)jkaState.colorMask[3],
              (int)jkaState.scissorTest,
              jkaState.scissor[0], jkaState.scissor[1], jkaState.scissor[2], jkaState.scissor[3],
              jkaState.viewport[0], jkaState.viewport[1], jkaState.viewport[2], jkaState.viewport[3],
              (int)jkaState.cullFace, jkaState.frontFace,
              (int)jkaState.fog, (int)jkaState.stencilTest,
              (unsigned)tname1, (int)jkaState.tex2d[1], jkaState.texEnvMode[1],
              jkaTexDebugBoundLevels(0), (unsigned)jkaTexDebugBoundMinFilter(0),
              tmn[0][0], tmx[0][0], tmn[0][1], tmx[0][1],
              tmn[1][0], tmx[1][0], tmn[1][1], tmx[1][1],
              c0x, c0y, c0z, c0w);
    if (tname == 2056)
    {
        /* §9b(a): the cinematic submit's full clip rows — the exact
         * transform uploadMvp hands the vertex shader for this draw. */
        jkaGL_Log("jkaGL CENSUS2 MVP tex0=2056 rows: [%.4f %.4f %.4f %.4f] [%.4f %.4f %.4f %.4f] [%.4f %.4f %.4f %.4f] [%.4f %.4f %.4f %.4f]",
                  rows[0][0], rows[0][1], rows[0][2], rows[0][3],
                  rows[1][0], rows[1][1], rows[1][2], rows[1][3],
                  rows[2][0], rows[2][1], rows[2][2], rows[2][3],
                  rows[3][0], rows[3][1], rows[3][2], rows[3][3]);
    }
    jkaCensus2Idx++;
    if (--jkaCensus2Left <= 0)
    {
        jkaCensus2Left = 0;
        jkaGL_Log("jkaGL CENSUS2 DONE submits=%d", jkaCensus2Idx);
    }
}

/* --- floor hunt readback arm (Build 15) ---------------------------
 * jkaGLDebugArmFloorLog() arms the FLOORLOG/TEXLIVE readback: the
 * next submissions binding a watched texture (2097 = the noisy
 * floor, 2098 = the known-good walls) print its C3D_Tex fields —
 * "pre" at submit time (as found) and "post" inside the emit
 * wrapper (after the bind-time re-assert ran). The arm clears when
 * both textures have printed both ways; the harness re-arms it at
 * every ladder phase change, like STATELOG. */
static int jkaFloorLogArm = 0;
static int jkaFloorLogPreDone[2];
static int jkaFloorLogPostDone[2];

void jkaGLDebugArmFloorLog(void)
{
    jkaFloorLogArm = 1;
    jkaFloorLogPreDone[0] = jkaFloorLogPreDone[1] = 0;
    jkaFloorLogPostDone[0] = jkaFloorLogPostDone[1] = 0;
}

static int floorWatchIdx(GLuint name) { return name == 2097 ? 0 : name == 2098 ? 1 : -1; }

static void floorLogCheck(int post)
{
    int u;
    if (!jkaFloorLogArm) return;
    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        int idx = floorWatchIdx(jkaTexDebugBoundName(u));
        if (idx < 0) continue;
        if (!post && !jkaFloorLogPreDone[idx])
        { jkaTexFloorLog(u, "pre"); jkaFloorLogPreDone[idx] = 1; }
        if (post && jkaFloorLogPostDone[idx] == 0)
        { jkaTexFloorLog(u, "post"); jkaFloorLogPostDone[idx] = 1; }
    }
    if (jkaFloorLogPreDone[0] && jkaFloorLogPreDone[1] &&
        jkaFloorLogPostDone[0] && jkaFloorLogPostDone[1])
        jkaFloorLogArm = 0;
}

/* ------------------------------------------------------------------ */
/* M5B4 geometry staging ring (cheatsheet-quake3ds-audit.md §2/§6).   */
/*                                                                    */
/* The conviction: C3D_DrawElements/C3D_DrawArrays copy NO vertex     */
/* bytes into the command buffer — they record the buffers' physical  */
/* addresses, and the GPU fetches the bytes when the command list     */
/* executes (at a command-buffer split or at FrameEnd), which is      */
/* arbitrarily later than the CPU's next submission. The pre-M5B4     */
/* discipline rewrote jkaVBuf/jkaIBuf from offset 0 on EVERY draw,    */
/* so draw N+1 overwrote memory draw N had not been fetched from      */
/* yet — the hardware-only streak fans of the M5B3 verdict (the       */
/* emulator executes promptly enough to hide the race at the gate).   */
/*                                                                    */
/* The ring discipline (the witnesses' shape, at design level):       */
/* submissions APPEND at the cursor within the frame; a wrap forces   */
/* ringFlush() — C3D_FrameEnd + C3D_FrameBegin(SYNCDRAW), whose       */
/* FrameSync postdates every previously queued draw — before any      */
/* in-flight space is reused. The vertex and index cursors advance    */
/* and wrap INDEPENDENTLY: an index-ring fence does not reset the     */
/* vertex cursor, so an indexed draw's vertices are never reused      */
/* while its own later index chunks still reference them; a vertex    */
/* wrap's fence likewise postdates every earlier draw. Placement is   */
/* done ONCE per submit (jkaSubmitInternal), so the two-sided         */
/* stencil split's two passes read the same ring region.              */
/* ------------------------------------------------------------------ */
static int ptrInRingV(const JkaVertex *p)
{
    return jkaVBuf && p >= jkaVBuf && p < jkaVBuf + JKA_VBUF_VERTS;
}
static int ptrInRingI(const unsigned short *p)
{
    return jkaIBuf && p >= jkaIBuf && p < jkaIBuf + JKA_IBUF_INDICES;
}

static void ringFlush(const char *why)
{
    jkaRingFlushes++;
    if (jkaInFrame)
    {
        /* End the frame (submits the command list + target transfer)
         * and restart under SYNCDRAW: FrameBegin's FrameSync waits
         * for the GPU to finish everything submitted so far, which
         * is exactly the fence a wrap needs. The target is NOT
         * cleared on the restart — draws keep accumulating into it,
         * and the host's Present ends the frame as usual. State
         * re-emits on the next submit (jkaEmittedValid cleared).
         * jkaTexFrameTick is deliberately NOT run: this is not a
         * presented frame, and retire-list aging is per presented
         * frame (M4-5 discipline). */
        C3D_FrameEnd(0);
        if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW))
            JKA_LOG_ONCE("jkaGL: ring flush: C3D_FrameBegin returned FALSE after FrameEnd (frame-state desync shape, class 13); continuing on citro3d's open frame");
        C3D_FrameDrawOn(jkaTarget);
        jkaEmittedValid = GL_FALSE;
        jkaGL_Log("jkaGL RING FLUSH #%u (%s): frame ended + restarted under SYNCDRAW fence — pre-flush ring space is GPU-consumed and reusable (M5B4)",
                  jkaRingFlushes, why);
    } else {
        /* No frame open (a fetch reserved ring space outside one):
         * a bare FrameSync fences the last submitted frame before
         * the caller's writes can be read by any future draw. */
        if (jkaTarget) C3D_FrameSync();
        jkaGL_Log("jkaGL RING FLUSH #%u (%s, outside a frame): bare FrameSync fence (M5B4)",
                  jkaRingFlushes, why);
    }
}

/* Reserve n slots at the vertex cursor, flushing + wrapping first
 * if they do not fit in the ring's remaining space. The returned
 * region is exclusively the caller's until the next wrap fence —
 * which cannot fire until this submission's draws are queued,
 * because appends happen in submission order on one thread. */
static JkaVertex *ringVerts(int n)
{
    JkaVertex *p;
    if (!jkaVBuf || n < 0 || n > JKA_VBUF_VERTS) return NULL;
    if (jkaVCursor + n > JKA_VBUF_VERTS)
    {
        ringFlush("vertex ring wrap");
        jkaVCursor = 0;
    }
    p = jkaVBuf + jkaVCursor;
    jkaVCursor += n;
    if ((unsigned)jkaVCursor > jkaRingVHigh) jkaRingVHigh = (unsigned)jkaVCursor;
    return p;
}

static unsigned short *ringIndices(int n)
{
    unsigned short *p;
    if (!jkaIBuf || n < 0 || n > JKA_IBUF_INDICES) return NULL;
    if (jkaICursor + n > JKA_IBUF_INDICES)
    {
        ringFlush("index ring wrap");
        jkaICursor = 0;
    }
    p = jkaIBuf + jkaICursor;
    jkaICursor += n;
    if ((unsigned)jkaICursor > jkaRingIHigh) jkaRingIHigh = (unsigned)jkaICursor;
    return p;
}

/* Place a submission's arrays in the ring exactly once (called by
 * jkaSubmitInternal before the draw passes): ring-resident arrays
 * (direct fetch) pass through untouched; foreign arrays are copied
 * to a fresh ring allocation. Oversize arrays (> the whole ring)
 * pass through too — the draw functions chunk those through the
 * ring with a fence at every wrap. */
static const JkaVertex *placeVerts(const JkaVertex *verts, int count)
{
    JkaVertex *dst;
    if (!verts || count < 0 || count > JKA_VBUF_VERTS) return verts;
    if (ptrInRingV(verts)) return verts;
    dst = ringVerts(count);
    if (!dst) return verts;
    memcpy(dst, verts, (size_t)count * sizeof(JkaVertex));
    return dst;
}

static const unsigned short *placeIndices(const unsigned short *indices, int count)
{
    unsigned short *dst;
    if (!indices || count < 0 || count > JKA_IBUF_INDICES) return indices;
    if (ptrInRingI(indices)) return indices;
    dst = ringIndices(count);
    if (!dst) return indices;
    memcpy(dst, indices, (size_t)count * sizeof(unsigned short));
    return dst;
}

void jkaGLDebugRingStats(unsigned *vHigh, unsigned *iHigh, unsigned *flushes)
{
    if (vHigh) *vHigh = jkaRingVHigh;
    if (iHigh) *iHigh = jkaRingIHigh;
    if (flushes) *flushes = jkaRingFlushes;
}

static void drawChunks(const JkaVertex *verts, int count)
{
    int offset = 0;
    /* Whole draw ring-resident (direct fetch, or placed once by
     * jkaSubmitInternal): draw in place — no copy, no allocation.
     * This is also what makes the stencil split's second pass read
     * the same bytes as the first. */
    if (count <= JKA_VBUF_VERTS && ptrInRingV(verts) &&
        verts + count <= jkaVBuf + JKA_VBUF_VERTS)
    {
        C3D_BufInfo *buf = C3D_GetBufInfo();
        BufInfo_Init(buf);
        BufInfo_Add(buf, (void*)verts, sizeof(JkaVertex), 4, 0x3210);
        C3D_DrawArrays(GPU_TRIANGLES, 0, count);
        return;
    }
    while (offset < count)
    {
        int chunk = count - offset;
        JkaVertex *dst;
        C3D_BufInfo *buf;
        if (chunk > JKA_VBUF_VERTS)
        {
            /* Oversize draw: chunk at a triangle boundary through
             * the ring; ringVerts fences (flush) before any chunk's
             * space is reused — the pre-M5B4 code chunked through
             * the single buffer with NO inter-chunk fence (the
             * audit's second channel of the same race). */
            chunk = JKA_VBUF_VERTS - (JKA_VBUF_VERTS % 3);
            JKA_LOG_ONCE("jkaGL: draw of %d verts exceeds the %d-vert ring; chunked through the ring with a fence at each wrap (M5B4)", count, JKA_VBUF_VERTS);
        }
        dst = ringVerts(chunk);
        if (!dst) return;
        if (verts + offset != dst)
            memcpy(dst, verts + offset, (size_t)chunk * sizeof(JkaVertex));
        buf = C3D_GetBufInfo();
        BufInfo_Init(buf);
        BufInfo_Add(buf, dst, sizeof(JkaVertex), 4, 0x3210);
        C3D_DrawArrays(GPU_TRIANGLES, 0, chunk);
        offset += chunk;
    }
}

/* Night-shift perf (candidate 1): indexed submission. Unique verts
 * and u16 indices are placed in the staging rings (by
 * jkaSubmitInternal, or fetched there directly by gl_draw.c), then
 * one C3D_DrawElements per index chunk. Index chunking slices the
 * index list at triangle boundaries; the vertex placement happens
 * once for the whole batch, so the two-sided-stencil split passes
 * share it. vertCount is guaranteed <= JKA_VBUF_VERTS by the draw
 * layer's u16 guard. M5B4: an index list larger than the ring is
 * chunked through it with a fence at every wrap (ringIndices) —
 * the pre-M5B4 code rewrote the single index buffer per chunk with
 * NO inter-chunk fence, the audit's second channel of the race.
 * The vertex cursor is never reset by an index-ring fence, so the
 * batch's vertices stay put across its own chunk fences. */
static void drawChunksIndexed(const JkaVertex *verts, int vertCount,
                              const unsigned short *indices, int indexCount)
{
    C3D_BufInfo *buf = C3D_GetBufInfo();
    int offset = 0;
    if (vertCount > JKA_VBUF_VERTS)
    {
        JKA_LOG_ONCE("jkaGL: indexed draw of %d unique verts exceeds the %d-vert ring; draw dropped", vertCount, JKA_VBUF_VERTS);
        return;
    }
    if (!ptrInRingV(verts)) verts = placeVerts(verts, vertCount);
    BufInfo_Init(buf);
    BufInfo_Add(buf, (void*)verts, sizeof(JkaVertex), 4, 0x3210);
    while (offset < indexCount)
    {
        int chunk = indexCount - offset;
        const unsigned short *src = indices + offset;
        if (chunk > JKA_IBUF_INDICES)
        {
            chunk = JKA_IBUF_INDICES - (JKA_IBUF_INDICES % 3);
            JKA_LOG_ONCE("jkaGL: indexed draw of %d indices exceeds the %d-index ring; chunked through the ring with a fence at each wrap (M5B4)", indexCount, JKA_IBUF_INDICES);
        }
        if (!ptrInRingI(src)) src = placeIndices(src, chunk);
        C3D_DrawElements(GPU_TRIANGLES, chunk, C3D_UNSIGNED_SHORT, (void*)src);
        offset += chunk;
    }
}

/* Direct buffer access for gl_draw.c (candidates 1+3): fetch
 * straight into the staging rings so the copies above are skipped.
 * M5B4: these RESERVE ring space at the cursor (flushing + wrapping
 * under fence when the request does not fit) — the reservation is
 * the allocation, and the submit that follows draws from the
 * returned offset in place. (The pre-M5B4 comment here claimed the
 * buffers could be rewritten per submission because "citro3d
 * consumes them synchronously into the command buffer at Draw
 * time" — false, per citro3d's own drawElements.c/drawArrays.c:
 * only the buffers' addresses are recorded; the GPU fetches the
 * bytes at command-list execution. That false premise was the
 * streak-fan race; see the ring note above.) */
JkaVertex *jkaBackend_DirectVerts(int vertCount)
{
    if (!jkaVBuf || vertCount < 0 || vertCount > JKA_VBUF_VERTS) return NULL;
    return ringVerts(vertCount);
}

unsigned short *jkaBackend_DirectIndices(int indexCount)
{
    if (!jkaIBuf || indexCount < 0 || indexCount > JKA_IBUF_INDICES) return NULL;
    return ringIndices(indexCount);
}

/* Build 13 submit instrumentation: timed wrappers so jkaBackend_Submit
 * can split its citro3d time into emitState vs drawChunks (the rest of
 * Submit — memcmp, uploadMvp — stays unbracketed residual). */
/* Build 13 fix (PROVEN, m3-ghoul2-flush-audit.md side finding): the
 * bound texture names live in gl_texture.c's jkaTexBound[], OUTSIDE
 * JkaState — so the memcmp below could not see a texture-only change,
 * emitState (the only C3D_TexBind caller) was skipped, and the draw
 * sampled the PREVIOUS texture. Track the last-emitted names here and
 * fold them into the change test. (Known residual edge, not live in
 * this harness: a texture deleted and rebuilt under the same name
 * between draws with no other state change would not re-bind; the
 * renderer only uploads at registration.) */
static GLuint jkaEmittedTex[JKA_MAX_UNITS] = { 0, 0 };

static void jkaSubmitEmitTimed(const GLenum *stOps, int cullOverride)
{
    const u64 t0 = svcGetSystemTick();
    emitState(stOps, cullOverride);
    jkaGlSubmitEmitTicks += svcGetSystemTick() - t0;
    floorLogCheck(1); /* Build 15: post re-assert FLOORLOG print */
    jkaGlEmitCount[jkaGlSubmitClass]++; /* one count per actual emitState call */
    jkaEmittedTex[0] = jkaTexDebugBoundName(0);
    jkaEmittedTex[1] = jkaTexDebugBoundName(1);
}

static void jkaSubmitDrawTimed(const JkaVertex *verts, int count)
{
    const u64 t0 = svcGetSystemTick();
    drawChunks(verts, count);
    jkaGlSubmitDrawTicks += svcGetSystemTick() - t0;
}

static void jkaSubmitDrawIndexedTimed(const JkaVertex *verts, int vertCount,
                                        const unsigned short *indices, int indexCount)
{
    const u64 t0 = svcGetSystemTick();
    drawChunksIndexed(verts, vertCount, indices, indexCount);
    jkaGlSubmitDrawTicks += svcGetSystemTick() - t0;
}

/* Shared submit body. When indices is non-NULL the draw is indexed:
 * verts holds vertCount unique verts, the census counts indexCount
 * (so lvert stays comparable with the expanded path), and both
 * stencil-split passes reuse the one vertex/index upload. */
static void jkaSubmitInternal(const JkaVertex *verts, int count,
                              const unsigned short *indices, int indexCount)
{
    int stateChanged, split;
    const int censusVerts = indices ? indexCount : count;
    if (!jkaInFrame || !verts || censusVerts <= 0) return;

    if (jkaState.cullFace && jkaState.cullMode == GL_FRONT_AND_BACK)
    {
        JKA_LOG_ONCE("jkaGL: CullFace(GL_FRONT_AND_BACK): draw suppressed (no GPU cull-both mode)");
        return;
    }

    if (jkaClipLogArm) { jkaClipLogArm = 0; clipLogSubmit(verts, count); }
    if (jkaStateLogArm) { jkaStateLogArm = 0; stateLogSubmit(verts, count); }
    if (jkaCensusLeft > 0) censusLogSubmit(verts, count, censusVerts); /* M4-3 census */
    if (jkaCensus2Left > 0) census2LogSubmit(verts, count, censusVerts); /* M4-4 CENSUS2 */
    floorLogCheck(0); /* Build 15: pre-draw FLOORLOG/TEXLIVE print */

    /* Build 13: per-class submit census (class hint set by the renderer). */
    jkaGlSubmitCount[jkaGlSubmitClass]++;
    jkaGlSubmitVerts[jkaGlSubmitClass] += (unsigned int)censusVerts;

    /* M5B5 PREVIEWDRAW (hardware-verdict-m5-4.md §7b): the
     * character-creation preview pane renders empty on hardware
     * although the player model is provably resident (~24 MB of
     * MODEL_GLM/GLA in the death zone dump). The preview is the
     * only scene the client renders into a SUB-RECT viewport
     * (Item_Model_Paint's RDF_NOWORLDMODEL renderScene, viewport
     * = the item's rect); the menu 2D and the in-game view are
     * both full-frame (0,0,400,240). So: any submit arriving
     * under a sub-rect viewport is a preview-class draw, and
     * this counter + log line is the layer's witness — if a
     * character-creation session produces NO PREVIEWDRAW lines,
     * the preview's draws never reach the GL layer (the gap is
     * upstream: UI/G2/renderer surface generation); if lines
     * appear with verts > 0, the layer receives the draws and
     * the gap is in emission/presentation. First 8 submits log
     * individually, then every 500th; totals ride the host's
     * periodic report via jkaGLDebugPreviewDraws. */
    if (jkaState.viewport[0] != 0 || jkaState.viewport[1] != 0 ||
        jkaState.viewport[2] < 400 || jkaState.viewport[3] < 240)
    {
        jkaPreviewSubmits++;
        jkaPreviewVerts += (unsigned int)censusVerts;
        if (jkaPreviewSubmits <= 8 || (jkaPreviewSubmits % 500) == 0)
            jkaGL_Log("jkaGL M5B5 PREVIEWDRAW #%u vp=%d,%d %dx%d class=%d verts=%d",
                      jkaPreviewSubmits,
                      jkaState.viewport[0], jkaState.viewport[1],
                      jkaState.viewport[2], jkaState.viewport[3],
                      jkaGlSubmitClass, censusVerts);
    }

    /* M4-4 arms D/C: per-frame ordinal (reset by BeginFrame), the
     * isolation drop, and the emit-everything override. The ordinal
     * counts every submit that reached this point, armed or not, so
     * it names the same submits the census/CENSUS2 enumerate. An
     * isolated-out submit is logged by the censuses above and then
     * dropped BEFORE any emit/draw — the frame's other submits never
     * touch GPU state, which is the isolation arm's whole point. */
    {
        const int submitOrdinal = jkaProbeFrameSubmitIdx++;
        if (jkaProbeIsolate >= 0 && submitOrdinal != jkaProbeIsolate)
            return;
    }

    stateChanged = !jkaEmittedValid || memcmp(&jkaState, &jkaEmitted, sizeof(JkaState)) != 0
        || jkaTexDebugBoundName(0) != jkaEmittedTex[0]
        || jkaTexDebugBoundName(1) != jkaEmittedTex[1];
    if (jkaProbeEmitAll) stateChanged = 1; /* M4-4 arm C: no diffing while armed */
    split = jkaState.stencilTest && jkaState.stencilSeparate &&
            (jkaState.stFail != jkaState.stFailB || jkaState.stZFail != jkaState.stZFailB ||
             jkaState.stZPass != jkaState.stZPassB);

    /* M5B4 ring: place this submit's arrays in the staging rings
     * ONCE, before any draw pass — the two-sided-stencil split
     * below draws the same arrays twice, and both passes must read
     * the one placement (the pre-M5B4 code re-copied them into the
     * single buffers per pass, racing the GPU's fetch of the first
     * pass). After this point `verts`/`indices` are ring-resident
     * unless oversize, which the draw functions chunk under fence. */
    verts = placeVerts(verts, count);
    if (indices) indices = placeIndices(indices, indexCount);

    uploadMvp();

    if (!split)
    {
        if (stateChanged) { jkaSubmitEmitTimed(NULL, -1); jkaEmitted = jkaState; jkaEmittedValid = GL_TRUE; }
        if (indices) jkaSubmitDrawIndexedTimed(verts, count, indices, indexCount);
        else         jkaSubmitDrawTimed(verts, count);
        return;
    }

    /* Two-sided stencil with differing ops: PICA200 has a single
     * stencil-op register, so split into cull-separated passes. Each
     * fragment is front- or back-facing, so applying the matching
     * face's ops to the matching cull pass reproduces two-sided
     * stencil exactly. This is what makes the renderer's
     * one-drawcall Carmack's-reverse path (FRONT: INCR_WRAP,
     * BACK: DECR_WRAP) work on this hardware. */
    JKA_LOG_ONCE("jkaGL: StencilOpSeparate with differing front/back ops: draw split into two cull-separated passes (single hardware stencil-op register)");
    if (jkaState.cullFace && jkaState.cullMode == GL_FRONT)
    {
        /* Only back faces survive the user's cull: back ops alone. */
        jkaSubmitEmitTimed(&jkaState.stFailB, -1);
        if (indices) jkaSubmitDrawIndexedTimed(verts, count, indices, indexCount);
        else         jkaSubmitDrawTimed(verts, count);
    }
    else if (jkaState.cullFace && jkaState.cullMode == GL_BACK)
    {
        jkaSubmitEmitTimed(&jkaState.stFail, -1);
        if (indices) jkaSubmitDrawIndexedTimed(verts, count, indices, indexCount);
        else         jkaSubmitDrawTimed(verts, count);
    }
    else
    {
        static const GLenum backFirst = 0; (void)backFirst;
        jkaSubmitEmitTimed(&jkaState.stFailB, (int)gpuCullFor(GL_FRONT, jkaState.frontFace)); /* draw back faces, back ops */
        if (indices) jkaSubmitDrawIndexedTimed(verts, count, indices, indexCount);
        else         jkaSubmitDrawTimed(verts, count);
        jkaSubmitEmitTimed(&jkaState.stFail, (int)gpuCullFor(GL_BACK, jkaState.frontFace));   /* draw front faces, front ops */
        if (indices) jkaSubmitDrawIndexedTimed(verts, count, indices, indexCount);
        else         jkaSubmitDrawTimed(verts, count);
    }
    jkaEmittedValid = GL_FALSE; /* overrides were emitted; force re-emit next draw */
}

void jkaBackend_Submit(const JkaVertex *verts, int count)
{
    jkaSubmitInternal(verts, count, NULL, 0);
}

void jkaBackend_SubmitIndexed(const JkaVertex *verts, int vertCount,
                              const unsigned short *indices, int indexCount)
{
    jkaSubmitInternal(verts, vertCount, indices, indexCount);
}

#else /* JKA_GL_NO_BACKEND: host syntax/symbol check build */

static int jkaInFrameHost = 0;
static unsigned jkaFramesHost = 0;

int jkaBackend_Init(void) { return 1; }
void jkaBackend_Shutdown(void) { }
void jkaBackend_BeginFrame(void) { jkaInFrameHost = 1; jkaEmittedValid = GL_FALSE; }
void jkaBackend_Present(int eye) { (void)eye; jkaInFrameHost = 0; jkaFramesHost++; }
int jkaBackend_InFrame(void) { return jkaInFrameHost; }
unsigned jkaBackend_FrameCount(void) { return jkaFramesHost; }
void jkaBackend_Finish(void) { }
void jkaBackend_Clear(GLbitfield mask) { (void)mask; }
void jkaBackend_Submit(const JkaVertex *verts, int count) { (void)verts; (void)count; }
void jkaBackend_SubmitIndexed(const JkaVertex *verts, int vertCount, const unsigned short *indices, int indexCount) { (void)verts; (void)vertCount; (void)indices; (void)indexCount; }
JkaVertex *jkaBackend_DirectVerts(int vertCount) { (void)vertCount; return NULL; }
unsigned short *jkaBackend_DirectIndices(int indexCount) { (void)indexCount; return NULL; }
void jkaGLDebugRingStats(unsigned *vHigh, unsigned *iHigh, unsigned *flushes)
{ if (vHigh) *vHigh = 0; if (iHigh) *iHigh = 0; if (flushes) *flushes = 0; }
void jkaGLDebugArmClipLog(void) { }
void jkaGLDebugArmStateLog(void) { }
void jkaGLDebugArmCensus(int submits) { (void)submits; }
void jkaGLDebugArmCensus2(int submits) { (void)submits; }
void jkaGLDebugSetDepthKill(int on) { (void)on; }
void jkaGLDebugSetEmitAll(int on) { (void)on; }
void jkaGLDebugSetIsolateSubmit(int idx) { (void)idx; }
void jkaGLDebugArmFloorLog(void) { }

#endif /* JKA_HAVE_C3D */
