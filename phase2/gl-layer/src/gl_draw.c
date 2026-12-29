/*
 * gl_draw.c — submission paths (§2.2 immediate mode, §2.3 client arrays).
 *
 * AMENDED PRIORITY (M0 audit §2a/§2c): under our capability story
 * GL_EXT_compiled_vertex_array is not advertised, so the renderer's
 * LockArrays pointers stay NULL, R_DrawElements auto-resolves to the
 * strip path, and tessellation reaches us as Begin + per-index
 * jkaGLArrayElement + End. Immediate mode + ArrayElement is therefore
 * the HOT PATH, and this file is written for it: the accumulator is a
 * single growable buffer, ArrayElement snapshots straight from the
 * client arrays with no allocation and no logging on the fast path.
 *
 * Build 13 AMENDMENT (m3-ghoul2-flush-audit.md §5): the layer now DOES
 * advertise GL_EXT_compiled_vertex_array, so tessellation reaches us
 * as one jkaGLDrawElements per stage and the fetch loop below is the
 * hot path. Build 14 (m3-flush2-lane-b.md): that loop was convicted
 * of ≈90 ms/frame on hardware — fetchVertex dispatches 9 non-inlined
 * fetchComp calls per index — so DrawElements/DrawArrays gained a
 * direct-copy fast path for the layout the renderer actually uses
 * (see fetchFastLayout), with the generic path retained as fallback,
 * plus a fetch tick accumulator exported via jkaGLDebugGetSubmitStats.
 *
 * All paths converge on one triangle-list submission
 * (jkaBackend_Submit) in the layer's single interleaved format.
 * QUADS are explicitly converted to two triangles everywhere
 * (quicksprite flush is a live QUADS path, audit §3 F3). LINES /
 * POINTS / POLYGON are dropped with a log line, never reinterpreted.
 */
#include "jka_gl_internal.h"

#ifdef __3DS__
#include <3ds.h> /* svcGetSystemTick for the fetch accumulator */
#define JKA_FETCH_TICK() ((unsigned long long)svcGetSystemTick())
#else
#define JKA_FETCH_TICK() (0ULL)
#endif

/* Build 14 fetch instrumentation (m3-flush2-lane-b.md §3): ticks and
 * vertex counts for the DrawElements/DrawArrays fetch loops (index
 * decode included), split generic vs fast path. Read/reset through
 * jkaGLDebugGetSubmitStats / jkaGLDebugResetSubmitStats (gl_core.c).
 * On host builds the tick source is 0, so the counters stay 0 — same
 * pattern as the submit accumulators. */
volatile unsigned long long jkaGlFetchTicks = 0;
volatile unsigned int jkaGlDenseDraws = 0; /* M5B57 DENSEFETCH draws */
volatile unsigned int jkaGlFetchVerts = 0;
volatile unsigned int jkaGlFetchFastVerts = 0;
/* Night-shift perf (candidate 1): unique vertices actually fetched.
 * On the indexed path this counts each batch vertex once; on every
 * other path it counts the per-index/per-vertex fetches (no dedup
 * happens there), so the counter pair fetchVerts/fetchUniqueVerts
 * prices the dedup directly in the FRAMET line. */
volatile unsigned int jkaGlFetchUniqueVerts = 0;

/* Night-shift perf A/B switch (candidates 1+3), same debug-setter
 * discipline as jkaTcSwap: non-zero enables the indexed
 * unique-vertex path + direct-to-VBuf fetch. DEFAULT ON: the host
 * equivalence check (phase2/scratch/perf-candidate/hostcheck.c,
 * results in phase2/night-shift-perf-impl.md) shows the indexed
 * path's expanded vertex stream is bit-identical to the original
 * per-index path across the real tess layouts and the fallback
 * deviations. Set to 0 for the Build 14 behaviour. */
static int jkaIndexedOpt = 1;
void jkaGLDebugSetIndexedOpt(int on) { jkaIndexedOpt = on ? 1 : 0; }
int  jkaGLDebugIndexedOpt(void) { return jkaIndexedOpt; }

/* GL spec type constants not carried by jka_gl.h (values are the
 * published GL constants; used only for client-array type decoding). */
#define JKA_GL_BYTE    0x1400
#define JKA_GL_SHORT   0x1402
#define JKA_GL_INT     0x1404
#define JKA_GL_DOUBLE  0x140A

/* ------------------------------------------------------------------ */
/* Current attributes + immediate accumulator                          */
/* ------------------------------------------------------------------ */
static GLfloat jkaCurColor[4] = { 1, 1, 1, 1 };
/* JK M5B57 BYTECOLOR: vertex colours travel as bytes. A float colour is
 * clamped to [0,1] (as GL clamps it before rasterising) and rounded to
 * the nearest 1/255; byte array colours are copied as they are. The
 * current colour is kept in both forms. */
static unsigned char jkaCurColorB[4] = { 255, 255, 255, 255 };
static inline unsigned char jkaColF2B(float f)
{
    if (!(f > 0.0f)) return 0;
    if (f >= 1.0f) return 255;
    return (unsigned char)(f * 255.0f + 0.5f);
}
static void jkaCurColorSync(void)
{
    int i; for (i = 0; i < 4; i++) jkaCurColorB[i] = jkaColF2B(jkaCurColor[i]);
}
static GLfloat jkaCurTC[JKA_MAX_UNITS][2] = { {0,0}, {0,0} };

/* Build 12 red-smear ladder phase P-D (instrumentation only): when
 * set, the two texcoord sets of every vertex are exchanged after
 * fetch, so the diffuse unit samples with the lightmap set and vice
 * versa. If the stock image is already effectively cross-fed, P-D
 * will look CORRECT — that inversion is the discriminator. */
static int jkaTcSwap = 0;
void jkaGLDebugSetTcSwap(int swap) { jkaTcSwap = swap ? 1 : 0; }
int  jkaGLDebugTcSwap(void) { return jkaTcSwap; }
static void tcMaybeSwap(JkaVertex *v)
{
    float s;
    if (!jkaTcSwap) return;
    s = v->tc[0][0]; v->tc[0][0] = v->tc[1][0]; v->tc[1][0] = s;
    s = v->tc[0][1]; v->tc[0][1] = v->tc[1][1]; v->tc[1][1] = s;
}

static JkaVertex *jkaAcc = NULL;
static int        jkaAccCount, jkaAccCap;
static GLboolean  jkaInBegin = GL_FALSE;
static GLenum     jkaPrimMode = GL_TRIANGLES;

static int accReserve(int extra)
{
    if (jkaAccCount + extra <= jkaAccCap) return 1;
    {
        int newCap = jkaAccCap ? jkaAccCap : 8192;
        JkaVertex *nb;
        while (newCap < jkaAccCount + extra) newCap *= 2;
        nb = (JkaVertex*)realloc(jkaAcc, (size_t)newCap * sizeof(JkaVertex));
        if (!nb) { jkaSetError(GL_OUT_OF_MEMORY); jkaGL_Log("jkaGL: immediate accumulator realloc to %d verts failed", newCap); return 0; }
        jkaAcc = nb; jkaAccCap = newCap;
        return 1;
    }
}

static void accPush(const JkaVertex *v)
{
    if (!accReserve(1)) return;
    jkaAcc[jkaAccCount++] = *v;
}

/* ------------------------------------------------------------------ */
/* Client-array element fetch                                          */
/* ------------------------------------------------------------------ */
static int typeSize(GLenum type)
{
    switch (type)
    {
    case GL_UNSIGNED_BYTE: case JKA_GL_BYTE: return 1;
    case GL_UNSIGNED_SHORT: case JKA_GL_SHORT: return 2;
    case GL_UNSIGNED_INT: case JKA_GL_INT: case GL_FLOAT: return 4;
    case JKA_GL_DOUBLE: return 8;
    default: return 0;
    }
}

/* Read component `comp` of element `idx` as a float. If normalize is
 * set, integer types are scaled to [0,1] (GL colour-array rule);
 * otherwise the raw numeric value is used (vertex / texcoord rule). */
static float fetchComp(const JkaArrayPtr *ap, GLint idx, int comp, int normalize)
{
    const unsigned char *base = (const unsigned char*)ap->ptr;
    int ts = typeSize(ap->type);
    GLsizei stride;
    const unsigned char *p;
    if (!base || ts == 0) return 0.0f;
    stride = ap->stride ? ap->stride : (GLsizei)(ap->size * ts);
    p = base + (size_t)idx * stride + comp * ts;
    switch (ap->type)
    {
    case GL_FLOAT: { float v; memcpy(&v, p, 4); return v; }
    case JKA_GL_DOUBLE: { double v; memcpy(&v, p, 8); return (float)v; }
    case GL_UNSIGNED_BYTE: { unsigned v = *p; return normalize ? v / 255.0f : (float)v; }
    case JKA_GL_BYTE: { int v = *(const signed char*)p; return normalize ? (v < 0 ? 0.0f : v / 127.0f) : (float)v; }
    case GL_UNSIGNED_SHORT: { unsigned short v; memcpy(&v, p, 2); return normalize ? v / 65535.0f : (float)v; }
    case JKA_GL_SHORT: { short v; memcpy(&v, p, 2); return normalize ? (v < 0 ? 0.0f : v / 32767.0f) : (float)v; }
    case GL_UNSIGNED_INT: { unsigned int v; memcpy(&v, p, 4); return normalize ? (float)(v / 4294967295.0) : (float)v; }
    case JKA_GL_INT: { int v; memcpy(&v, p, 4); return (float)v; }
    default: return 0.0f;
    }
}

/* Snapshot element `idx` of the current client arrays into `out`.
 * Missing arrays fall back to the current attribute values, per GL. */
static void fetchVertex(GLint idx, JkaVertex *out)
{
    int u;
    if (jkaState.vertexArray && jkaState.vptr.ptr)
    {
        out->pos[0] = fetchComp(&jkaState.vptr, idx, 0, 0);
        out->pos[1] = jkaState.vptr.size >= 2 ? fetchComp(&jkaState.vptr, idx, 1, 0) : 0.0f;
        out->pos[2] = jkaState.vptr.size >= 3 ? fetchComp(&jkaState.vptr, idx, 2, 0) : 0.0f;
    } else { out->pos[0] = out->pos[1] = out->pos[2] = 0.0f; }

    if (jkaState.colorArray && jkaState.cptr.ptr)
    {
        out->col[0] = jkaColF2B(fetchComp(&jkaState.cptr, idx, 0, 1));
        out->col[1] = jkaColF2B(jkaState.cptr.size >= 2 ? fetchComp(&jkaState.cptr, idx, 1, 1) : 0.0f);
        out->col[2] = jkaColF2B(jkaState.cptr.size >= 3 ? fetchComp(&jkaState.cptr, idx, 2, 1) : 0.0f);
        out->col[3] = jkaColF2B(jkaState.cptr.size >= 4 ? fetchComp(&jkaState.cptr, idx, 3, 1) : 1.0f);
    } else {
        memcpy(out->col, jkaCurColorB, 4);
    }

    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        if (jkaState.texCoordArray[u] && jkaState.tptr[u].ptr)
        {
            out->tc[u][0] = fetchComp(&jkaState.tptr[u], idx, 0, 0);
            out->tc[u][1] = jkaState.tptr[u].size >= 2 ? fetchComp(&jkaState.tptr[u], idx, 1, 0) : 0.0f;
        } else {
            out->tc[u][0] = jkaCurTC[u][0];
            out->tc[u][1] = jkaCurTC[u][1];
        }
    }
    tcMaybeSwap(out);
}

/* ------------------------------------------------------------------ */
/* Fast fetch (Build 14, m3-flush2-lane-b.md §4)                       */
/*                                                                     */
/* The generic fetchVertex above dispatches up to 11 fetchComp calls */
/* per vertex (verified non-inlined in the Build 13 ELF: 9 real      */
/* calls for the Ghoul2 layout, each re-deriving type size, stride   */
/* and component address, with a VFP divide per colour component).   */
/* On hardware that path costs ~3.8 µs per submitted index.          */
/*                                                                     */
/* The renderer (RB_StageIteratorGeneric) only ever points the       */
/* layer at ONE layout for tess batches, verified against            */
/* tr_shade.cpp + the tess struct in tr_local.h:                     */
/*   positions: VertexPointer(3, GL_FLOAT, 16, tess.xyz)             */
/*              — vec4_t array, components at idx*16 + 0/4/8         */
/*   colours:   ColorPointer(4, GL_UNSIGNED_BYTE, 0, svars.colors)  */
/*              — color4ub_t array, tight stride 4                   */
/*   texcoords: TexCoordPointer(2, GL_FLOAT, 0, svars.texcoords[b]) */
/*              — vec2_t array, tight stride 8, per unit             */
/* When every enabled array matches that shape exactly, components   */
/* are copied directly (colour normalisation via a table built with  */
/* the identical i/255.0f division, so results are bit-identical to  */
/* the generic path). Any other layout — different type, size or     */
/* stride, on any enabled array — falls back to fetchVertex for the  */
/* whole draw call. Disabled arrays keep the generic semantics       */
/* (current colour / current texcoord), as in fetchVertex.           */
/* ------------------------------------------------------------------ */
static float jkaUbyteNorm[256];
static int   jkaUbyteNormInit = 0;

typedef struct
{
    const unsigned char *posBase;              /* float x3, stride 16 */
    const unsigned char *colBase;              /* ubyte x4, stride 4; NULL = current colour */
    const unsigned char *tcBase[JKA_MAX_UNITS];/* float x2, stride 8; NULL = current texcoord */
} JkaFastLayout;

static int fetchFastLayout(JkaFastLayout *fl)
{
    int u;
    if (!jkaUbyteNormInit)
    {
        int i;
        for (i = 0; i < 256; i++) jkaUbyteNorm[i] = (float)i / 255.0f;
        jkaUbyteNormInit = 1;
    }
    if (!jkaState.vertexArray || !jkaState.vptr.ptr) return 0;
    if (jkaState.vptr.type != GL_FLOAT || jkaState.vptr.size != 3 ||
        jkaState.vptr.stride != 16) return 0;
    fl->posBase = (const unsigned char*)jkaState.vptr.ptr;

    if (jkaState.colorArray && jkaState.cptr.ptr)
    {
        if (jkaState.cptr.type != GL_UNSIGNED_BYTE || jkaState.cptr.size != 4 ||
            (jkaState.cptr.stride != 0 && jkaState.cptr.stride != 4)) return 0;
        fl->colBase = (const unsigned char*)jkaState.cptr.ptr;
    } else fl->colBase = NULL;

    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        if (jkaState.texCoordArray[u] && jkaState.tptr[u].ptr)
        {
            if (jkaState.tptr[u].type != GL_FLOAT || jkaState.tptr[u].size != 2 ||
                (jkaState.tptr[u].stride != 0 && jkaState.tptr[u].stride != 8)) return 0;
            fl->tcBase[u] = (const unsigned char*)jkaState.tptr[u].ptr;
        } else fl->tcBase[u] = NULL;
    }
    return 1;
}

/* Night-shift perf (candidate 3): the Build 14 ELF showed
 * fetchVertexFast as a real bl-called function per index
 * (night-shift-perf-plan.md candidate 3, point 1). Force it inline
 * into the fetch loops, and add a single-unit specialization:
 * Ghoul2 batches never enable the unit-1 texcoord array, so the
 * two-unit loop's second iteration is pure overhead there. Both
 * variants produce bit-identical output to the loop above them in
 * history (the 1U variant is exactly the loop with u==1 resolved
 * to the current-texcoord branch, which is what tcBase[1]==NULL
 * selects); the host equivalence check covers both. */
#define JKA_FORCE_INLINE static inline __attribute__((always_inline))

JKA_FORCE_INLINE void fetchVertexFast(GLint idx, JkaVertex *out, const JkaFastLayout *fl)
{
    int u;
    memcpy(out->pos, fl->posBase + (size_t)idx * 16, 3 * sizeof(float));
    if (fl->colBase)
    {
        memcpy(out->col, fl->colBase + (size_t)idx * 4, 4);
    } else {
        memcpy(out->col, jkaCurColorB, 4);
    }
    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        if (fl->tcBase[u])
            memcpy(out->tc[u], fl->tcBase[u] + (size_t)idx * 8, 2 * sizeof(float));
        else {
            out->tc[u][0] = jkaCurTC[u][0];
            out->tc[u][1] = jkaCurTC[u][1];
        }
    }
    tcMaybeSwap(out);
}

/* Single-unit specialization: valid only when fl->tcBase[1] is NULL
 * (unit-1 array disabled or pointerless), which is the Ghoul2 case. */
JKA_FORCE_INLINE void fetchVertexFast1U(GLint idx, JkaVertex *out, const JkaFastLayout *fl)
{
    memcpy(out->pos, fl->posBase + (size_t)idx * 16, 3 * sizeof(float));
    if (fl->colBase)
    {
        memcpy(out->col, fl->colBase + (size_t)idx * 4, 4);
    } else {
        memcpy(out->col, jkaCurColorB, 4);
    }
    if (fl->tcBase[0])
        memcpy(out->tc[0], fl->tcBase[0] + (size_t)idx * 8, 2 * sizeof(float));
    else {
        out->tc[0][0] = jkaCurTC[0][0];
        out->tc[0][1] = jkaCurTC[0][1];
    }
    out->tc[1][0] = jkaCurTC[1][0];
    out->tc[1][1] = jkaCurTC[1][1];
    tcMaybeSwap(out);
}

/* ------------------------------------------------------------------ */
/* Primitive conversion -> triangle list -> backend                    */
/* ------------------------------------------------------------------ */
static JkaVertex *jkaConv = NULL;
static int        jkaConvCap;

static JkaVertex *convReserve(int n)
{
    if (n <= jkaConvCap) return jkaConv;
    {
        JkaVertex *nb = (JkaVertex*)realloc(jkaConv, (size_t)n * sizeof(JkaVertex));
        if (!nb) { jkaSetError(GL_OUT_OF_MEMORY); return NULL; }
        jkaConv = nb; jkaConvCap = n;
        return nb;
    }
}

static void submitConverted(const JkaVertex *verts, int count, GLenum mode)
{
    int i, out;
    JkaVertex *dst;
    if (count <= 0) return;
    switch (mode)
    {
    case GL_TRIANGLES:
        if (count % 3)
            jkaGL_Log("jkaGL: GL_TRIANGLES draw with %d verts (not a multiple of 3); trailing %d dropped", count, count % 3);
        jkaBackend_Submit(verts, count - (count % 3));
        return;
    case GL_TRIANGLE_STRIP:
        if (count < 3) return;
        dst = convReserve((count - 2) * 3); if (!dst) return;
        out = 0;
        for (i = 2; i < count; i++)
        {
            if (i & 1) { dst[out++] = verts[i-1]; dst[out++] = verts[i-2]; dst[out++] = verts[i]; }
            else       { dst[out++] = verts[i-2]; dst[out++] = verts[i-1]; dst[out++] = verts[i]; }
        }
        jkaBackend_Submit(dst, out);
        return;
    case GL_TRIANGLE_FAN:
        if (count < 3) return;
        dst = convReserve((count - 2) * 3); if (!dst) return;
        out = 0;
        for (i = 2; i < count; i++)
        { dst[out++] = verts[0]; dst[out++] = verts[i-1]; dst[out++] = verts[i]; }
        jkaBackend_Submit(dst, out);
        return;
    case GL_QUADS:
        /* Live shipping path (quicksprites, audit F3): explicit conversion. */
        JKA_LOG_ONCE("jkaGL: GL_QUADS converted to triangle pairs (explicit conversion, live quicksprite path)");
        if (count % 4)
            jkaGL_Log("jkaGL: GL_QUADS draw with %d verts (not a multiple of 4); trailing %d dropped", count, count % 4);
        dst = convReserve((count / 4) * 6); if (!dst) return;
        out = 0;
        for (i = 0; i + 3 < count; i += 4)
        {
            dst[out++] = verts[i]; dst[out++] = verts[i+1]; dst[out++] = verts[i+2];
            dst[out++] = verts[i]; dst[out++] = verts[i+2]; dst[out++] = verts[i+3];
        }
        jkaBackend_Submit(dst, out);
        return;
    case GL_QUAD_STRIP:
        if (count < 4) return;
        dst = convReserve((count / 2 - 1) * 6); if (!dst) return;
        out = 0;
        for (i = 0; i + 3 < count; i += 2)
        {
            /* perimeter order: v[i], v[i+1], v[i+3], v[i+2] */
            dst[out++] = verts[i];   dst[out++] = verts[i+1]; dst[out++] = verts[i+3];
            dst[out++] = verts[i];   dst[out++] = verts[i+3]; dst[out++] = verts[i+2];
        }
        jkaBackend_Submit(dst, out);
        return;
    case GL_LINES: case GL_LINE_STRIP: case GL_LINE_LOOP:
        JKA_LOG_ONCE("jkaGL: line primitives dropped (no line rasterisation in this layer; logged, never reinterpreted)");
        return;
    case GL_POINTS:
        JKA_LOG_ONCE("jkaGL: GL_POINTS dropped (no point rasterisation in this layer; logged, never reinterpreted)");
        return;
    case GL_POLYGON:
        JKA_LOG_ONCE("jkaGL: GL_POLYGON dropped (logged; rd-vanilla tessellates to triangles/strips/fans before GL)");
        return;
    default:
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: draw with invalid primitive mode 0x%x dropped", mode);
        return;
    }
}

/* ------------------------------------------------------------------ */
/* Immediate mode (§2.2)                                               */
/* ------------------------------------------------------------------ */
void jkaGLBegin(GLenum mode)
{
    if (jkaInBegin)
    { jkaSetError(GL_INVALID_OPERATION); jkaGL_Log("jkaGL: Begin inside Begin/End"); return; }
    switch (mode)
    {
    case GL_POINTS: case GL_LINES: case GL_LINE_LOOP: case GL_LINE_STRIP:
    case GL_TRIANGLES: case GL_TRIANGLE_STRIP: case GL_TRIANGLE_FAN:
    case GL_QUADS: case GL_QUAD_STRIP: case GL_POLYGON:
        break;
    default:
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: Begin invalid mode 0x%x", mode);
        return;
    }
    jkaInBegin = GL_TRUE;
    jkaPrimMode = mode;
    jkaAccCount = 0;
}

void jkaGLEnd(void)
{
    if (!jkaInBegin)
    { jkaSetError(GL_INVALID_OPERATION); jkaGL_Log("jkaGL: End without Begin"); return; }
    jkaInBegin = GL_FALSE;
    submitConverted(jkaAcc, jkaAccCount, jkaPrimMode);
    jkaAccCount = 0;
}

static void pushCurrent(GLfloat x, GLfloat y, GLfloat z)
{
    JkaVertex v;
    v.pos[0] = x; v.pos[1] = y; v.pos[2] = z;
    memcpy(v.col, jkaCurColorB, 4);
    v.tc[0][0] = jkaCurTC[0][0]; v.tc[0][1] = jkaCurTC[0][1];
    v.tc[1][0] = jkaCurTC[1][0]; v.tc[1][1] = jkaCurTC[1][1];
    tcMaybeSwap(&v);
    accPush(&v);
}

void jkaGLVertex2f(GLfloat x, GLfloat y) { if (jkaInBegin) pushCurrent(x, y, 0.0f); }
void jkaGLVertex3f(GLfloat x, GLfloat y, GLfloat z) { if (jkaInBegin) pushCurrent(x, y, z); }
void jkaGLVertex3fv(const GLfloat *v) { if (jkaInBegin && v) pushCurrent(v[0], v[1], v[2]); }

void jkaGLTexCoord2f(GLfloat s, GLfloat t)
{
    jkaCurTC[jkaState.activeUnit][0] = s;
    jkaCurTC[jkaState.activeUnit][1] = t;
}
void jkaGLTexCoord2fv(const GLfloat *v)
{
    if (v) jkaGLTexCoord2f(v[0], v[1]);
}

void jkaGLMultiTexCoord2fARB(GLenum target, GLfloat s, GLfloat t)
{
    int unit;
    if (target < GL_TEXTURE0_ARB || target >= GL_TEXTURE0_ARB + JKA_MAX_UNITS)
    {
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: MultiTexCoord2fARB target 0x%x is unit >= %d; clamped (units are validated, never masked)", target, JKA_MAX_UNITS);
        return;
    }
    unit = (int)(target - GL_TEXTURE0_ARB);
    jkaCurTC[unit][0] = s; jkaCurTC[unit][1] = t;
}

void jkaGLColor3f(GLfloat r, GLfloat g, GLfloat b)
{ jkaCurColor[0] = r; jkaCurColor[1] = g; jkaCurColor[2] = b; jkaCurColorSync(); }
void jkaGLColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{ jkaCurColor[0] = r; jkaCurColor[1] = g; jkaCurColor[2] = b; jkaCurColor[3] = a; jkaCurColorSync(); }
void jkaGLColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    jkaCurColor[0] = r / 255.0f; jkaCurColor[1] = g / 255.0f;
    jkaCurColor[2] = b / 255.0f; jkaCurColor[3] = a / 255.0f;
    jkaCurColorB[0] = r; jkaCurColorB[1] = g; jkaCurColorB[2] = b; jkaCurColorB[3] = a;
}
void jkaGLColor4ubv(const GLubyte *v)
{ if (v) jkaGLColor4ub(v[0], v[1], v[2], v[3]); }

/* ------------------------------------------------------------------ */
/* ArrayElement — the tessellation hot path (audit §2a).               */
/* Snapshots element i of the current client arrays into the           */
/* immediate accumulator. Called between Begin/End by                  */
/* R_DrawStripElements via function pointer.                           */
/* ------------------------------------------------------------------ */
void jkaGLArrayElement(GLint i)
{
    JkaVertex v;
    if (!jkaInBegin)
    {
        jkaSetError(GL_INVALID_OPERATION);
        JKA_LOG_ONCE("jkaGL: ArrayElement called outside Begin/End; snapshot dropped");
        return;
    }
    if (!jkaState.vertexArray || !jkaState.vptr.ptr)
    {
        JKA_LOG_ONCE("jkaGL: ArrayElement with no vertex array enabled; snapshot dropped");
        return;
    }
    fetchVertex(i, &v);
    accPush(&v);
}

/* ------------------------------------------------------------------ */
/* Client arrays (§2.3)                                                */
/* ------------------------------------------------------------------ */
void jkaGLEnableClientState(GLenum array)
{
    switch (array)
    {
    case GL_VERTEX_ARRAY: jkaState.vertexArray = GL_TRUE; break;
    case GL_COLOR_ARRAY:  jkaState.colorArray = GL_TRUE; break;
    case GL_TEXTURE_COORD_ARRAY: jkaState.texCoordArray[jkaState.clientActiveUnit] = GL_TRUE; break;
    default:
        jkaSetError(GL_INVALID_ENUM);
        JKA_LOG_ONCE("jkaGL: EnableClientState unsupported array 0x%x", array);
        break;
    }
}

void jkaGLDisableClientState(GLenum array)
{
    switch (array)
    {
    case GL_VERTEX_ARRAY: jkaState.vertexArray = GL_FALSE; break;
    case GL_COLOR_ARRAY:  jkaState.colorArray = GL_FALSE; break;
    case GL_TEXTURE_COORD_ARRAY: jkaState.texCoordArray[jkaState.clientActiveUnit] = GL_FALSE; break;
    default:
        jkaSetError(GL_INVALID_ENUM);
        JKA_LOG_ONCE("jkaGL: DisableClientState unsupported array 0x%x", array);
        break;
    }
}

static void setPtr(JkaArrayPtr *ap, GLint size, GLenum type, GLsizei stride, const GLvoid *pointer, const char *what)
{
    if (size < 1 || size > 4 || typeSize(type) == 0 || stride < 0)
    {
        jkaSetError(GL_INVALID_VALUE);
        jkaGL_Log("jkaGL: %s invalid size/type/stride (%d/0x%x/%d)", what, size, type, stride);
        return;
    }
    ap->size = size; ap->type = type; ap->stride = stride; ap->ptr = pointer;
}

void jkaGLVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer)
{ setPtr(&jkaState.vptr, size, type, stride, pointer, "VertexPointer"); }

void jkaGLTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer)
{ setPtr(&jkaState.tptr[jkaState.clientActiveUnit], size, type, stride, pointer, "TexCoordPointer"); }

void jkaGLColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer)
{ setPtr(&jkaState.cptr, size, type, stride, pointer, "ColorPointer"); }

void jkaGLDrawArrays(GLenum mode, GLint first, GLsizei count)
{
    GLsizei i;
    if (count < 0 || first < 0) { jkaSetError(GL_INVALID_VALUE); return; }
    if (!jkaState.vertexArray || !jkaState.vptr.ptr)
    {
        jkaSetError(GL_INVALID_OPERATION);
        JKA_LOG_ONCE("jkaGL: DrawArrays with no vertex array; draw dropped");
        return;
    }
    /* Night-shift perf (candidate 3): for the common TRIANGLES case
     * fetch directly into the backend's linear vertex buffer when it
     * is offered, deleting the drawChunks memcpy entirely (the
     * backend recognises its own pointer and skips the copy).
     * Sequential indices are all distinct, so unique == count. */
    if (jkaIndexedOpt && mode == GL_TRIANGLES && jkaAccCount == 0)
    {
        JkaVertex *dv = jkaBackend_DirectVerts(count);
        if (dv)
        {
            JkaFastLayout fl;
            const int fast = fetchFastLayout(&fl);
            const int trim = count - (count % 3);
            const unsigned long long ft0 = JKA_FETCH_TICK();
            if (count % 3)
                jkaGL_Log("jkaGL: GL_TRIANGLES draw with %d verts (not a multiple of 3); trailing %d dropped", count, count % 3);
            if (fast && !fl.tcBase[1])
                for (i = 0; i < trim; i++)
                    fetchVertexFast1U(first + i, &dv[i], &fl);
            else if (fast)
                for (i = 0; i < trim; i++)
                    fetchVertexFast(first + i, &dv[i], &fl);
            else
                for (i = 0; i < trim; i++)
                    fetchVertex(first + i, &dv[i]);
            jkaGlFetchTicks += JKA_FETCH_TICK() - ft0;
            jkaGlFetchVerts += (unsigned int)count;
            jkaGlFetchUniqueVerts += (unsigned int)count;
            if (fast) jkaGlFetchFastVerts += (unsigned int)count;
            jkaBackend_Submit(dv, trim);
            return;
        }
    }
    /* Fetch into the accumulator buffer as scratch (conversion has its
     * own buffer), then restore the count — Begin/End state is untouched
     * because DrawArrays is only legal outside Begin/End. */
    if (!accReserve(count)) return;
    {
        JkaFastLayout fl;
        const int fast = fetchFastLayout(&fl);
        const unsigned long long ft0 = JKA_FETCH_TICK();
        if (fast && !fl.tcBase[1])
            for (i = 0; i < count; i++)
                fetchVertexFast1U(first + i, &jkaAcc[jkaAccCount + i], &fl);
        else if (fast)
            for (i = 0; i < count; i++)
                fetchVertexFast(first + i, &jkaAcc[jkaAccCount + i], &fl);
        else
            for (i = 0; i < count; i++)
                fetchVertex(first + i, &jkaAcc[jkaAccCount + i]);
        jkaGlFetchTicks += JKA_FETCH_TICK() - ft0;
        jkaGlFetchVerts += (unsigned int)count;
        jkaGlFetchUniqueVerts += (unsigned int)count;
        if (fast) jkaGlFetchFastVerts += (unsigned int)count;
    }
    {
        int base = jkaAccCount;
        jkaAccCount += count;
        submitConverted(jkaAcc + base, count, mode);
        jkaAccCount = base;
    }
}

/* ------------------------------------------------------------------ */
/* Indexed unique-vertex submission (night-shift perf, candidate 1)  */
/*                                                                     */
/* Tess indexes are batch-local and batches cap <1,000 verts (M0     */
/* audit), but Build 14's counters show 23,925 Ghoul2 indexes over    */
/* only 6,497 unique verts — the expanded path fetches every vertex  */
/* 3.68x and then memcpy's the full 44 B stream again in drawChunks. */
/* This path fetches each unique vertex once (force-inlined fast     */
/* fetch, single-unit specialization when unit 1 is unbound),        */
/* builds a u16 index buffer, and submits through                    */
/* jkaBackend_SubmitIndexed / C3D_DrawElements. Vertices are         */
/* fetched directly into the backend's linear buffer when offered    */
/* (candidate 3), so no copy remains on the common path.             */
/*                                                                     */
/* Fallback discipline (same as Build 14's fast path): ANY deviation */
/* — non-triangle mode, generic layout, index outside u16 range,     */
/* allocation failure, A/B switch off — returns 0 and the caller     */
/* runs the original expanded path unchanged.                        */
/* ------------------------------------------------------------------ */
static int           *jkaRemap = NULL;
static int            jkaRemapCap = 0;
static JkaVertex     *jkaUniqScratch = NULL;
static int            jkaUniqCap = 0;
static unsigned short *jkaIdxScratch = NULL;
static int            jkaIdxCap = 0;

/* JK M5B63 WORLDCACHE (see gl_core.c): the renderer arms a capture
 * before drawing a world face alone, and arms a cached draw before
 * drawing a batch of faces already captured. */
static JkaVertex *jkaWcCapDst = NULL;
static int jkaWcCapN = 0, jkaWcCapOk = 0, jkaWcDrawArmed = 0;
unsigned jkaWcCachedDraws = 0, jkaWcCachedIdx = 0, jkaWcCaptures = 0, jkaWcCapMiss = 0;
void jkaGLWcCaptureArm(void *dst, int nverts) { jkaWcCapDst = (JkaVertex *)dst; jkaWcCapN = nverts; jkaWcCapOk = 0; }
int  jkaGLWcCaptureDone(void) { const int ok = jkaWcCapOk; if (!ok && jkaWcCapDst) jkaWcCapMiss++; jkaWcCapDst = NULL; jkaWcCapN = 0; jkaWcCapOk = 0; return ok; }
void jkaGLWcDrawNext(void) { jkaWcDrawArmed = 1; }
void jkaGLWcStats(unsigned *draws, unsigned *idx, unsigned *caps, unsigned *miss)
{ if (draws) *draws = jkaWcCachedDraws; if (idx) *idx = jkaWcCachedIdx; if (caps) *caps = jkaWcCaptures; if (miss) *miss = jkaWcCapMiss; }

static int drawElementsIndexed(GLenum mode, GLsizei count, GLenum type,
                               const GLvoid *indices, const JkaFastLayout *fl)
{
    GLsizei i;
    int trim, maxIdx = -1, minIdx = 0x7fffffff, uniq = 0;
    JkaVertex *dstVerts;
    unsigned short *dstIdx;
    const unsigned long long ft0 = JKA_FETCH_TICK();

    if (mode != GL_TRIANGLES || count < 3) return 0;
    trim = count - (count % 3);

    /* Pass 1: widest index. Direct loads (candidate 3): tess index
     * arrays are aligned glIndex_t arrays from the renderer. */
    if (type == GL_UNSIGNED_INT)
    {
        const unsigned int *ib = (const unsigned int*)indices;
        for (i = 0; i < trim; i++) { const int x = (int)ib[i]; if (x > maxIdx) maxIdx = x; if (x < minIdx) minIdx = x; }
    }
    else if (type == GL_UNSIGNED_SHORT)
    {
        const unsigned short *ib = (const unsigned short*)indices;
        for (i = 0; i < trim; i++) { const int x = (int)ib[i]; if (x > maxIdx) maxIdx = x; if (x < minIdx) minIdx = x; }
    }
    else
    {
        const unsigned char *ib = (const unsigned char*)indices;
        for (i = 0; i < trim; i++) { const int x = (int)ib[i]; if (x > maxIdx) maxIdx = x; if (x < minIdx) minIdx = x; }
    }
    /* Unique count <= maxIdx+1 must fit the u16 index + VBuf design.
     * M5B57: an index past INT_MAX reads as negative here; such an
     * array takes the generic path instead of indexing the remap
     * table with it. */
    if (maxIdx < 0 || maxIdx >= 65536 || minIdx < 0) return 0;

    /* JK M5B57 DENSEFETCH: the renderer's batches (tess) use every
     * vertex from the lowest index to the highest, so the per-index
     * remap below (a table cleared per draw, a lookup per index) only
     * reordered the same vertices. When the index span is no larger
     * than the index count, fetch the span in order and copy the
     * indices shifted by the lowest one: the same vertices and the
     * same triangles, in vertex-buffer order instead of first-use
     * order. Sparse index arrays keep the remap path. */
    {
        const int span = maxIdx - minIdx + 1;
        if (span <= trim)
        {
            JkaVertex *dv = jkaBackend_DirectVerts(span);
            unsigned short *di;
            int v;
            if (!dv)
            {
                if (span > jkaUniqCap)
                {
                    JkaVertex *nb = (JkaVertex*)realloc(jkaUniqScratch, (size_t)span * sizeof(JkaVertex));
                    if (!nb) return 0;
                    jkaUniqScratch = nb; jkaUniqCap = span;
                }
                dv = jkaUniqScratch;
            }
            di = jkaBackend_DirectIndices(trim);
            if (!di)
            {
                if (trim > jkaIdxCap)
                {
                    unsigned short *nb = (unsigned short*)realloc(jkaIdxScratch, (size_t)trim * sizeof(unsigned short));
                    if (!nb) return 0;
                    jkaIdxScratch = nb; jkaIdxCap = trim;
                }
                di = jkaIdxScratch;
            }
            if (!fl->tcBase[1])
                for (v = 0; v < span; v++) fetchVertexFast1U((GLint)(minIdx + v), &dv[v], fl);
            else
                for (v = 0; v < span; v++) fetchVertexFast((GLint)(minIdx + v), &dv[v], fl);
            if (jkaWcCapDst && minIdx == 0 && span == jkaWcCapN && !jkaWcCapOk)
            {	/* M5B63 WORLDCACHE capture: the face's vertices exactly as fetched */
                memcpy(jkaWcCapDst, dv, (size_t)span * sizeof(JkaVertex));
                GSPGPU_FlushDataCache(jkaWcCapDst, (u32)((size_t)span * sizeof(JkaVertex)));
                jkaWcCapOk = 1;
                jkaWcCaptures++;
            }
            if (type == GL_UNSIGNED_INT)
            { const unsigned int *ib = (const unsigned int*)indices; for (i = 0; i < trim; i++) di[i] = (unsigned short)((int)ib[i] - minIdx); }
            else if (type == GL_UNSIGNED_SHORT)
            { const unsigned short *ib = (const unsigned short*)indices; for (i = 0; i < trim; i++) di[i] = (unsigned short)((int)ib[i] - minIdx); }
            else
            { const unsigned char *ib = (const unsigned char*)indices; for (i = 0; i < trim; i++) di[i] = (unsigned short)((int)ib[i] - minIdx); }
            jkaGlFetchTicks += JKA_FETCH_TICK() - ft0;
            jkaGlFetchVerts += (unsigned int)count;
            jkaGlFetchFastVerts += (unsigned int)count;
            jkaGlFetchUniqueVerts += (unsigned int)span;
            jkaGlDenseDraws++;
            if (count % 3)
                jkaGL_Log("jkaGL: GL_TRIANGLES draw with %d verts (not a multiple of 3); trailing %d dropped", count, count % 3);
            jkaBackend_SubmitIndexed(dv, span, di, trim);
            return 1;
        }
    }

    if (maxIdx + 1 > jkaRemapCap)
    {
        int *nb = (int*)realloc(jkaRemap, (size_t)(maxIdx + 1) * sizeof(int));
        if (!nb) return 0;
        jkaRemap = nb; jkaRemapCap = maxIdx + 1;
    }
    memset(jkaRemap, 0xFF, (size_t)(maxIdx + 1) * sizeof(int));

    /* Fetch destination: the backend's linear buffer if offered
     * (deletes the submit copy), else layer scratch. */
    dstVerts = jkaBackend_DirectVerts(maxIdx + 1);
    if (!dstVerts)
    {
        if (maxIdx + 1 > jkaUniqCap)
        {
            JkaVertex *nb = (JkaVertex*)realloc(jkaUniqScratch, (size_t)(maxIdx + 1) * sizeof(JkaVertex));
            if (!nb) return 0;
            jkaUniqScratch = nb; jkaUniqCap = maxIdx + 1;
        }
        dstVerts = jkaUniqScratch;
    }
    dstIdx = jkaBackend_DirectIndices(trim);
    if (!dstIdx)
    {
        if (trim > jkaIdxCap)
        {
            unsigned short *nb = (unsigned short*)realloc(jkaIdxScratch, (size_t)trim * sizeof(unsigned short));
            if (!nb) return 0;
            jkaIdxScratch = nb; jkaIdxCap = trim;
        }
        dstIdx = jkaIdxScratch;
    }

    /* Pass 2: fetch each unique vertex once, emit remapped u16s. */
    if (type == GL_UNSIGNED_INT)
    {
        const unsigned int *ib = (const unsigned int*)indices;
        if (!fl->tcBase[1])
            for (i = 0; i < trim; i++)
            {
                int u = jkaRemap[ib[i]];
                if (u < 0) { u = uniq++; jkaRemap[ib[i]] = u; fetchVertexFast1U((GLint)ib[i], &dstVerts[u], fl); }
                dstIdx[i] = (unsigned short)u;
            }
        else
            for (i = 0; i < trim; i++)
            {
                int u = jkaRemap[ib[i]];
                if (u < 0) { u = uniq++; jkaRemap[ib[i]] = u; fetchVertexFast((GLint)ib[i], &dstVerts[u], fl); }
                dstIdx[i] = (unsigned short)u;
            }
    }
    else if (type == GL_UNSIGNED_SHORT)
    {
        const unsigned short *ib = (const unsigned short*)indices;
        if (!fl->tcBase[1])
            for (i = 0; i < trim; i++)
            {
                int u = jkaRemap[ib[i]];
                if (u < 0) { u = uniq++; jkaRemap[ib[i]] = u; fetchVertexFast1U((GLint)ib[i], &dstVerts[u], fl); }
                dstIdx[i] = (unsigned short)u;
            }
        else
            for (i = 0; i < trim; i++)
            {
                int u = jkaRemap[ib[i]];
                if (u < 0) { u = uniq++; jkaRemap[ib[i]] = u; fetchVertexFast((GLint)ib[i], &dstVerts[u], fl); }
                dstIdx[i] = (unsigned short)u;
            }
    }
    else
    {
        const unsigned char *ib = (const unsigned char*)indices;
        if (!fl->tcBase[1])
            for (i = 0; i < trim; i++)
            {
                int u = jkaRemap[ib[i]];
                if (u < 0) { u = uniq++; jkaRemap[ib[i]] = u; fetchVertexFast1U((GLint)ib[i], &dstVerts[u], fl); }
                dstIdx[i] = (unsigned short)u;
            }
        else
            for (i = 0; i < trim; i++)
            {
                int u = jkaRemap[ib[i]];
                if (u < 0) { u = uniq++; jkaRemap[ib[i]] = u; fetchVertexFast((GLint)ib[i], &dstVerts[u], fl); }
                dstIdx[i] = (unsigned short)u;
            }
    }

    jkaGlFetchTicks += JKA_FETCH_TICK() - ft0;
    jkaGlFetchVerts += (unsigned int)count;
    jkaGlFetchFastVerts += (unsigned int)count;
    jkaGlFetchUniqueVerts += (unsigned int)uniq;
    if (count % 3)
        jkaGL_Log("jkaGL: GL_TRIANGLES draw with %d verts (not a multiple of 3); trailing %d dropped", count, count % 3);
    jkaBackend_SubmitIndexed(dstVerts, uniq, dstIdx, trim);
    return 1;
}

void jkaGLDrawElements(GLenum mode, GLsizei count, GLenum type, const GLvoid *indices)
{
    GLsizei i;
    if (count < 0) { jkaSetError(GL_INVALID_VALUE); return; }
    if (type != GL_UNSIGNED_BYTE && type != GL_UNSIGNED_SHORT && type != GL_UNSIGNED_INT)
    {
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: DrawElements invalid index type 0x%x; draw dropped", type);
        return;
    }
    if (!indices)
    { jkaSetError(GL_INVALID_VALUE); jkaGL_Log("jkaGL: DrawElements NULL indices; draw dropped"); return; }
    if (!jkaState.vertexArray || !jkaState.vptr.ptr)
    {
        jkaSetError(GL_INVALID_OPERATION);
        JKA_LOG_ONCE("jkaGL: DrawElements with no vertex array; draw dropped");
        return;
    }
    /* rd-vanilla submits GL_UNSIGNED_INT (glIndex_t, audit §2a) with tess
     * batches capped at <1000 verts, so indices always fit trivially in
     * our expanded triangle list — no narrowing, no truncation, and the
     * backend chunks oversize submissions. We expand indices to a
     * triangle soup in the interleaved format, so no 16-bit index limit
     * exists anywhere in this layer. */
    if (jkaWcDrawArmed)
    {	/* M5B63 WORLDCACHE: indices are offsets into the cache block */
        int got = 0, trim = count - (count % 3);
        JkaVertex *arena = jkaGLWcArena(0, &got);
        unsigned short *di;
        jkaWcDrawArmed = 0;
        if (arena && mode == GL_TRIANGLES && type == GL_UNSIGNED_INT && trim >= 3 && (di = jkaBackend_DirectIndices(trim)) != NULL)
        {
            const unsigned int *ib = (const unsigned int *)indices;
            int bad = 0;
            for (i = 0; i < trim; i++) { const unsigned x = ib[i]; if (x >= (unsigned)got) bad = 1; di[i] = (unsigned short)x; }
            if (!bad)
            {
                jkaWcCachedDraws++; jkaWcCachedIdx += (unsigned)trim;
                jkaBackend_SubmitIndexed(arena, got, di, trim);
                return;
            }
            JKA_LOG_ONCE("jkaGL M5B63 WORLDCACHE: index outside the cache block; batch dropped");
            return;
        }
        JKA_LOG_ONCE("jkaGL M5B63 WORLDCACHE: cached draw could not be placed (mode/type/ring); batch dropped");
        return;
    }
    {
        JkaFastLayout fl;
        const int fast = fetchFastLayout(&fl);
        /* Candidate 1: indexed unique-vertex submission (fast layout
         * only; any deviation inside returns 0 -> expanded path). */
        if (jkaIndexedOpt && fast &&
            drawElementsIndexed(mode, count, type, indices, &fl))
            return;
        /* Candidate 3: expanded fetch directly into the backend's
         * linear buffer for the common TRIANGLES case, deleting the
         * drawChunks memcpy even when the indexed path declined
         * (e.g. generic layout). */
        if (jkaIndexedOpt && mode == GL_TRIANGLES && jkaAccCount == 0)
        {
            JkaVertex *dv = jkaBackend_DirectVerts(count);
            if (dv)
            {
                const int trim = count - (count % 3);
                const unsigned char *ib = (const unsigned char*)indices;
                const unsigned long long ft0 = JKA_FETCH_TICK();
                for (i = 0; i < trim; i++)
                {
                    GLint idx;
                    if (type == GL_UNSIGNED_INT)        { idx = (GLint)((const unsigned int*)indices)[i]; }
                    else if (type == GL_UNSIGNED_SHORT) { idx = ((const unsigned short*)indices)[i]; }
                    else                                { idx = ib[i]; }
                    if (fast && !fl.tcBase[1]) fetchVertexFast1U(idx, &dv[i], &fl);
                    else if (fast)             fetchVertexFast(idx, &dv[i], &fl);
                    else                       fetchVertex(idx, &dv[i]);
                }
                jkaGlFetchTicks += JKA_FETCH_TICK() - ft0;
                jkaGlFetchVerts += (unsigned int)count;
                jkaGlFetchUniqueVerts += (unsigned int)count;
                if (fast) jkaGlFetchFastVerts += (unsigned int)count;
                if (count % 3)
                    jkaGL_Log("jkaGL: GL_TRIANGLES draw with %d verts (not a multiple of 3); trailing %d dropped", count, count % 3);
                jkaBackend_Submit(dv, trim);
                return;
            }
        }
    }
    if (!accReserve(count)) return;
    {
        int base = jkaAccCount;
        const unsigned char *ib = (const unsigned char*)indices;
        JkaFastLayout fl;
        const int fast = fetchFastLayout(&fl);
        const unsigned long long ft0 = JKA_FETCH_TICK();
        for (i = 0; i < count; i++)
        {
            GLint idx;
            if (type == GL_UNSIGNED_INT)        { unsigned int v; memcpy(&v, ib + (size_t)i * 4, 4); idx = (GLint)v; }
            else if (type == GL_UNSIGNED_SHORT) { unsigned short v; memcpy(&v, ib + (size_t)i * 2, 2); idx = v; }
            else                                { idx = ib[i]; }
            if (fast && !fl.tcBase[1]) fetchVertexFast1U(idx, &jkaAcc[jkaAccCount + i], &fl);
            else if (fast)             fetchVertexFast(idx, &jkaAcc[jkaAccCount + i], &fl);
            else                       fetchVertex(idx, &jkaAcc[jkaAccCount + i]);
        }
        jkaGlFetchTicks += JKA_FETCH_TICK() - ft0;
        jkaGlFetchVerts += (unsigned int)count;
        jkaGlFetchUniqueVerts += (unsigned int)count;
        if (fast) jkaGlFetchFastVerts += (unsigned int)count;
        jkaAccCount += count;
        submitConverted(jkaAcc + base, count, mode);
        jkaAccCount = base;
    }
}

/* LockArraysEXT — bookkeeping only, and that is CORRECT (audit §2c):
 * the calls are fully conditional + NULL-guarded in rd-vanilla.
 * Since Build 13 the extension IS advertised (m3-ghoul2-flush-audit.md
 * §5), so these now execute once per stage iteration — the extension
 * contract permits a no-op lock (it is an optimisation hint; the
 * arrays stay client-owned and readable either way). No pin
 * semantics are built. */
void jkaGLLockArraysEXT(GLint first, GLsizei count)
{
    jkaState.lockFirst = first;
    jkaState.lockCount = count;
    jkaState.locked = GL_TRUE;
    JKA_LOG_ONCE("jkaGL: LockArraysEXT called (bookkeeping only; audit 2c + Build 13: advertised since Build 13, lock is a permitted no-op hint)");
}

void jkaGLUnlockArraysEXT(void)
{
    jkaState.locked = GL_FALSE;
    jkaState.lockCount = 0;
}

static int validateUnit(GLenum texture, const char *what)
{
    if (texture < GL_TEXTURE0_ARB || texture >= GL_TEXTURE0_ARB + JKA_MAX_UNITS)
    {
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: %s texture 0x%x is unit >= %d; clamped, current unit kept (validated, never masked)",
                  what, texture, JKA_MAX_UNITS);
        return -1;
    }
    return (int)(texture - GL_TEXTURE0_ARB);
}

void jkaGLActiveTextureARB(GLenum texture)
{
    int u = validateUnit(texture, "ActiveTextureARB");
    if (u >= 0) jkaState.activeUnit = u;
}

void jkaGLClientActiveTextureARB(GLenum texture)
{
    int u = validateUnit(texture, "ClientActiveTextureARB");
    if (u >= 0) jkaState.clientActiveUnit = u;
}
