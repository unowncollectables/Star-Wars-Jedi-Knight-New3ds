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
 * All paths converge on one triangle-list submission
 * (jkaBackend_Submit) in the layer's single interleaved format.
 * QUADS are explicitly converted to two triangles everywhere
 * (quicksprite flush is a live QUADS path, audit §3 F3). LINES /
 * POINTS / POLYGON are dropped with a log line, never reinterpreted.
 */
#include "jka_gl_internal.h"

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
        out->col[0] = fetchComp(&jkaState.cptr, idx, 0, 1);
        out->col[1] = jkaState.cptr.size >= 2 ? fetchComp(&jkaState.cptr, idx, 1, 1) : 0.0f;
        out->col[2] = jkaState.cptr.size >= 3 ? fetchComp(&jkaState.cptr, idx, 2, 1) : 0.0f;
        out->col[3] = jkaState.cptr.size >= 4 ? fetchComp(&jkaState.cptr, idx, 3, 1) : 1.0f;
    } else {
        out->col[0] = jkaCurColor[0]; out->col[1] = jkaCurColor[1];
        out->col[2] = jkaCurColor[2]; out->col[3] = jkaCurColor[3];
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
    v.col[0] = jkaCurColor[0]; v.col[1] = jkaCurColor[1];
    v.col[2] = jkaCurColor[2]; v.col[3] = jkaCurColor[3];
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
{ jkaCurColor[0] = r; jkaCurColor[1] = g; jkaCurColor[2] = b; }
void jkaGLColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{ jkaCurColor[0] = r; jkaCurColor[1] = g; jkaCurColor[2] = b; jkaCurColor[3] = a; }
void jkaGLColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    jkaCurColor[0] = r / 255.0f; jkaCurColor[1] = g / 255.0f;
    jkaCurColor[2] = b / 255.0f; jkaCurColor[3] = a / 255.0f;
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
    /* Fetch into the accumulator buffer as scratch (conversion has its
     * own buffer), then restore the count — Begin/End state is untouched
     * because DrawArrays is only legal outside Begin/End. */
    if (!accReserve(count)) return;
    for (i = 0; i < count; i++)
        fetchVertex(first + i, &jkaAcc[jkaAccCount + i]);
    {
        int base = jkaAccCount;
        jkaAccCount += count;
        submitConverted(jkaAcc + base, count, mode);
        jkaAccCount = base;
    }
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
    if (!accReserve(count)) return;
    {
        int base = jkaAccCount;
        const unsigned char *ib = (const unsigned char*)indices;
        for (i = 0; i < count; i++)
        {
            GLint idx;
            if (type == GL_UNSIGNED_INT)        { unsigned int v; memcpy(&v, ib + (size_t)i * 4, 4); idx = (GLint)v; }
            else if (type == GL_UNSIGNED_SHORT) { unsigned short v; memcpy(&v, ib + (size_t)i * 2, 2); idx = v; }
            else                                { idx = ib[i]; }
            fetchVertex(idx, &jkaAcc[jkaAccCount + i]);
        }
        jkaAccCount += count;
        submitConverted(jkaAcc + base, count, mode);
        jkaAccCount = base;
    }
}

/* LockArraysEXT — bookkeeping only, and that is CORRECT (audit §2c):
 * the calls are fully conditional + NULL-guarded in rd-vanilla, and
 * since GL_EXT_compiled_vertex_array is not advertised the pointers
 * stay NULL and these are never executed under our capability story.
 * No pin semantics are built. */
void jkaGLLockArraysEXT(GLint first, GLsizei count)
{
    jkaState.lockFirst = first;
    jkaState.lockCount = count;
    jkaState.locked = GL_TRUE;
    JKA_LOG_ONCE("jkaGL: LockArraysEXT called (bookkeeping only; audit 2c: calls are NULL-guarded and the extension is not advertised)");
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
