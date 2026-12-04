/*
 * gl_matrix.c — software MODELVIEW / PROJECTION stacks (§2.4).
 * Matrices are stored column-major, exactly as GL specifies, so
 * LoadMatrixf / GetFloatv are plain copies. MVP = P * MV on CPU.
 */
#include "jka_gl_internal.h"

#define JKA_STACK_DEPTH 32

static GLfloat jkaMV[JKA_STACK_DEPTH][16];
static GLfloat jkaProj[JKA_STACK_DEPTH][16];
static int     jkaMVDepth, jkaProjDepth;
static GLenum  jkaMatrixMode = GL_MODELVIEW;

static const GLfloat JKA_IDENT[16] = {
    1,0,0,0,  0,1,0,0,  0,0,1,0,  0,0,0,1
};

void jkaMtxReset(void)
{
    jkaMVDepth = jkaProjDepth = 0;
    memcpy(jkaMV[0], JKA_IDENT, sizeof(JKA_IDENT));
    memcpy(jkaProj[0], JKA_IDENT, sizeof(JKA_IDENT));
    jkaMatrixMode = GL_MODELVIEW;
}

static GLfloat *curStack(int *depthOut)
{
    if (jkaMatrixMode == GL_PROJECTION) { *depthOut = jkaProjDepth; return &jkaProj[0][0]; }
    *depthOut = jkaMVDepth; return &jkaMV[0][0];
}

/* out = a * b, column-major */
static void mtxMul(GLfloat out[16], const GLfloat a[16], const GLfloat b[16])
{
    GLfloat r[16];
    int c, row, k;
    for (c = 0; c < 4; c++)
        for (row = 0; row < 4; row++)
        {
            float s = 0.0f;
            for (k = 0; k < 4; k++) s += a[k*4+row] * b[c*4+k];
            r[c*4+row] = s;
        }
    memcpy(out, r, sizeof(r));
}

void jkaMtxGet(GLenum mode, GLfloat out[16])
{
    if (mode == GL_PROJECTION) memcpy(out, jkaProj[jkaProjDepth], 16*sizeof(GLfloat));
    else                       memcpy(out, jkaMV[jkaMVDepth], 16*sizeof(GLfloat));
}

void jkaMtxGetMVP(GLfloat out[16])
{
    mtxMul(out, jkaProj[jkaProjDepth], jkaMV[jkaMVDepth]);
}

void jkaGLMatrixMode(GLenum mode)
{
    if (mode == GL_TEXTURE)
    {
        /* No texture-matrix stack (§2.4): rd-vanilla applies tcMod on CPU. */
        JKA_LOG_ONCE("jkaGL: MatrixMode(GL_TEXTURE) has no stack in this layer; ignored (tcMod is CPU-side)");
        return;
    }
    if (mode != GL_MODELVIEW && mode != GL_PROJECTION)
    {
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: MatrixMode invalid mode 0x%x", mode);
        return;
    }
    jkaMatrixMode = mode;
}

void jkaGLLoadIdentity(void)
{
    int d; GLfloat *s = curStack(&d);
    memcpy(s + d*16, JKA_IDENT, sizeof(JKA_IDENT));
}

void jkaGLLoadMatrixf(const GLfloat *m)
{
    int d; GLfloat *s = curStack(&d);
    if (!m) { jkaSetError(GL_INVALID_VALUE); return; }
    memcpy(s + d*16, m, 16*sizeof(GLfloat));
}

void jkaGLPushMatrix(void)
{
    if (jkaMatrixMode == GL_PROJECTION)
    {
        if (jkaProjDepth + 1 >= JKA_STACK_DEPTH)
        { jkaSetError(GL_INVALID_OPERATION); jkaGL_Log("jkaGL: PushMatrix PROJECTION stack overflow (depth %d)", JKA_STACK_DEPTH); return; }
        memcpy(jkaProj[jkaProjDepth+1], jkaProj[jkaProjDepth], 16*sizeof(GLfloat));
        jkaProjDepth++;
    } else {
        if (jkaMVDepth + 1 >= JKA_STACK_DEPTH)
        { jkaSetError(GL_INVALID_OPERATION); jkaGL_Log("jkaGL: PushMatrix MODELVIEW stack overflow (depth %d)", JKA_STACK_DEPTH); return; }
        memcpy(jkaMV[jkaMVDepth+1], jkaMV[jkaMVDepth], 16*sizeof(GLfloat));
        jkaMVDepth++;
    }
}

void jkaGLPopMatrix(void)
{
    if (jkaMatrixMode == GL_PROJECTION)
    {
        if (jkaProjDepth <= 0) { jkaSetError(GL_INVALID_OPERATION); jkaGL_Log("jkaGL: PopMatrix PROJECTION stack underflow"); return; }
        jkaProjDepth--;
    } else {
        if (jkaMVDepth <= 0) { jkaSetError(GL_INVALID_OPERATION); jkaGL_Log("jkaGL: PopMatrix MODELVIEW stack underflow"); return; }
        jkaMVDepth--;
    }
}

void jkaGLOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar)
{
    GLfloat o[16];
    int d; GLfloat *s = curStack(&d);
    memset(o, 0, sizeof(o));
    if (right == left || top == bottom || zFar == zNear)
    { jkaSetError(GL_INVALID_VALUE); return; }
    o[0]  = (GLfloat)(2.0 / (right - left));
    o[5]  = (GLfloat)(2.0 / (top - bottom));
    o[10] = (GLfloat)(-2.0 / (zFar - zNear));
    o[12] = (GLfloat)(-(right + left) / (right - left));
    o[13] = (GLfloat)(-(top + bottom) / (top - bottom));
    o[14] = (GLfloat)(-(zFar + zNear) / (zFar - zNear));
    o[15] = 1.0f;
    mtxMul(s + d*16, s + d*16, o); /* current = current * O */
}

void jkaGLTranslatef(GLfloat x, GLfloat y, GLfloat z)
{
    GLfloat t[16];
    int d; GLfloat *s = curStack(&d);
    memcpy(t, JKA_IDENT, sizeof(t));
    t[12] = x; t[13] = y; t[14] = z;
    mtxMul(s + d*16, s + d*16, t);
}

void jkaGLViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
    if (width < 0 || height < 0) { jkaSetError(GL_INVALID_VALUE); return; }
    jkaState.viewport[0] = x; jkaState.viewport[1] = y;
    jkaState.viewport[2] = width; jkaState.viewport[3] = height;
}

void jkaGLDepthRange(GLclampd zNear, GLclampd zFar)
{
    if (zNear < 0.0) zNear = 0.0;
    if (zNear > 1.0) zNear = 1.0;
    if (zFar < 0.0) zFar = 0.0;
    if (zFar > 1.0) zFar = 1.0;
    jkaState.depthNear = zNear; jkaState.depthFar = zFar;
}

/* ------------------------------------------------------------------ */
/* Queries (§2.4): answer from the stacks + shadow state.              */
/* ------------------------------------------------------------------ */
#define GL_VIEWPORT_LIT      0x0BA2 /* GL_VIEWPORT, spec value */
#define GL_MATRIX_MODE_LIT   0x0BA0 /* GL_MATRIX_MODE, spec value */
#define GL_PACK_ALIGNMENT_LIT 0x0D05 /* GL_PACK_ALIGNMENT, spec value */
#define GL_MAX_ANISO_LIT     0x84FF /* GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, spec value */

static int queryMatrix(GLenum pname, GLfloat *f, GLdouble *d, GLint *i)
{
    GLfloat m[16]; int k;
    if (pname == GL_MODELVIEW_MATRIX)       jkaMtxGet(GL_MODELVIEW, m);
    else if (pname == GL_PROJECTION_MATRIX) jkaMtxGet(GL_PROJECTION, m);
    else return 0;
    if (f) memcpy(f, m, sizeof(m));
    if (d) for (k = 0; k < 16; k++) d[k] = m[k];
    if (i) for (k = 0; k < 16; k++) i[k] = (GLint)m[k];
    return 1;
}

void jkaGLGetFloatv(GLenum pname, GLfloat *params)
{
    if (!params) return;
    if (queryMatrix(pname, params, NULL, NULL)) return;
    switch (pname)
    {
    case GL_MAX_TEXTURE_SIZE: params[0] = 512.0f; return; /* M4-5: was 256 — a layer policy cap, not a PICA limit; raised to 512, not the full 1024: the Azahar gate killed cap 1024 (menu path registered ~40 MB of level-0 pixels, mip chains exhausted the 48 MB linear heap, zone died pre-menu). See m4-5-impl.md §5. */
    case GL_MAX_ANISO_LIT: params[0] = 0.0f; return; /* anisotropy not advertised (audit 2e #3): honest 0 */
    default:
        jkaSetError(GL_INVALID_ENUM);
        JKA_LOG_ONCE("jkaGL: GetFloatv unsupported pname 0x%x", pname);
        params[0] = 0.0f; return;
    }
}

void jkaGLGetDoublev(GLenum pname, GLdouble *params)
{
    if (!params) return;
    if (queryMatrix(pname, NULL, params, NULL)) return;
    switch (pname)
    {
    case GL_MAX_TEXTURE_SIZE: params[0] = 512.0; return; /* M4-5: raised 256 -> 512 (1024 gate-killed, see GetFloatv note) */
    default:
        jkaSetError(GL_INVALID_ENUM);
        JKA_LOG_ONCE("jkaGL: GetDoublev unsupported pname 0x%x", pname);
        params[0] = 0.0; return;
    }
}

void jkaGLGetIntegerv(GLenum pname, GLint *params)
{
    if (!params) return;
    if (queryMatrix(pname, NULL, NULL, params)) return;
    switch (pname)
    {
    case GL_MAX_TEXTURE_SIZE:      params[0] = 512; return; /* M4-5: raised 256 -> 512 (1024 gate-killed, see GetFloatv note) */
    case GL_MAX_TEXTURE_UNITS_ARB: params[0] = JKA_MAX_UNITS; return;
    case GL_PACK_ALIGNMENT_LIT:    params[0] = 4; return; /* GL default; RB_ReadPixels depends on it (audit 2e #15) */
    case GL_ACTIVE_TEXTURE_ARB:    params[0] = (GLint)(GL_TEXTURE0_ARB + jkaState.activeUnit); return;
    case GL_CLIENT_ACTIVE_TEXTURE_ARB: params[0] = (GLint)(GL_TEXTURE0_ARB + jkaState.clientActiveUnit); return;
    case GL_VIEWPORT_LIT:
        params[0] = jkaState.viewport[0]; params[1] = jkaState.viewport[1];
        params[2] = jkaState.viewport[2]; params[3] = jkaState.viewport[3]; return;
    case GL_MATRIX_MODE_LIT:       params[0] = (GLint)jkaMatrixMode; return;
    case GL_PROGRAM_ERROR_POSITION_ARB: /* 0x864B — dead-by-capability ARB
        programs. ProgramStringARB is an accept-and-ignore stub, so it can
        never produce a program error; the honest answer is -1 ("no
        error"). Defense in depth (Build 7 lesson): rd-vanilla's
        upload-then-assert idiom in tr_arb.cpp turned this query's old
        0 into a process abort. Patch 03 keeps that path unreachable;
        this keeps any recurrence non-fatal. */
        params[0] = -1; return;
    default:
        jkaSetError(GL_INVALID_ENUM);
        JKA_LOG_ONCE("jkaGL: GetIntegerv unsupported pname 0x%x", pname);
        params[0] = 0; return;
    }
}
