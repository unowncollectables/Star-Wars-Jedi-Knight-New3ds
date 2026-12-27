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
#include "jka_witness.h" /* M5B12: THE WITNESS backend stamps (6-12) */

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
    JKWitnessStamp(JK_WP_BEGINFRAME); /* M5B12 witness wp 6 */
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

/* M5B14 Lane D — bottom-screen UI seam state (see jka_gl_platform.h).
 * The hook/dirty registrations live here (shared section) so the
 * NO_BACKEND host build links them too; the bottom target itself
 * and the present-path invocation live in the C3D backend below. */
static jkaGLBottomDrawHook jkaBottomHook = NULL;
static jkaGLBottomDirtyFn  jkaBottomDirtyFn = NULL;
static int                 jkaPreviewSeenFlag = 0;

void jkaGL_SetBottomDrawHook(jkaGLBottomDrawHook fn) { jkaBottomHook = fn; }
void jkaGL_SetBottomDirtyFn(jkaGLBottomDirtyFn fn) { jkaBottomDirtyFn = fn; }
int jkaGLDebugPreviewSeen(void) { return jkaPreviewSeenFlag; }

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
static void jkaUnitCtlInit(void);
static unsigned jkaEmittedUploadGen; /* JK M5B55 TEXUNIT */
static int jkaUnitCtlOK;
static unsigned jkaUnitBinds, jkaUnitSkips, jkaUnitOffs;
static int jkaUnitCacheValid; /* JK M5B55 TEXUNIT: defined with the unit cache below; cleared wherever emitted state is invalidated */

#define JKA_SCREEN_W 400
#define JKA_SCREEN_H 240
#ifdef JKA_TEST_VBUF_VERTS /* emulator test builds only: force wraps */
#define JKA_VBUF_VERTS JKA_TEST_VBUF_VERTS
#else
#define JKA_VBUF_VERTS 65536
#endif
#ifdef JKA_TEST_IBUF_INDICES /* emulator test builds only: force wraps */
#define JKA_IBUF_INDICES JKA_TEST_IBUF_INDICES
#else
#define JKA_IBUF_INDICES 196608 /* u16 index buffer for the indexed path; M5B49: 3x, so a frame rarely wraps it */
#endif

/* JK M5B52 CMDBUF: GPU command list size and the room every submit
 * needs left in it (one submit = up to two state emits, with a fog
 * LUT that alone is ~130 words, plus uniforms and the draws). */
#ifndef JKA_CMDBUF_BYTES /* a test build may shrink it to force early submits */
#define JKA_CMDBUF_BYTES          0x80000u /* 512 KB (citro3d default 256 KB) */
#endif
#define JKA_CMDBUF_RESERVE_WORDS  8192u    /* 32 KB */
static unsigned jkaCmdFlushes = 0;
/* JK M5B53 CLEARORDER: set once a draw is queued in the current command
 * list; a mid-frame clear then splits the list first (see Clear). */
static int jkaDrawnSinceSplit = 0;
static unsigned jkaClearSplits = 0;
/* GX queue entries this layer added since the queue last ran (citro3d's
 * queue holds 32 per frame and libctru panics when it is full). */
static int jkaGxQueueAdds = 0;
static void ringFlush(const char *why); /* M5B53: used by Clear */
static unsigned jkaCmdPeakPct = 0;

/* JK M5B59 EARLYKICK
 *
 * citro3d stops its GX queue at C3D_FrameBegin and runs it only at
 * C3D_FrameEnd, so the GPU starts a frame's drawing only once the CPU
 * has issued all of it, and the next frame's first draw then waits for
 * that drawing to finish (M5B58 console log: up to 26 ms a frame of CPU
 * waiting in the busiest yavin1b scenes). Now the command list is
 * handed to the GPU in pieces while the frame is built (C3D_FrameSplit
 * + the queue run), so the GPU draws the start of a frame while the CPU
 * still builds the rest.
 *
 * Once the queue runs, every later queue add starts at once, so the
 * CPU data cache is written back to memory BEFORE each add (the full
 * linear heap, exactly what C3D_FrameEnd(0) flushes, but before the
 * add instead of after it): splits, the frame end, and the split a
 * mid-frame clear makes. A texture write into memory a queued draw may
 * still read (TexSubImage on a texture bound earlier this frame,
 * TexImage over one, a delete) first waits for the queued work.
 * gxQueue is the first field of citro3d's context; jkaKickInit checks
 * it (32 entries, an entry array) and leaves kicks off otherwise. */
/* JK M5B61 HANGWATCH: every GPU wait marks what the game thread waits on,
 * so the watchdog (main.cpp) can name it if a wait never returns. */
extern void JK_Stage(const char *what);
static inline bool jkaWFrameBegin(u8 flags) { JK_Stage("gpu frame-begin wait"); const bool r = C3D_FrameBegin(flags); JK_Stage("gpu after frame-begin"); return r; }
static inline void jkaWFrameEnd(u8 flags) { JK_Stage("gpu frame-end"); C3D_FrameEnd(flags); JK_Stage("gpu after frame-end"); }
static inline void jkaWFrameSync(void) { JK_Stage("gpu frame-sync wait"); C3D_FrameSync(); JK_Stage("gpu after frame-sync"); }
static inline void jkaWFrameSplit(u8 flags) { JK_Stage("gpu frame-split"); C3D_FrameSplit(flags); JK_Stage("gpu after frame-split"); }
static inline bool jkaWQueueWait(gxCmdQueue_s *q, s64 t) { JK_Stage("gpu queue wait (texture in use)"); const bool r = gxCmdQueueWait(q, t); JK_Stage("gpu after queue wait"); return r; }
#define JKA_KICK_FIRST   6   /* submits before the first piece: the GPU starts early */
#define JKA_KICK_EVERY  40   /* submits per later piece */
#define JKA_KICK_MAXADDS 18  /* queue entries per frame the kicks may bring it to (32 max; clears, frame end, transfers need room) */
extern unsigned char __C3D_Context[];
static int jkaBottomDrawing; /* defined below (M5B14 Lane D) */
static int jkaInFrame;       /* defined below */
static int jkaKickOK = 0;          /* citro3d layout checked */
static int jkaKickEnabled = 1;     /* r_jkEarlyKick */
static int jkaKickActive = 0;      /* the queue runs this frame: later adds start at once */
static int jkaSubmitsSinceKick = 0;
static unsigned jkaKicksThisFrame = 0;
static unsigned jkaKickCount = 0, jkaKickSyncs = 0, jkaKickFrames = 0;
static unsigned long long jkaKickTicks = 0; /* CPU time the pieces cost (cache write-back + split) */
static unsigned jkaKickBloom[128]; /* textures bound for a draw since the GPU was last idle (4096-bit filter: ~150 textures a frame leave a few % false waits) */

static void jkaKickInit(void)
{
    gxCmdQueue_s *q = (gxCmdQueue_s *)__C3D_Context;
    jkaKickOK = (q->maxEntries == 32 && q->entries != NULL);
    jkaGL_Log("jkaGL M5B59 EARLYKICK: %s (citro3d queue %s)", jkaKickOK ? "on" : "OFF",
              jkaKickOK ? "found" : "not where expected; frames go to the GPU at their end as before");
}
static void jkaLinearFlushAll(void)
{
    extern u32 __ctru_linear_heap, __ctru_linear_heap_size;
    GSPGPU_FlushDataCache((void *)__ctru_linear_heap, __ctru_linear_heap_size);
}
/* the GPU is idle (frame begin, ring fence): nothing kicked is in flight */
static void jkaKickReset(void)
{
    jkaKickActive = 0;
    jkaSubmitsSinceKick = 0;
    jkaKicksThisFrame = 0;
    memset(jkaKickBloom, 0, sizeof(jkaKickBloom));
}
static inline unsigned jkaKickHash(const void *p) { const unsigned x = (unsigned)(size_t)p; return ((x >> 4) ^ (x >> 16)) & 4095u; }
static inline void jkaKickNoteTex(const void *tex) { if (tex) { const unsigned h = jkaKickHash(tex); jkaKickBloom[h >> 5] |= 1u << (h & 31); } }
/* before a queue add: once the queue runs, the add starts at once */
static void jkaPreQueueAdd(void) { if (jkaKickActive) jkaLinearFlushAll(); }
/* C3D_FrameEnd with the data written back before its command list goes in */
static void jkaFrameEnd(void)
{
    if (jkaKickActive) { jkaLinearFlushAll(); jkaWFrameEnd(GX_CMDLIST_FLUSH); }
    else jkaWFrameEnd(0);
}
static void jkaKickMaybe(void)
{
    if (!jkaKickOK || !jkaKickEnabled || !jkaInFrame || jkaBottomDrawing) return;
    if (++jkaSubmitsSinceKick < (jkaKicksThisFrame ? JKA_KICK_EVERY : JKA_KICK_FIRST)) return;
    if (jkaGxQueueAdds >= JKA_KICK_MAXADDS || !jkaDrawnSinceSplit) return;
    const u64 jkaKt0 = svcGetSystemTick();
    jkaLinearFlushAll();
    jkaWFrameSplit(GX_CMDLIST_FLUSH);
    jkaKickTicks += svcGetSystemTick() - jkaKt0;
    jkaGxQueueAdds++;
    jkaDrawnSinceSplit = 0;
    jkaSubmitsSinceKick = 0;
    if (!jkaKickActive) { gxCmdQueueRun((gxCmdQueue_s *)__C3D_Context); jkaKickActive = 1; jkaKickFrames++; }
    jkaKicksThisFrame++;
    jkaKickCount++;
}
int jkaBackend_TexMaybeInFlight(const void *c3dTex)
{
    if (!jkaKickActive || !c3dTex) return 0;
    { const unsigned h = jkaKickHash(c3dTex); return (jkaKickBloom[h >> 5] >> (h & 31)) & 1u; }
}
void jkaBackend_KickSync(void)
{
    if (!jkaKickActive) return;
    jkaWQueueWait((gxCmdQueue_s *)__C3D_Context, -1);
    /* the filter is kept until the frame's end: later draws that reuse
     * the emitted state bind nothing new, so they would not be noted */
    jkaKickSyncs++;
}
void jkaGLSetEarlyKick(int on) { jkaKickEnabled = on ? 1 : 0; }

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

static C3D_RenderTarget *jkaTarget = NULL;
/* M5B14 Lane D: the bottom-screen target (320x240 -> GFX_BOTTOM),
 * created beside the top target; NULL when creation failed (the UI
 * module stays inert — never a boot blocker, impl spec §3.2). */
static C3D_RenderTarget *jkaBottomTarget = NULL;
/* M5B14 integration fix (gate finding): set while the bottom
 * hook draws. The bottom UI's own quad submits under a
 * 320x240 viewport through jkaSubmitInternal and would
 * otherwise trip the PREVIEWDRAW census below — poisoning
 * the CREATION discriminator (jkaGLDebugPreviewSeen) with
 * the UI's own draws. Excluding the hook's submits restores
 * the census's pre-M5B14 semantics exactly: engine submits
 * only (there was no bottom target before this rung). */
static int jkaBottomDrawing = 0; /* (tentative definition above, M5B59) */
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
    /* JK M5B52 CMDBUF: the GPU command list holds a whole frame's
     * commands until Present (or a ring flush) submits it. The M5B51
     * yavin1 cutscene (~250 draws a frame, state + uniforms each)
     * filled citro3d's default 256 KB list and libctru's GPUCMD_Add
     * stopped the console with svcBreak (crash_dump_00000052: PC
     * svcBreak, LR GPUCMD_Add, from jkaSubmitDrawIndexedTimed).
     * Twice the size now, and jkaSubmitInternal submits the list
     * early (ringFlush) before it can fill. */
    if (!C3D_Init(JKA_CMDBUF_BYTES))
    { jkaGL_Log("jkaGL: C3D_Init failed"); return 0; }
    jkaUnitCtlInit(); /* JK M5B55 TEXUNIT: check citro3d's layout, start with no units bound */
    jkaKickInit(); /* JK M5B59 EARLYKICK */

    jkaTarget = C3D_RenderTargetCreate(JKA_SCREEN_H, JKA_SCREEN_W, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (!jkaTarget)
    { jkaGL_Log("jkaGL: C3D_RenderTargetCreate failed"); C3D_Fini(); return 0; }
    C3D_RenderTargetSetOutput(jkaTarget, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

    /* M5B14 Lane D: bottom target beside the top target (citro3d's
     * (height, width) order, matching the top call). Depth/stencil
     * mirrors the top format though the UI never uses it. Failure
     * is logged once and the UI stays inert; init still succeeds. */
    /* M5B62 VRAMTEX: no depth buffer for the bottom panel (it draws one
     * flat quad with depth testing off); its 300 KB of VRAM go to textures */
    jkaBottomTarget = C3D_RenderTargetCreate(JKA_SCREEN_H, 320, GPU_RB_RGBA8, -1);
    if (!jkaBottomTarget)
        jkaGL_Log("jkaGL: bottom target create failed - bottom UI disabled");
    else
        C3D_RenderTargetSetOutput(jkaBottomTarget, GFX_BOTTOM, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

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
    AttrInfo_AddLoader(attr, 1, GPU_UNSIGNED_BYTE, 4); /* v1 colour: bytes, scaled to 0..1 in the shader (M5B57 BYTECOLOR) */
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
    /* M5B14 Lane D: bottom target rides the existing shutdown ladder
     * in its existing order (skipped whole on the parked exit with
     * the rest of the ladder — registry class 44). */
    if (jkaBottomTarget) { C3D_RenderTargetDelete(jkaBottomTarget); jkaBottomTarget = NULL; }
    if (jkaTarget) { C3D_RenderTargetDelete(jkaTarget); jkaTarget = NULL; }
    shaderProgramFree(&jkaProgram);
    if (jkaDvlb) { DVLB_Free(jkaDvlb); jkaDvlb = NULL; }
    C3D_Fini();
    jkaInFrame = 0;
}

/* M5B14 Lane G, optimisation #1(a) (ingame-perf-plan §4.1a /
 * present-path-research §5): the SYNCDRAW->async FrameBegin A/B.
 * Default 0 = shipped behaviour (C3D_FRAME_SYNCDRAW). When set,
 * the begin tries C3D_FRAME_NONBLOCK; a busy return falls back
 * to SYNCDRAW so a frame always opens, and the miss is counted —
 * the FRAMET line carries async=/misses plus the GPU times, so
 * one window falsifies it. ringFlush keeps SYNCDRAW (its fence
 * semantics are required there, class 80 audit). */
static int      jkaFrameBeginAsync = 0;
static unsigned jkaFrameBeginAsyncMisses = 0;
static float    jkaGpuDrawingMs = 0.0f, jkaGpuProcessingMs = 0.0f;
void jkaGLDebugSetFrameBeginAsync(int on) { jkaFrameBeginAsync = on ? 1 : 0; }
int jkaGLDebugFrameBeginAsync(unsigned *misses)
{
    if (misses) *misses = jkaFrameBeginAsyncMisses;
    return jkaFrameBeginAsync;
}
void jkaGLDebugGpuTimes(float *drawingMs, float *processingMs)
{
    if (drawingMs) *drawingMs = jkaGpuDrawingMs;
    if (processingMs) *processingMs = jkaGpuProcessingMs;
}
static int jkaBeginFrameRaw(void)
{
    if (jkaFrameBeginAsync)
    {
        if (jkaWFrameBegin(C3D_FRAME_NONBLOCK)) return 1;
        jkaFrameBeginAsyncMisses++;
        /* fall through to the shipped SYNCDRAW begin */
    }
    /* JK M5B54 NOVSYNCWAIT: SYNCDRAW also waits for the next VBlank
     * tick, up to 16.7 ms on top of the GPU wait. In game a frame takes
     * ~100 ms, so that wait was pure loss; the screen swap itself still
     * happens in VBlank (citro3d's VBlank handler), so nothing tears.
     * Frames faster than 60 fps (menus) keep the sync as the frame cap. */
    {
        static u64 lastBeginMs = 0;
        const u64 now = osGetTime();
        const int fast = (now - lastBeginMs) < 20; /* 20 ms: VBlank-paced gaps read 16-17 ms */
        lastBeginMs = now;
        return jkaWFrameBegin(fast ? C3D_FRAME_SYNCDRAW : 0) ? 1 : 0;
    }
}

/* JK M5B54 LATEBEGIN: WIN_Present presents and at once opens the next
 * frame, and opening a frame waits for the GPU to finish the one just
 * sent. The M5B52 run spent ~53 ms of CPU and ~58 ms of GPU per frame,
 * one after the other (wall ~110 ms). Opening is now deferred to the
 * first call that really needs an open frame (a draw, a clear, ring
 * space, a texture change, Present), so game logic and the renderer's
 * scene building for the next frame run while the GPU still draws the
 * last one. */
static int jkaBeginPending = 0;
static void jkaBeginFrameNow(void);
void jkaBackend_EnsureFrame(void)
{
    if (jkaBeginPending && !jkaInFrame)
    {
        jkaBeginPending = 0;
        jkaBeginFrameNow();
    }
}

void jkaBackend_BeginFrame(void)
{
    if (!jkaTarget) return;
    if (jkaInFrame) return;
    jkaBeginPending = 1;
}

volatile unsigned long long jkaGlBeginWaitTicks = 0; /* M5B57 BEGINWAIT */
static void jkaBeginFrameNow(void)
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
    /* JK M5B57 BEGINWAIT: the begin waits for the previous frame's GPU
     * work; since M5B54 it runs inside the frame's first draw, so its
     * wait is timed apart from that draw's vertex copy. */
    const u64 jkaBwT0 = svcGetSystemTick();
    if (jkaTexVramDue()) jkaTexVramPromote();	/* M5B62 VRAMTEX: between frames, nothing open */
    jkaTexMipStep();	/* M5B63 MIPS: distance copies, a few ms a frame until done */
    const int jkaBwOk = jkaBeginFrameRaw();
    jkaGlBeginWaitTicks += svcGetSystemTick() - jkaBwT0;
    if (!jkaBwOk)
    {
        /* citro3d says a frame IS in progress although jkaInFrame was
         * 0 — the two frame states have desynced. Do not pretend a
         * fresh frame began (no queue reset happened); re-sync to
         * the frame that demonstrably exists and log it (once), so
         * the desync is evidence, not a silent Sam-shaped trap. */
        JKA_LOG_ONCE("jkaGL: C3D_FrameBegin returned FALSE with no frame open in the layer — frame-state desync; re-syncing to citro3d's open frame (class 13)");
        jkaGpuDrawingMs = C3D_GetDrawingTime(); jkaGpuProcessingMs = C3D_GetProcessingTime(); /* M5B14: previous frame fenced by the begin */
        C3D_FrameDrawOn(jkaTarget);
        jkaTexFrameTick(); /* M4-5: age the retired GPU-object/stage list */
        jkaInFrame = 1;
        jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0;
        jkaProbeFrameSubmitIdx = 0;
        jkaVCursor = 0; /* M5B4 ring: SYNCDRAW above fenced the previous frame */
        jkaICursor = 0;
        jkaDrawnSinceSplit = 0;
        jkaGxQueueAdds = 0;
        jkaKickReset(); /* M5B59 */
        return;
    }
    jkaGpuDrawingMs = C3D_GetDrawingTime(); jkaGpuProcessingMs = C3D_GetProcessingTime(); /* M5B14: previous frame fenced by the begin */
    C3D_FrameDrawOn(jkaTarget);
    jkaTexFrameTick(); /* M4-5: age the retired GPU-object/stage list */
    jkaInFrame = 1;
    jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0; /* re-emit all state on the frame's first draw */
    jkaProbeFrameSubmitIdx = 0; /* M4-4 probe: per-frame submit ordinal */
    jkaVCursor = 0; /* M5B4 ring: the SYNCDRAW begin fenced the previous
                     * frame, so both rings restart at offset 0 */
    jkaICursor = 0;
    jkaDrawnSinceSplit = 0;
    jkaGxQueueAdds = 0;
    jkaKickReset(); /* M5B59 EARLYKICK: the begin waited for the GPU */
}

void jkaBackend_Present(int eye)
{
    JKWitnessStamp(JK_WP_ENDFRAME); /* M5B12 witness wp 12 */
    if (eye != 0)
        JKA_LOG_ONCE("jkaGL: Present(eye=%d) — Spike A is mono; rendering eye 0 only (scope R6)", eye);
    jkaBackend_EnsureFrame(); /* M5B54 LATEBEGIN: a frame with no draws still presents */
    if (!jkaInFrame) return;
    /* M4-7: the M4-6 sentinel present hook that ran here is deleted
     * with the sentinel section (gl_texture.c). */
    /* M5B14 Lane D: bottom-screen draw hook — inside THIS already-
     * open frame, before frame close, only when the UI reports
     * transfer-dirty. Target switches are not waits; this site adds
     * no FrameBegin/FrameEnd/FrameSync/queue-wait of its own (the
     * FrameEnd below is the renderer's own, pre-existing). If no
     * frame is open the hook never fires (the early return above)
     * and the UI keeps its dirty flag (impl spec §3.3, kit §7.3). */
    if (jkaBottomTarget && jkaBottomHook && jkaBottomDirtyFn && jkaBottomDirtyFn())
    {
        C3D_FrameDrawOn(jkaBottomTarget);
        jkaBottomDrawing = 1;
        jkaBottomHook();
        jkaBottomDrawing = 0;
        C3D_FrameDrawOn(jkaTarget);
        jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0; /* borrowed state: re-emit next submit */
    }
    jkaFrameEnd(); /* M5B59 EARLYKICK: data written back before the last piece goes in */
    jkaInFrame = 0;
    jkaFrames++;
    if (jkaKicksThisFrame == 0) { /* nothing kicked: next frame starts clean anyway */ }
    if ((jkaFrames % 600) == 0 && jkaKickOK)
    {   /* JK M5B59 EARLYKICK: pieces handed to the GPU early, frames that did, texture waits */
        jkaGL_Log("jkaGL M5B59 EARLYKICK 600f: pieces=%u frames=%u texwaits=%u cost=%.2f ms/frame (on=%d)", jkaKickCount, jkaKickFrames, jkaKickSyncs,
                  (double)jkaKickTicks / 268111.0 / 600.0, jkaKickEnabled);
        jkaKickCount = jkaKickFrames = jkaKickSyncs = 0; jkaKickTicks = 0;
    }
    if ((jkaFrames % 600) == 0 && jkaUnitCtlOK && (jkaUnitBinds || jkaUnitSkips || jkaUnitOffs))
    {   /* JK M5B55 TEXUNIT: per 600 frames, unit binds made, binds skipped (same texture), units switched off */
        jkaGL_Log("jkaGL M5B55 TEXUNIT 600f: binds=%u skipped=%u off=%u", jkaUnitBinds, jkaUnitSkips, jkaUnitOffs);
        jkaUnitBinds = jkaUnitSkips = jkaUnitOffs = 0;
    }
    /* JK M5B52 CMDBUF: log each new 10% step of the command list's
     * peak use (from 40%), so a run shows how close frames come. */
    {
        const unsigned pct = (unsigned)(C3D_GetCmdBufUsage() * 100.0f);
        if (pct >= 40 && pct >= jkaCmdPeakPct + 10)
        {
            jkaCmdPeakPct = pct - (pct % 10);
            jkaGL_Log("jkaGL M5B52 CMDBUF peak %u%% of %u KB in frame %u (early submits so far %u)",
                      pct, JKA_CMDBUF_BYTES / 1024u, jkaFrames, jkaCmdFlushes);
        }
    }
}

int jkaBackend_InFrame(void) { return jkaInFrame || jkaBeginPending; } /* M5B54: a pending frame counts as open */
unsigned jkaBackend_FrameCount(void) { return jkaFrames; }

/* M5B14 Lane D: bottom target readiness for the UI module. */
int jkaGL_BottomTargetReady(void) { return jkaBottomTarget != NULL; }

/* JK M5B22 — LOAD PUMP: present the bottom screen ALONE while no
 * engine frame is open. A JKA map load runs inside one Com_Frame
 * and presents nothing for minutes, so the bottom LOADING panel
 * (which only drew inside jkaBackend_Present) froze with the rest
 * of the screen and the load looked hung. This opens a frame that
 * draws ONLY the bottom target: C3D_FrameEnd transfers only targets
 * drawn on this frame, so the top screen keeps its last image.
 * Returns 1 when a bottom frame was presented. Never called with
 * a frame open (checked), never from inside the GL layer. */
int jkaGL_PumpBottomOnly(void)
{
    if (!jkaTarget || !jkaBottomTarget || !jkaBottomHook) return 0;
    /* M5B24: the client keeps a frame OPEN at all times (WIN_Present
     * presents then re-opens; the LoadScreen interleave does the same),
     * so during a load jkaInFrame is 1 and the M5B22/23 pump never ran
     * (exit line loadpumps=0). Present the open frame -- the bottom
     * hook fires inside Present when dirty -- and re-open it, exactly
     * the interleave M4_LoadStage already performs mid-boot. */
    if (jkaInFrame || jkaBeginPending) /* M5B54: pending = open */
    {
        jkaBackend_Present(0);
        jkaBackend_BeginFrame();
        return 1;
    }
    if (!jkaWFrameBegin(C3D_FRAME_SYNCDRAW)) return 0;
    jkaKickReset(); /* M5B59 */
    /* SYNCDRAW fenced the previous frame: rings restart, as in BeginFrame */
    jkaVCursor = 0;
    jkaICursor = 0;
    C3D_FrameDrawOn(jkaBottomTarget);
    jkaInFrame = 1;
    jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0;
    jkaBottomDrawing = 1;
    jkaBottomHook();
    jkaBottomDrawing = 0;
    jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0; /* borrowed state: re-emit next submit */
    jkaWFrameEnd(0);
    jkaInFrame = 0;
    return 1;
}

void jkaBackend_Finish(void)
{
    /* Real fence when outside a frame (C3D_FrameSync waits for the GPU
     * frame-completion signal). Inside a frame citro3d offers no
     * mid-frame fence; commands flush at FrameEnd — logged once. */
    if (jkaInFrame || jkaBeginPending) /* M5B54: a pending frame counts as open */
        JKA_LOG_ONCE("jkaGL: Finish inside a frame: citro3d has no mid-frame fence; commands flush at FrameEnd (frame-granularity Finish)");
    else if (jkaTarget)
        jkaWFrameSync();
}

void jkaBackend_Clear(GLbitfield mask)
{
    C3D_ClearBits bits = 0;
    u32 depthWord;
    jkaBackend_EnsureFrame(); /* M5B54 LATEBEGIN */
    if (!jkaTarget || !jkaInFrame) return;
    if (mask & GL_COLOR_BUFFER_BIT) bits |= C3D_CLEAR_COLOR;
    if (mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT)) bits |= C3D_CLEAR_DEPTH;
    if (!bits) return;
    /* JK M5B53 CLEARORDER: citro3d's clear is a GX memory fill on the GX
     * queue, but this frame's draws sit in the command list until
     * FrameEnd, so a clear issued AFTER draws ran BEFORE all of them.
     * The real view's depth clear after the yavin sky-portal scene was
     * therefore lost: the world depth-tested against the portal's
     * distant mountains, which showed as pale humps over the ground and
     * trees (Nate's M5B52 videos). Submit the draws so far first
     * (C3D_FrameSplit flushes and invalidates the framebuffer), so the
     * fill lands between them and the draws after it. */
    if (jkaGxQueueAdds >= 24)
    {
        /* Queue nearly full: run it (NOPRESENT flush) instead of adding
         * a split; the draws so far are then done before the fill. */
        ringFlush("GX queue nearly full before a clear");
        jkaDrawnSinceSplit = 0;
    }
    else if (jkaDrawnSinceSplit)
    {
        jkaPreQueueAdd(); /* M5B59 EARLYKICK: the queue may already run */
        jkaWFrameSplit(0);
        jkaGxQueueAdds++;
        jkaDrawnSinceSplit = 0;
        jkaClearSplits++;
        if (jkaClearSplits <= 4 || (jkaClearSplits & 4095) == 0)
            jkaGL_Log("jkaGL M5B53 CLEARORDER split #%u: draws submitted before a mid-frame clear (mask=%x)",
                      jkaClearSplits, (unsigned)mask);
    }
    /* Depth buffer word: inverted depth (1.0 at near) in the top 24 bits,
     * stencil in the low 8 (PICA200 DEPTH24_STENCIL8 layout). */
    depthWord = ((u32)((1.0 - jkaState.clearDepth) * 16777215.0) << 8) |
                (u32)(jkaState.clearStencil & 0xFF);
#ifdef JK_GATE_PREVIEWCLIP
    if (mask & GL_DEPTH_BUFFER_BIT)
        jkaGL_Log("jkaGL PVCLR mask=%x vp=%d,%d %dx%d scis=%d clearDepth=%.3f word=%08x",
                  (unsigned)mask,
                  jkaState.viewport[0], jkaState.viewport[1],
                  jkaState.viewport[2], jkaState.viewport[3],
                  (int)jkaState.scissorTest, (float)jkaState.clearDepth,
                  (unsigned)depthWord);
#endif
    jkaGxQueueAdds++; /* the fill below */
    C3D_RenderTargetClear(jkaTarget, bits,
                          packRGBA8(jkaState.clearColor[0], jkaState.clearColor[1],
                                    jkaState.clearColor[2], jkaState.clearColor[3]),
                          depthWord);

    /* M5B9 sub-rect depth clear, in-queue (phase2/m5-9-impl.md):
     * the character-preview view clears depth with a sub-rect
     * viewport active. The GX memory fill above is issued on the
     * GX queue while draws accumulate in citro3d's render queue;
     * in the Azahar gate the fill's effect was not visible to the
     * preview scene's draws — the model depth-tested against its
     * own previous frames and only a sliver survived (the same
     * draws render whole with the depth test killed). Belt and
     * braces: for a depth clear issued under a sub-rect viewport,
     * ALSO clear depth through the rasterizer itself — a
     * fullscreen far-plane triangle, color-masked off, depth func
     * ALWAYS — submitted in-queue, in order, on any backend. Full
     * views keep the fill alone (proven path). Cost: one
     * depth-only fullscreen pass per sub-rect view clear. */
    if ((bits & C3D_CLEAR_DEPTH) &&
        (jkaState.viewport[0] != 0 || jkaState.viewport[1] != 0 ||
         jkaState.viewport[2] < 400 || jkaState.viewport[3] < 240))
    {
        const GLint saveVp[4] = { jkaState.viewport[0], jkaState.viewport[1],
                                  jkaState.viewport[2], jkaState.viewport[3] };
        const GLint saveSc[4] = { jkaState.scissor[0], jkaState.scissor[1],
                                  jkaState.scissor[2], jkaState.scissor[3] };
        const GLboolean saveScis = jkaState.scissorTest;
        const GLboolean saveCM[4] = { jkaState.colorMask[0], jkaState.colorMask[1],
                                      jkaState.colorMask[2], jkaState.colorMask[3] };
        const GLboolean saveDT = jkaState.depthTest, saveDM = jkaState.depthMask;
        const GLenum saveDF = jkaState.depthFunc;
        const GLboolean saveBlend = jkaState.blend, saveCull = jkaState.cullFace;
        const GLdouble saveDN = jkaState.depthNear, saveDFar = jkaState.depthFar;
        static const JkaVertex tri[3] = {
            { { -1.0f,  1.0f, 1.0f }, { 255, 255, 255, 255 }, { { 0, 0 }, { 0, 0 } } },
            { { -1.0f, -3.0f, 1.0f }, { 255, 255, 255, 255 }, { { 0, 0 }, { 0, 0 } } },
            { {  3.0f,  1.0f, 1.0f }, { 255, 255, 255, 255 }, { { 0, 0 }, { 0, 0 } } },
        };
        jkaState.viewport[0] = 0; jkaState.viewport[1] = 0;
        jkaState.viewport[2] = 400; jkaState.viewport[3] = 240;
        jkaState.scissorTest = GL_FALSE;
        jkaState.colorMask[0] = jkaState.colorMask[1] =
        jkaState.colorMask[2] = jkaState.colorMask[3] = GL_FALSE;
        jkaState.depthTest = GL_TRUE; jkaState.depthMask = GL_TRUE;
        jkaState.depthFunc = GL_ALWAYS;
        jkaState.blend = GL_FALSE; jkaState.cullFace = GL_FALSE;
        jkaState.depthNear = 0.0; jkaState.depthFar = 1.0;
        jkaGLMatrixMode(GL_PROJECTION); jkaGLPushMatrix(); jkaGLLoadIdentity();
        jkaGLMatrixMode(GL_MODELVIEW);  jkaGLPushMatrix(); jkaGLLoadIdentity();
        jkaBackend_Submit(tri, 3);
        jkaGLMatrixMode(GL_PROJECTION); jkaGLPopMatrix();
        jkaGLMatrixMode(GL_MODELVIEW);  jkaGLPopMatrix();
        jkaState.viewport[0] = saveVp[0]; jkaState.viewport[1] = saveVp[1];
        jkaState.viewport[2] = saveVp[2]; jkaState.viewport[3] = saveVp[3];
        jkaState.scissor[0] = saveSc[0]; jkaState.scissor[1] = saveSc[1];
        jkaState.scissor[2] = saveSc[2]; jkaState.scissor[3] = saveSc[3];
        jkaState.scissorTest = saveScis;
        jkaState.colorMask[0] = saveCM[0]; jkaState.colorMask[1] = saveCM[1];
        jkaState.colorMask[2] = saveCM[2]; jkaState.colorMask[3] = saveCM[3];
        jkaState.depthTest = saveDT; jkaState.depthMask = saveDM;
        jkaState.depthFunc = saveDF;
        jkaState.blend = saveBlend; jkaState.cullFace = saveCull;
        jkaState.depthNear = saveDN; jkaState.depthFar = saveDFar;
        JKA_LOG_ONCE("jkaGL M5B19 sub-rect depth clear: in-queue far triangle issued alongside the GX fill");
    }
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

/* --- M5B14 D3 STATECHK (backdrop-floorhunt-prep §2) ----------------
 * Log-only emitted-state witness: after emitState hands state to
 * citro3d for a submit, the submit path classifies the submit
 * (backdrop = unit 0 bound to the cinematic texture; ui = first
 * later submit in the same frame bound to a different texture)
 * and logs the per-unit values verbatim. Auto-arms once per run
 * when the cinematic reaches 10 applied subs; captures 3 frames
 * per arm, then disarms. jkaGLDebugSetStateChk re-arms. The hook
 * reads state only — it writes nothing. */
static unsigned jkaStateChkTevFnv[2] = { 0, 0 };
static unsigned jkaStateChkFnv(const void *p, size_t n)
{
    const unsigned char *b = (const unsigned char *)p;
    unsigned h = 2166136261u; size_t i;
    for (i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    return h;
}
static int      jkaStateChkArmed = 0;      /* capturing */
static int      jkaStateChkArmReq = 0;     /* re-arm requested */
static int      jkaStateChkFramesLeft = 0;
static int      jkaStateChkAutoArmed = 0;  /* the once-per-run auto-arm spent */
static unsigned jkaStateChkFrame = 0;      /* jkaFrames at last backdrop line */
static int      jkaStateChkUiDone = 0;     /* ui line already logged for jkaStateChkFrame */
void jkaGLDebugSetStateChk(int on)
{
    if (on) { jkaStateChkArmReq = 1; jkaStateChkArmed = 0; }
    else jkaStateChkArmed = 0;
}
static void stateChkMaybeArm(void)
{
    if (jkaStateChkArmed) return;
    if (jkaStateChkArmReq ||
        (!jkaStateChkAutoArmed && jkaGLDebugCinTexName() &&
         jkaGLDebugTexSubApplied() >= 10))
    {
        jkaStateChkArmReq = 0;
        jkaStateChkAutoArmed = 1;
        jkaStateChkArmed = 1;
        jkaStateChkFramesLeft = 3;
        jkaStateChkUiDone = 1; /* no ui line until a backdrop line opens a frame */
        jkaGL_Log("jkaGL M5B19 STATECHK attr v2=float2 v3=float2 perm=0x3210 (init-fixed control)");
    }
}
static void stateChkLog(const char *kind)
{
    unsigned tex[2]; int en[2], img[2], fmt[2], maxlvl[2]; unsigned param[2];
    int u;
    for (u = 0; u < 2; u++)
    {
        C3D_Tex *ct = (C3D_Tex *)jkaTexBoundC3D(u);
        tex[u] = jkaTexDebugBoundName(u);
        en[u] = jkaState.tex2d[u] ? 1 : 0;
        img[u] = jkaTexBoundHasImage(u);
        fmt[u] = ct ? (int)ct->fmt : -1;
        param[u] = ct ? ct->param : 0;
        maxlvl[u] = ct ? (int)ct->maxLevel : -1;
    }
    jkaGL_Log("jkaGL M5B19 STATECHK draw=%s frame=%u u0 tex=%u en=%d img=%d fmt=%d param=%08x maxlvl=%d mode=0x%x u1 tex=%u en=%d img=%d fmt=%d param=%08x maxlvl=%d mode=0x%x tev=%08x/%08x",
              kind, jkaFrames,
              tex[0], en[0], img[0], fmt[0], param[0], maxlvl[0], (unsigned)jkaState.texEnvMode[0],
              tex[1], en[1], img[1], fmt[1], param[1], maxlvl[1], (unsigned)jkaState.texEnvMode[1],
              jkaStateChkTevFnv[0], jkaStateChkTevFnv[1]);
}
static void stateChkAfterEmit(void)
{
    unsigned cin, bound0;
    stateChkMaybeArm();
    if (!jkaStateChkArmed) return;
    cin = jkaGLDebugCinTexName();
    if (!cin) return;
    bound0 = jkaTexDebugBoundName(0);
    if (bound0 == cin)
    {
        if (jkaStateChkFrame == jkaFrames && jkaStateChkUiDone == 0) return; /* second backdrop submit, same frame */
        stateChkLog("backdrop");
        jkaStateChkFrame = jkaFrames;
        jkaStateChkUiDone = 0;
    }
    else if (!jkaStateChkUiDone && jkaStateChkFrame == jkaFrames &&
             jkaState.tex2d[0] && bound0)
    {
        stateChkLog("ui");
        jkaStateChkUiDone = 1;
        if (--jkaStateChkFramesLeft <= 0) jkaStateChkArmed = 0;
    }
}

/* --- TEV programming -------------------------------------------------- */
static void jkaTevSet(int stage, C3D_TexEnv *env); /* M5B55 TEXUNIT (below) */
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
        jkaStateChkTevFnv[stage & 1] = jkaStateChkFnv(&env, sizeof(env)); /* M5B14 D3 witness */
        jkaTevSet(stage, &env); /* M5B55 TEXUNIT: re-sent only when it changes */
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
    jkaStateChkTevFnv[stage & 1] = jkaStateChkFnv(&env, sizeof(env)); /* M5B14 D3 witness */
    jkaTevSet(stage, &env); /* M5B55 TEXUNIT */
}

/* --- M5B9 sub-rect viewport fix (m5-9-impl.md) --------------------
 * The tilt in jkaClipRows (clip.x = GL y row, clip.y = -(GL x row))
 * maps a GL window point (wx, wy) to framebuffer (fx = wy,
 * fy = JKA_SCREEN_W - wx). A GL viewport (x, y, w, h) therefore
 * lands at fb rect (y, JKA_SCREEN_W - x - w, h, w) — an axes swap
 * PLUS a reflection. The pre-M5B9 emission passed the pure swap
 * (y, x, h, w); full-screen rects (x=0, w=JKA_SCREEN_W) coincide
 * either way, so menus and the world view were always right and
 * only sub-rect viewports broke (the character preview: PVCLIP
 * measured its model rasterizing at fb y 288..341 against the
 * pane's true fb y -8..178).
 *
 * The corrected fb origin can be NEGATIVE (creation: -8, because
 * the 640x480-authored pane extends 8 px past the 400-wide
 * screen), and passing that negative origin to C3D_SetViewport
 * left the pane empty in the gate — the field does not take the
 * two's-complement value usefully. So the mapping is split in
 * two:
 *   - emitState sets the C3D viewport to the fb rect INTERSECTED
 *     with the framebuffer (all values in range, always valid),
 *     which also clips fragments to the visible part of the pane;
 *   - jkaClipRows folds the remaining offset into the clip rows:
 *     clip.x' = A*clip.x + B*clip.w, clip.y' = C*clip.y + D*clip.w
 *     with A = vh/iw, B = 2*(vy-ix)/iw - 1 + A,
 *          C = vw/ih, D = 2*(JKA_SCREEN_W-vx-iy)/ih - 1 - C,
 *     so GL NDC still maps onto the FULL fb rect, including its
 *     off-screen part (whose fragments the viewport then clips).
 * For a full-screen GL viewport the intersection is the whole
 * frame and A=C=1, B=D=0 — the fold is the identity and behaviour
 * is bit-identical to the pre-M5B9 layer. The scissor gets the
 * same reflection (it previously carried the same pure swap). */
/* JK M5B25 BOTTOMFIX: the reflection and clamp below hardcoded the TOP
 * screen's 400-wide framebuffer. The bottom target is 320 wide, so on
 * hardware the whole bottom panel landed 80 fb rows off (a 20% noise
 * strip of uncleared target memory) and mirrored (Nate's M5B24 photo:
 * the header at the bottom upside down, noise strip on the right).
 * While the bottom hook draws, the screen width is 320. */
static int jkaScrW(void) { return jkaBottomDrawing ? 320 : JKA_SCREEN_W; }

static void jkaFbRect(const GLint r[4], int *ix, int *iy, int *iw, int *ih)
{
    int fx0 = r[1];
    int fy0 = jkaScrW() - r[0] - r[2];
    int fx1 = fx0 + r[3];
    int fy1 = fy0 + r[2];
    int x0 = fx0 < 0 ? 0 : fx0, y0 = fy0 < 0 ? 0 : fy0;
    int x1 = fx1 > JKA_SCREEN_H ? JKA_SCREEN_H : fx1;
    int y1 = fy1 > jkaScrW() ? jkaScrW() : fy1;
    *ix = x0; *iy = y0;
    *iw = x1 - x0 > 0 ? x1 - x0 : 0;
    *ih = y1 - y0 > 0 ? y1 - y0 : 0;
}

/* --- state emission --------------------------------------------------- */
/* stOps: NULL for the state's front/default ops, else {fail,zfail,zpass}.
 * cullOverride: -1 for state cull, else a GPU_CULLMODE to force. */
/* JK M5B55 TEXUNIT
 *
 * citro3d enables a texture unit for as long as a texture has ever been
 * bound to it (C3D_Context.tex[unit] is never cleared; C3D_TexBind cannot
 * take NULL for units 1-2), and every C3D_TexBind marks the units dirty,
 * which makes the next draw clear the GPU texture cache. emitState used
 * to bind both units on every state change, so after the first
 * lightmapped (two-texture) draw of a frame every later draw kept unit 1
 * switched on and fetching a lightmap nobody sampled, and every draw
 * started from an empty texture cache.
 *
 * Now a unit is bound only when what it should hold changes: the texture
 * the draw samples (or nothing, when its TEV stage passes through), the
 * texture's GPU-visible fields, and jkaTexUploadGen, so any texture
 * upload still forces a re-bind and a cache clear exactly as before. An
 * unused unit is switched off. Unit 0 uses the public C3D_TexBind(0,
 * NULL); units 1+ clear C3D_Context.tex[unit] and mark it dirty through
 * the installed libcitro3d's own layout, which jkaUnitCtlInit checks at
 * start (C3D_TexBind must write the pointer and flag where expected);
 * if it doesn't match, the old bind-everything path stays.
 * The TEV stages are likewise re-sent only when they change. */
#define JKA_C3DCTX_FLAGS_OFS 0x20  /* offsetof(C3D_Context, flags), citro3d 1.7.x */
#define JKA_C3DCTX_TEX_OFS   0x118 /* offsetof(C3D_Context, tex) */
#define JKA_C3DIF_TEX(n)     (1u << (23 + (n)))
extern unsigned char __C3D_Context[];
static int jkaUnitCtlOK = 0;
static int jkaUnitCacheValid = 0;
typedef struct { const void *tex; const void *data; u32 param, fmt, dim, lod, border, gen; } JkaUnitSig;
static JkaUnitSig jkaUnitLast[JKA_MAX_UNITS];
static C3D_TexEnv jkaTevLast[6];
static int jkaTevValid[6];
static unsigned jkaUnitBinds, jkaUnitSkips, jkaUnitOffs;

static void jkaUnitCtlInit(void)
{
    static C3D_Tex probe;
    C3D_Tex **arr = (C3D_Tex **)(__C3D_Context + JKA_C3DCTX_TEX_OFS);
    u32 *flags = (u32 *)(__C3D_Context + JKA_C3DCTX_FLAGS_OFS);
    memset(&probe, 0, sizeof(probe));
    probe.param = GPU_TEXTURE_MODE(GPU_TEX_2D);
    *flags &= ~JKA_C3DIF_TEX(1);
    C3D_TexBind(1, &probe);
    jkaUnitCtlOK = (arr[1] == &probe) && (*flags & JKA_C3DIF_TEX(1)) != 0;
    arr[1] = NULL;               /* leave unit 1 empty either way */
    *flags |= JKA_C3DIF_TEX(1);
    C3D_TexBind(0, NULL);
    jkaUnitCacheValid = 0;
    jkaGL_Log("jkaGL M5B55 TEXUNIT: unit control %s (citro3d context layout %s)",
              jkaUnitCtlOK ? "on" : "OFF", jkaUnitCtlOK ? "matches" : "differs; binding every unit as before");
}

static void jkaUnitSet(int u, C3D_Tex *want)
{
    jkaKickNoteTex(want); /* M5B59 EARLYKICK: may be read by a queued draw */
    JkaUnitSig s;
    memset(&s, 0, sizeof(s));
    s.tex = want;
    if (want)
    {
        s.data = want->data; s.param = want->param; s.fmt = (u32)want->fmt;
        s.dim = want->dim; s.lod = want->lodParam; s.border = want->border;
    }
    s.gen = jkaTexUploadGen;
    if (jkaUnitCacheValid && memcmp(&s, &jkaUnitLast[u], sizeof(s)) == 0) { jkaUnitSkips++; return; }
    if (want) { C3D_TexBind(u, want); jkaUnitBinds++; }
    else if (u == 0) { C3D_TexBind(0, NULL); jkaUnitOffs++; }
    else
    {
        ((C3D_Tex **)(__C3D_Context + JKA_C3DCTX_TEX_OFS))[u] = NULL;
        *(u32 *)(__C3D_Context + JKA_C3DCTX_FLAGS_OFS) |= JKA_C3DIF_TEX(u);
        jkaUnitOffs++;
    }
    jkaUnitLast[u] = s;
}

static void jkaTevSet(int stage, C3D_TexEnv *env)
{
    if (jkaUnitCtlOK && jkaUnitCacheValid && jkaTevValid[stage] && memcmp(env, &jkaTevLast[stage], sizeof(*env)) == 0) return;
    C3D_SetTexEnv(stage, env);
    jkaTevLast[stage] = *env;
    jkaTevValid[stage] = 1;
}

static void emitState(const GLenum *stOps, int cullOverride)
{
    int u;
    /* viewport: the GL viewport's framebuffer rect, intersected
     * with the frame (see the M5B9 note above); jkaClipRows folds
     * the clip rows to match. */
    {
        int ix, iy, iw, ih;
        jkaFbRect(jkaState.viewport, &ix, &iy, &iw, &ih);
        C3D_SetViewport((u32)ix, (u32)iy, (u32)iw, (u32)ih);
    }
    if (jkaState.scissorTest)
    {
        int sx, sy, sw, sh;
        jkaFbRect(jkaState.scissor, &sx, &sy, &sw, &sh);
        if (sw > 0 && sh > 0)
            C3D_SetScissor(GPU_SCISSOR_NORMAL,
                           (u32)sx, (u32)sy, (u32)(sx + sw), (u32)(sy + sh));
        else
        {
            JKA_LOG_ONCE("jkaGL: scissor rect fully off-screen; scissor disabled for this state");
            C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
        }
    }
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
        if (!jkaUnitCtlOK) { if (tex) { C3D_TexBind(u, tex); jkaKickNoteTex(tex); } continue; }
        /* M5B55 TEXUNIT: the unit holds a texture only when this draw's
         * TEV stage samples it (tevStage's own "usable" rule). */
        jkaUnitSet(u, (tex && jkaState.tex2d[u]) ? tex : NULL);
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
            jkaTevSet(s, &env);
        }
    }
    jkaUnitCacheValid = jkaUnitCtlOK;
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
    /* M5B9 viewport fold (see the note at jkaFbRect): emitState
     * sets the C3D viewport to the GL viewport's framebuffer rect
     * intersected with the frame; fold the clip x/y rows so GL
     * NDC maps onto the FULL fb rect through that intersection.
     * Identity for full-screen viewports. Uses r[3] (the raw w
     * row) — rows[3] is not yet written at this point. */
    {
        const GLint *vp = jkaState.viewport;
        if (vp[2] > 0 && vp[3] > 0)
        {
            int ix, iy, iw, ih;
            jkaFbRect(vp, &ix, &iy, &iw, &ih);
            if (iw > 0 && ih > 0)
            {
                const float A = (float)vp[3] / (float)iw;
                const float B = 2.0f * (float)(vp[1] - ix) / (float)iw - 1.0f + A;
                const float C = (float)vp[2] / (float)ih;
                const float D = 2.0f * (float)(jkaScrW() - vp[0] - iy) / (float)ih - 1.0f - C;
                for (j = 0; j < 4; j++)
                {
                    rows[0][j] = A * rows[0][j] + B * r[3][j];
                    rows[1][j] = C * rows[1][j] + D * r[3][j];
                }
            }
        }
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
              count > 0 ? verts[0].col[0] / 255.0f : 0.0f,
              count > 0 ? verts[0].col[1] / 255.0f : 0.0f,
              count > 0 ? verts[0].col[2] / 255.0f : 0.0f,
              count > 0 ? verts[0].col[3] / 255.0f : 0.0f,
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
              count > 0 ? verts[0].col[0] / 255.0f : 0.0f,
              count > 0 ? verts[0].col[1] / 255.0f : 0.0f,
              count > 0 ? verts[0].col[2] / 255.0f : 0.0f,
              count > 0 ? verts[0].col[3] / 255.0f : 0.0f,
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

#ifdef JK_GATE_PREVIEWCLIP
/* --- M5B9 PVCLIP (gate twin only, NEVER defined in a ship build) ---
 * The character-preview investigation (hardware-verdict-m5-5.md §7b):
 * preview-class submits (sub-rect viewport) reach the layer with
 * verts > 0 yet the pane presents empty. For the first 24 preview
 * submits this logs, per submit: the GL state viewport + scissor,
 * the verts' RAW GL NDC bounds (the untilted MVP applied directly —
 * the engine-side truth), the TILTED NDC bounds (jkaClipRows — what
 * the GPU actually rasterizes), and the framebuffer rect the tilted
 * bounds land in under (a) emitState's current C3D viewport mapping
 * fbCur and (b) the reflection-corrected mapping fbFix derived in
 * m5-9-impl.md. The pane's true framebuffer rect for the creation
 * viewport (222,29,186,169) is fx in [29,198], fy in [-8,178]
 * (fy = 400 - wx over the pane's GL x range). If rawNDC is sane
 * and fbCur misses that rect while fbFix hits it, the viewport
 * mapping is convicted; if rawNDC itself is squashed, the fault is
 * engine-side. */
static int jkaPvClipLeft = 24;
static int jkaPvClipIdx = 0;

static void pvClipLogSubmit(const JkaVertex *verts, int count)
{
    GLfloat m[16];
    float rows[4][4];
    float gx0 = 1e30f, gy0 = 1e30f, gz0 = 1e30f, gx1 = -1e30f, gy1 = -1e30f, gz1 = -1e30f;
    float tx0 = 1e30f, ty0 = 1e30f, tx1 = -1e30f, ty1 = -1e30f;
    int i, any = 0;
    const int vx = jkaState.viewport[0], vy = jkaState.viewport[1];
    const int vw = jkaState.viewport[2], vh = jkaState.viewport[3];
    jkaMtxGetMVP(m);
    jkaClipRows(m, rows);
    for (i = 0; i < count; i++)
    {
        const float *p = verts[i].pos;
        float rx = m[0]*p[0] + m[4]*p[1] + m[8]*p[2]  + m[12];
        float ry = m[1]*p[0] + m[5]*p[1] + m[9]*p[2]  + m[13];
        float rz = m[2]*p[0] + m[6]*p[1] + m[10]*p[2] + m[14];
        float rw = m[3]*p[0] + m[7]*p[1] + m[11]*p[2] + m[15];
        float cx = rows[0][0]*p[0] + rows[0][1]*p[1] + rows[0][2]*p[2] + rows[0][3];
        float cy = rows[1][0]*p[0] + rows[1][1]*p[1] + rows[1][2]*p[2] + rows[1][3];
        if (rw <= 0.0f) continue;
        rx /= rw; ry /= rw; rz /= rw;
        cx /= rw; cy /= rw;
        if (rx < gx0) gx0 = rx; if (rx > gx1) gx1 = rx;
        if (ry < gy0) gy0 = ry; if (ry > gy1) gy1 = ry;
        if (rz < gz0) gz0 = rz; if (rz > gz1) gz1 = rz;
        if (cx < tx0) tx0 = cx; if (cx > tx1) tx1 = cx;
        if (cy < ty0) ty0 = cy; if (cy > ty1) ty1 = cy;
        any = 1;
    }
    if (!any) { gx0 = gy0 = gz0 = gx1 = gy1 = gz1 = tx0 = ty0 = tx1 = ty1 = 0.0f; }
    /* fb rect under a C3D viewport (cvx,cvy,cvw,cvh):
     * fx = cvx + (tx+1)/2*cvw, fy = cvy + (ty+1)/2*cvh.
     * fbFold: the rows jkaClipRows NOW returns include the M5B9
     * fold, so tx/ty above are already folded; fbFold maps them
     * through the intersected viewport emitState will set — the
     * rect the GPU should actually paint. */
    {
        int ix, iy, iw, ih;
        jkaFbRect(jkaState.viewport, &ix, &iy, &iw, &ih);
        jkaGL_Log("jkaGL PVCLIPF #%d fbIsect=(%d,%d %dx%d) fbFold=(%.0f,%.0f)-(%.0f,%.0f)",
                  jkaPvClipIdx, ix, iy, iw, ih,
                  ix + (tx0 + 1.0f) * 0.5f * iw, iy + (ty0 + 1.0f) * 0.5f * ih,
                  ix + (tx1 + 1.0f) * 0.5f * iw, iy + (ty1 + 1.0f) * 0.5f * ih);
    }
    jkaGL_Log("jkaGL PVCLIP #%d vp=%d,%d %dx%d scis=%d,%d,%d %dx%d rawNDC x=[%.3f,%.3f] y=[%.3f,%.3f] z=[%.3f,%.3f] tiltNDC x=[%.3f,%.3f] y=[%.3f,%.3f] fbCur=(%.0f,%.0f)-(%.0f,%.0f) fbFix=(%.0f,%.0f)-(%.0f,%.0f)",
              jkaPvClipIdx, vx, vy, vw, vh,
              (int)jkaState.scissorTest,
              jkaState.scissor[0], jkaState.scissor[1], jkaState.scissor[2], jkaState.scissor[3],
              gx0, gx1, gy0, gy1, gz0, gz1, tx0, tx1, ty0, ty1,
              vy + (tx0 + 1.0f) * 0.5f * vh, vx + (ty0 + 1.0f) * 0.5f * vw,
              vy + (tx1 + 1.0f) * 0.5f * vh, vx + (ty1 + 1.0f) * 0.5f * vw,
              vy + (tx0 + 1.0f) * 0.5f * vh, (400 - vx - vw) + (ty0 + 1.0f) * 0.5f * vw,
              vy + (tx1 + 1.0f) * 0.5f * vh, (400 - vx - vw) + (ty1 + 1.0f) * 0.5f * vw);
    jkaPvClipIdx++;
    if (--jkaPvClipLeft <= 0)
        jkaGL_Log("jkaGL PVCLIP DONE submits=%d", jkaPvClipIdx);
}
#endif /* JK_GATE_PREVIEWCLIP */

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

/* JK M5B63 WORLDCACHE: one linear block holding world faces' vertices
 * exactly as this layer fetched them the first time each face drew
 * (gl_draw.c capture). Later frames draw those faces straight from it:
 * no tess fill, no colour/texcoord pass, no fetch. Allocated once, kept
 * for the session; its contents are reset with each world load. At most
 * 65536 vertices, so u16 indices reach all of it from one base. */
static JkaVertex *jkaWcArena = NULL;
static int jkaWcArenaVerts = 0;
JkaVertex *jkaGLWcArena(int wantVerts, int *gotVerts)
{
    if (!jkaWcArena && wantVerts > 0)
    {
        if (wantVerts > 65536) wantVerts = 65536;
        jkaWcArena = (JkaVertex *)linearAlloc((size_t)wantVerts * sizeof(JkaVertex));
        if (jkaWcArena) jkaWcArenaVerts = wantVerts;
        jkaGL_Log("jkaGL M5B63 WORLDCACHE block %s: %d vertices (%u KB), linear free=%u",
                  jkaWcArena ? "allocated" : "NOT allocated", wantVerts,
                  (unsigned)((size_t)wantVerts * sizeof(JkaVertex) >> 10), (unsigned)linearSpaceFree());
    }
    if (gotVerts) *gotVerts = jkaWcArenaVerts;
    return jkaWcArena;
}
void *jkaGLWcArenaGet(int wantVerts, int *gotVerts) { return jkaGLWcArena(wantVerts, gotVerts); }
int jkaPtrInWcArena(const void *p)
{
    return jkaWcArena && (const JkaVertex *)p >= jkaWcArena && (const JkaVertex *)p < jkaWcArena + jkaWcArenaVerts;
}
static int ptrInRingI(const unsigned short *p)
{
    return jkaIBuf && p >= jkaIBuf && p < jkaIBuf + JKA_IBUF_INDICES;
}

static void ringFlush(const char *why)
{
    JKWitnessStamp(JK_WP_REWIND); /* M5B12 witness wp 9 */
    jkaRingFlushes++;
    JKWitnessStamp(JK_WP_FENCE_IN); /* M5B12 witness wp 10 */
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
        /* JK M5B49 NOPRESENT: citro3d's C3D_FrameEnd copies every
         * target marked "used" to its screen and swaps the screen's
         * buffers. Before M5B49 a mid-frame wrap therefore SHOWED the
         * half-drawn frame (world without the models drawn after it),
         * then the full frame on Present: models and late effects
         * flashed in and out, worst in cutscenes (m5b48: ~1.4 wraps a
         * frame). Clearing "used" makes this FrameEnd a pure GPU
         * submit with no transfer and no swap. FrameBegin without
         * SYNCDRAW still waits for the command queue to finish
         * (C3Di_WaitAndClearQueue), which is the fence the ring needs,
         * and no longer waits for a VBlank (up to 16.7 ms a wrap). */
        /* M5B49 review: remember which targets already hold this frame's
         * drawing and which one is bound (the bottom UI hook draws on the
         * bottom target inside Present). Both keep their content (no
         * clear on restart); after the fence the bound target is bound
         * again and both get their "used" mark back, so the real
         * Present still sends each finished screen. Before this, a wrap
         * inside the bottom hook moved the rest of the bottom draws onto
         * the top target. */
        bool topUsed = jkaTarget->used;
        bool botUsed = jkaBottomTarget ? jkaBottomTarget->used : false;
        C3D_RenderTarget *bound = (jkaBottomDrawing && jkaBottomTarget) ? jkaBottomTarget : jkaTarget;
        jkaTarget->used = false;
        if (jkaBottomTarget) jkaBottomTarget->used = false;
        jkaFrameEnd(); /* M5B59 EARLYKICK */
        jkaGxQueueAdds = 0;     /* M5B53: FrameBegin waits for and clears the queue */
        jkaDrawnSinceSplit = 0;
        if (!jkaWFrameBegin(0))
            JKA_LOG_ONCE("jkaGL: ring flush: C3D_FrameBegin returned FALSE after FrameEnd (frame-state desync shape, class 13); continuing on citro3d's open frame");
        jkaKickReset(); /* M5B59: the begin waited for the GPU; kicks restart in this frame */
        C3D_FrameDrawOn(bound);
        jkaTarget->used = topUsed || bound == jkaTarget;
        if (jkaBottomTarget) jkaBottomTarget->used = botUsed || bound == jkaBottomTarget;
        /* FrameDrawOn reset the viewport to the whole target; put back
         * the one the in-flight draw was emitted with (a draw chunked
         * through the ring continues after this fence). */
        if (jkaEmittedValid)
        {
            int ix, iy, iw, ih;
            jkaFbRect(jkaEmitted.viewport, &ix, &iy, &iw, &ih);
            C3D_SetViewport((u32)ix, (u32)iy, (u32)iw, (u32)ih);
        }
        jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0;
        if (jkaRingFlushes <= 8 || (jkaRingFlushes & 255) == 0)
            jkaGL_Log("jkaGL RING FLUSH #%u (%s): GPU submit + queue fence, no screen transfer (M5B49 NOPRESENT)",
                      jkaRingFlushes, why);
    } else {
        /* No frame open (a fetch reserved ring space outside one):
         * a bare FrameSync fences the last submitted frame before
         * the caller's writes can be read by any future draw. */
        if (jkaTarget) jkaWFrameSync();
        jkaGL_Log("jkaGL RING FLUSH #%u (%s, outside a frame): bare FrameSync fence (M5B4)",
                  jkaRingFlushes, why);
    }
    JKWitnessStamp(JK_WP_FENCE_OUT); /* M5B12 witness wp 11 */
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
    if (ptrInRingV(verts) || jkaPtrInWcArena(verts)) return verts;	/* M5B63: the world cache is already GPU memory */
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

/* M5B12 (THE WITNESS): the ring's current state for the
 * sampler thread — plain loads of the cursors, no locking
 * (the sampler tolerates a mid-submit read; the values are
 * witnesses, not synchronization). */
void jkaGLDebugWitnessRing(unsigned *stagedBytes, unsigned *ringOffBytes,
                           unsigned *gxqNum, unsigned *gxqMax, unsigned *flushes)
{
    if (stagedBytes) *stagedBytes = jkaVCursor * (unsigned)sizeof(JkaVertex) + jkaICursor * 2u;
    if (ringOffBytes) *ringOffBytes = jkaVCursor * (unsigned)sizeof(JkaVertex);
    if (gxqNum) *gxqNum = jkaVCursor;
    if (gxqMax) *gxqMax = JKA_VBUF_VERTS;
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
    jkaBackend_EnsureFrame(); /* M5B54 LATEBEGIN: ring space is reused only after the GPU wait */
    if (!jkaVBuf || vertCount < 0 || vertCount > JKA_VBUF_VERTS) return NULL;
    return ringVerts(vertCount);
}

unsigned short *jkaBackend_DirectIndices(int indexCount)
{
    jkaBackend_EnsureFrame(); /* M5B54 LATEBEGIN: ring space is reused only after the GPU wait */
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
    stateChkAfterEmit(); /* M5B14 D3: log-only, reads the state emitState just handed to citro3d */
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
#ifdef JKA_TEST_MIDCLEAR
static void jkaTestMidClear(void)
    /* M5B53 test build only: depth clears right after a draw, enough
     * of them to drive the CLEARORDER split and the GX queue guard. */
{
    {
        static int inTest = 0;
        if (!inTest)
        {
            int k;
            inTest = 1;
            static unsigned calls = 0;
            if (++calls <= 3) jkaGL_Log("jkaGL MIDCLEAR test: 13 depth clears after submit (inFrame=%d drawn=%d queueAdds=%d)", jkaInFrame, jkaDrawnSinceSplit, jkaGxQueueAdds);
            for (k = 0; k < 13; k++) jkaBackend_Clear(GL_DEPTH_BUFFER_BIT);
            inTest = 0;
        }
    }
}
#define JKA_TEST_MIDCLEAR_HOOK() jkaTestMidClear()
#else
#define JKA_TEST_MIDCLEAR_HOOK() ((void)0)
#endif

static void jkaSubmitInternalBody(const JkaVertex *verts, int count,
                              const unsigned short *indices, int indexCount)
{
    int stateChanged, split;
    const int censusVerts = indices ? indexCount : count;
    jkaBackend_EnsureFrame(); /* M5B54 LATEBEGIN */
    if (!jkaInFrame || !verts || censusVerts <= 0) return;
    JKWitnessStamp(JK_WP_SUBMIT); /* M5B12 witness wp 7: the layer's single submit choke point */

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
    if (!jkaBottomDrawing &&
        (jkaState.viewport[0] != 0 || jkaState.viewport[1] != 0 ||
         jkaState.viewport[2] < 400 || jkaState.viewport[3] < 240))
    {
        jkaPreviewSubmits++;
        jkaPreviewVerts += (unsigned int)censusVerts;
        jkaPreviewSeenFlag = 1; /* M5B14 Lane D: CREATION discriminator */
#ifdef JK_GATE_PREVIEWCLIP
        if (jkaPvClipLeft > 0) pvClipLogSubmit(verts, count); /* M5B9 gate twin only */
        {
            static int pvStateScene = -1;
            if (pvStateScene != (int)jkaFrames) {
                pvStateScene = (int)jkaFrames;
                jkaGL_Log("jkaGL PVSTATE depthTest=%d depthMask=%d depthFunc=%x cull=%d cullMode=%x blend=%d",
                          (int)jkaState.depthTest, (int)jkaState.depthMask,
                          (unsigned)jkaState.depthFunc, (int)jkaState.cullFace,
                          (unsigned)jkaState.cullMode, (int)jkaState.blend);
            }
        }
#ifdef JK_GATE_PVDEPTH
        if (!jkaProbeDepthKill) {
            jkaProbeDepthKill = 1; /* M5B9 twin3: depth-kill for preview submits */
            jkaGL_Log("jkaGL PVDEPTH armed (preview submit: depth test killed)");
        }
#endif
#endif
        if (jkaPreviewSubmits <= 8 || (jkaPreviewSubmits % 500) == 0)
            jkaGL_Log("jkaGL M5B19 PREVIEWDRAW #%u vp=%d,%d %dx%d class=%d verts=%d",
                      jkaPreviewSubmits,
                      jkaState.viewport[0], jkaState.viewport[1],
                      jkaState.viewport[2], jkaState.viewport[3],
                      jkaGlSubmitClass, censusVerts);
    }

#if defined(JK_GATE_PREVIEWCLIP) && defined(JK_GATE_PVDEPTH)
    else if (jkaProbeDepthKill) {
        jkaProbeDepthKill = 0; /* non-preview submit: restore depth test */
        jkaGL_Log("jkaGL PVDEPTH disarmed (non-preview submit)");
    }
#endif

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

    /* M5B4 ring: place this submit's arrays in the staging rings
     * ONCE, before any draw pass — the two-sided-stencil split
     * below draws the same arrays twice, and both passes must read
     * the one placement (the pre-M5B4 code re-copied them into the
     * single buffers per pass, racing the GPU's fetch of the first
     * pass). After this point `verts`/`indices` are ring-resident
     * unless oversize, which the draw functions chunk under fence.
     * M5B49: placed BEFORE the state-change test, because a ring
     * wrap here restarts the GPU frame and rebinds the target (its
     * viewport resets); jkaEmittedValid is then false and this
     * submit re-emits its full state instead of drawing with the
     * reset viewport. */
    verts = placeVerts(verts, count);
    if (indices) indices = placeIndices(indices, indexCount);
    jkaDrawnSinceSplit = 1; /* M5B53 CLEARORDER */

    /* JK M5B52 CMDBUF: submit the command list early when this submit
     * might not fit in what's left of it (see JKA_CMDBUF_BYTES). The
     * flush is the same NOPRESENT GPU submit + fence a ring wrap uses:
     * nothing reaches the screen, targets and viewport are restored,
     * and this submit re-emits its full state. */
    if (jkaInFrame)
    {
        u32 *cbAddr = NULL, cbSize = 0, cbOff = 0;
        GPUCMD_GetBuffer(&cbAddr, &cbSize, &cbOff);
        if (cbAddr && cbSize >= cbOff && cbSize - cbOff < JKA_CMDBUF_RESERVE_WORDS)
        {
            jkaCmdFlushes++;
            if (jkaCmdFlushes <= 8 || (jkaCmdFlushes & 255) == 0)
                jkaGL_Log("jkaGL M5B52 CMDBUF flush #%u: command list %u/%u words used, submitted early",
                          jkaCmdFlushes, (unsigned)cbOff, (unsigned)cbSize);
            ringFlush("command list nearly full");
        }
    }

    stateChanged = !jkaEmittedValid || memcmp(&jkaState, &jkaEmitted, sizeof(JkaState)) != 0
        || jkaTexDebugBoundName(0) != jkaEmittedTex[0]
        || jkaTexDebugBoundName(1) != jkaEmittedTex[1]
        || jkaTexUploadGen != jkaEmittedUploadGen; /* M5B55 TEXUNIT: a texture write since the last emit re-binds (cache clear) */
    if (jkaProbeEmitAll) stateChanged = 1; /* M4-4 arm C: no diffing while armed */
    split = jkaState.stencilTest && jkaState.stencilSeparate &&
            (jkaState.stFail != jkaState.stFailB || jkaState.stZFail != jkaState.stZFailB ||
             jkaState.stZPass != jkaState.stZPassB);

    uploadMvp();

    if (!split)
    {
        if (stateChanged) { jkaSubmitEmitTimed(NULL, -1); jkaEmitted = jkaState; jkaEmittedValid = GL_TRUE; jkaEmittedUploadGen = jkaTexUploadGen; }
        if (indices) jkaSubmitDrawIndexedTimed(verts, count, indices, indexCount);
        else         jkaSubmitDrawTimed(verts, count);
        JKA_TEST_MIDCLEAR_HOOK();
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
    jkaEmittedValid = GL_FALSE; jkaUnitCacheValid = 0; /* overrides were emitted; force re-emit next draw */
}

/* M5B59 EARLYKICK: every submit may hand the frame so far to the GPU */
static void jkaSubmitInternal(const JkaVertex *verts, int count,
                              const unsigned short *indices, int indexCount)
{
    jkaSubmitInternalBody(verts, count, indices, indexCount);
    jkaKickMaybe();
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
int jkaBackend_TexMaybeInFlight(const void *c3dTex) { (void)c3dTex; return 0; } /* M5B59 */
void jkaBackend_KickSync(void) { }
void jkaGLSetEarlyKick(int on) { (void)on; }

static int jkaInFrameHost = 0;
static unsigned jkaFramesHost = 0;

int jkaBackend_Init(void) { return 1; }
void jkaBackend_Shutdown(void) { }
void jkaBackend_BeginFrame(void) { jkaInFrameHost = 1; jkaEmittedValid = GL_FALSE; }
void jkaBackend_EnsureFrame(void) { }
void jkaGLDebugSetFrameBeginAsync(int on) { (void)on; }
int jkaGLDebugFrameBeginAsync(unsigned *misses) { if (misses) *misses = 0; return 0; }
void jkaGLDebugGpuTimes(float *d, float *pr) { if (d) *d = 0.0f; if (pr) *pr = 0.0f; }
void jkaGLDebugSetStateChk(int on) { (void)on; }
void jkaBackend_Present(int eye) { (void)eye; jkaInFrameHost = 0; jkaFramesHost++; }
int jkaBackend_InFrame(void) { return jkaInFrameHost; }
unsigned jkaBackend_FrameCount(void) { return jkaFramesHost; }
int jkaGL_BottomTargetReady(void) { return 0; } /* host check build: no target */
int jkaGL_PumpBottomOnly(void) { return 0; } /* host check build */
void jkaBackend_Finish(void) { }
void jkaBackend_Clear(GLbitfield mask) { (void)mask; }
void jkaBackend_Submit(const JkaVertex *verts, int count) { (void)verts; (void)count; }
void jkaBackend_SubmitIndexed(const JkaVertex *verts, int vertCount, const unsigned short *indices, int indexCount) { (void)verts; (void)vertCount; (void)indices; (void)indexCount; }
JkaVertex *jkaBackend_DirectVerts(int vertCount) { (void)vertCount; return NULL; }
unsigned short *jkaBackend_DirectIndices(int indexCount) { (void)indexCount; return NULL; }
void jkaGLDebugRingStats(unsigned *vHigh, unsigned *iHigh, unsigned *flushes)
{ if (vHigh) *vHigh = 0; if (iHigh) *iHigh = 0; if (flushes) *flushes = 0; }
void jkaGLDebugWitnessRing(unsigned *stagedBytes, unsigned *ringOffBytes,
                           unsigned *gxqNum, unsigned *gxqMax, unsigned *flushes)
{ if (stagedBytes) *stagedBytes = 0; if (ringOffBytes) *ringOffBytes = 0;
  if (gxqNum) *gxqNum = 0; if (gxqMax) *gxqMax = 0; if (flushes) *flushes = 0; }
void jkaGLDebugArmClipLog(void) { }
void jkaGLDebugArmStateLog(void) { }
void jkaGLDebugArmCensus(int submits) { (void)submits; }
void jkaGLDebugArmCensus2(int submits) { (void)submits; }
void jkaGLDebugSetDepthKill(int on) { (void)on; }
void jkaGLDebugSetEmitAll(int on) { (void)on; }
void jkaGLDebugSetIsolateSubmit(int idx) { (void)idx; }
void jkaGLDebugArmFloorLog(void) { }

#endif /* JKA_HAVE_C3D */
