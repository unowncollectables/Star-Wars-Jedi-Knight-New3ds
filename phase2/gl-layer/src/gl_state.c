/*
 * gl_state.c — shadow state (§2.1, §2.6, §2.9).
 * Every setter records into jkaState; nothing emits a GPU command here.
 * Emission happens at draw time in gl_core.c's backend by diffing
 * jkaState against jkaEmitted.
 */
#include "jka_gl_internal.h"

JkaState  jkaState;
JkaState  jkaEmitted;
GLboolean jkaEmittedValid = GL_FALSE;

void jkaStateReset(void)
{
    int u;
    memset(&jkaState, 0, sizeof(jkaState));
    for (u = 0; u < JKA_MAX_UNITS; u++)
    {
        jkaState.texEnvMode[u] = GL_MODULATE;
        jkaState.texEnvColor[u][3] = 0.0f; /* GL default env colour is (0,0,0,0) */
    }
    jkaState.blendSrc = GL_ONE;  jkaState.blendDst = GL_ZERO;
    jkaState.depthFunc = GL_LESS; jkaState.depthMask = GL_TRUE;
    jkaState.alphaFunc = GL_ALWAYS; jkaState.alphaRef = 0.0f;
    jkaState.stencilFunc = GL_ALWAYS; jkaState.stencilRef = 0;
    jkaState.stencilFuncMask = 0xFFFFFFFFu;
    jkaState.stFail = jkaState.stZFail = jkaState.stZPass = GL_KEEP;
    jkaState.stFailB = jkaState.stZFailB = jkaState.stZPassB = GL_KEEP;
    jkaState.stencilWriteMask = 0xFFFFFFFFu;
    jkaState.cullMode = GL_BACK; jkaState.frontFace = GL_CCW;
    jkaState.polyMode = GL_FILL; jkaState.polyFactor = 0.0f; jkaState.polyUnits = 0.0f;
    jkaState.scissor[0] = 0; jkaState.scissor[1] = 0;
    jkaState.scissor[2] = 400; jkaState.scissor[3] = 240;
    jkaState.colorMask[0] = jkaState.colorMask[1] = jkaState.colorMask[2] = jkaState.colorMask[3] = GL_TRUE;
    jkaState.shadeModel = GL_SMOOTH; jkaState.lineWidth = 1.0f;
    jkaState.fogMode = GL_EXP; jkaState.fogDensity = 1.0f;
    jkaState.fogStart = 0.0f; jkaState.fogEnd = 1.0f;
    jkaState.viewport[0] = 0; jkaState.viewport[1] = 0;
    jkaState.viewport[2] = 400; jkaState.viewport[3] = 240;
    jkaState.depthNear = 0.0; jkaState.depthFar = 1.0;
    jkaState.clearDepth = 1.0; jkaState.clearStencil = 0;
    jkaState.drawBuffer = GL_BACK;
    jkaState.activeUnit = 0; jkaState.clientActiveUnit = 0;
    jkaEmittedValid = GL_FALSE;
}

/* ------------------------------------------------------------------ */
/* Enable / disable (§2.1)                                             */
/* ------------------------------------------------------------------ */
static int isDeadCap(GLenum cap)
{
    return cap == GL_TEXTURE_RECTANGLE_ARB || cap == GL_REGISTER_COMBINERS_NV ||
           cap == GL_VERTEX_PROGRAM_ARB   || cap == GL_FRAGMENT_PROGRAM_ARB;
}

static const char *capName(GLenum cap)
{
    switch (cap)
    {
    case GL_TEXTURE_2D: return "GL_TEXTURE_2D";
    case GL_TEXTURE_RECTANGLE_ARB: return "GL_TEXTURE_RECTANGLE_ARB";
    case GL_REGISTER_COMBINERS_NV: return "GL_REGISTER_COMBINERS_NV";
    case GL_VERTEX_PROGRAM_ARB: return "GL_VERTEX_PROGRAM_ARB";
    case GL_FRAGMENT_PROGRAM_ARB: return "GL_FRAGMENT_PROGRAM_ARB";
    case GL_STENCIL_TEST: return "GL_STENCIL_TEST";
    case GL_CULL_FACE: return "GL_CULL_FACE";
    case GL_FOG: return "GL_FOG";
    case GL_BLEND: return "GL_BLEND";
    case GL_ALPHA_TEST: return "GL_ALPHA_TEST";
    case GL_DEPTH_TEST: return "GL_DEPTH_TEST";
    case GL_POLYGON_OFFSET_FILL: return "GL_POLYGON_OFFSET_FILL";
    case GL_POLYGON_OFFSET_LINE: return "GL_POLYGON_OFFSET_LINE";
    case GL_SCISSOR_TEST: return "GL_SCISSOR_TEST";
    case GL_CLIP_PLANE0: return "GL_CLIP_PLANE0";
    default: return "unknown cap";
    }
}

static void setCap(GLenum cap, GLboolean on)
{
    if (isDeadCap(cap))
    {
        /* DEAD-BY-CAPABILITY (§3.2): the capability story never advertises
         * these, so being asked is a leak. Error + log once, stay off. */
        if (on)
        {
            jkaSetError(GL_INVALID_ENUM);
            jkaGL_Log("jkaGL: capability leak: Enable(%s) requested but never advertised (scope 3.2)", capName(cap));
        }
        else
            JKA_LOG_ONCE("jkaGL: Disable(%s) on dead-by-capability cap; no-op", capName(cap));
        return;
    }
    switch (cap)
    {
    case GL_TEXTURE_2D:          jkaState.tex2d[jkaState.activeUnit] = on; break;
    case GL_STENCIL_TEST:        jkaState.stencilTest = on; break;
    case GL_CULL_FACE:           jkaState.cullFace = on; break;
    case GL_FOG:                 jkaState.fog = on; break;
    case GL_BLEND:               jkaState.blend = on; break;
    case GL_ALPHA_TEST:          jkaState.alphaTest = on; break;
    case GL_DEPTH_TEST:          jkaState.depthTest = on; break;
    case GL_POLYGON_OFFSET_FILL: jkaState.polyOffsetFill = on; break;
    case GL_POLYGON_OFFSET_LINE: jkaState.polyOffsetLine = on; break;
    case GL_SCISSOR_TEST:        jkaState.scissorTest = on; break;
    case GL_CLIP_PLANE0:
        jkaState.clipPlane0 = on;
        if (on) JKA_LOG_ONCE("jkaGL: GL_CLIP_PLANE0 enabled: clip planes are a recorded fallback (no shader clip this pass, scope 2.1/M1)");
        break;
    default:
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: %s unknown cap 0x%x", on ? "Enable" : "Disable", cap);
        break;
    }
}

void jkaGLEnable(GLenum cap)  { setCap(cap, GL_TRUE); }
void jkaGLDisable(GLenum cap) { setCap(cap, GL_FALSE); }

GLboolean jkaGLIsEnabled(GLenum cap)
{
    if (isDeadCap(cap)) return GL_FALSE;
    switch (cap)
    {
    case GL_TEXTURE_2D:          return jkaState.tex2d[jkaState.activeUnit];
    case GL_STENCIL_TEST:        return jkaState.stencilTest;
    case GL_CULL_FACE:           return jkaState.cullFace;
    case GL_FOG:                 return jkaState.fog;
    case GL_BLEND:               return jkaState.blend;
    case GL_ALPHA_TEST:          return jkaState.alphaTest;
    case GL_DEPTH_TEST:          return jkaState.depthTest;
    case GL_POLYGON_OFFSET_FILL: return jkaState.polyOffsetFill;
    case GL_POLYGON_OFFSET_LINE: return jkaState.polyOffsetLine;
    case GL_SCISSOR_TEST:        return jkaState.scissorTest;
    case GL_CLIP_PLANE0:         return jkaState.clipPlane0;
    default: jkaSetError(GL_INVALID_ENUM); return GL_FALSE;
    }
}

/* ------------------------------------------------------------------ */
/* Fixed-function setters (§2.6) — all recorded.                       */
/* ------------------------------------------------------------------ */
static int validBlendFactor(GLenum f)
{
    switch (f)
    {
    case GL_ZERO: case GL_ONE: case GL_SRC_COLOR: case GL_ONE_MINUS_SRC_COLOR:
    case GL_SRC_ALPHA: case GL_ONE_MINUS_SRC_ALPHA: case GL_DST_ALPHA:
    case GL_ONE_MINUS_DST_ALPHA: case GL_DST_COLOR: case GL_ONE_MINUS_DST_COLOR:
    case GL_SRC_ALPHA_SATURATE: return 1;
    default: return 0;
    }
}

void jkaGLBlendFunc(GLenum sfactor, GLenum dfactor)
{
    if (!validBlendFactor(sfactor) || !validBlendFactor(dfactor))
    { jkaSetError(GL_INVALID_ENUM); jkaGL_Log("jkaGL: BlendFunc invalid factor 0x%x/0x%x", sfactor, dfactor); return; }
    jkaState.blendSrc = sfactor; jkaState.blendDst = dfactor;
}

static int validTestFunc(GLenum f)
{
    return f >= GL_NEVER && f <= GL_ALWAYS;
}

void jkaGLDepthFunc(GLenum func)
{
    if (!validTestFunc(func)) { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.depthFunc = func;
}

void jkaGLDepthMask(GLboolean flag) { jkaState.depthMask = flag ? GL_TRUE : GL_FALSE; }

void jkaGLAlphaFunc(GLenum func, GLclampf ref)
{
    if (!validTestFunc(func)) { jkaSetError(GL_INVALID_ENUM); return; }
    if (ref < 0.0f) ref = 0.0f;
    if (ref > 1.0f) ref = 1.0f;
    jkaState.alphaFunc = func; jkaState.alphaRef = ref;
}

void jkaGLStencilFunc(GLenum func, GLint ref, GLuint mask)
{
    if (!validTestFunc(func)) { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.stencilFunc = func; jkaState.stencilRef = ref; jkaState.stencilFuncMask = mask;
    /* NOTE: StencilFunc does NOT touch the ops, so stencilSeparate is
     * left alone — clearing it here (as an earlier version did) would
     * silently disarm the split pass after an OpSeparate->StencilFunc
     * sequence. M1 stencil audit, m1-audit-stencil.md point 1. */
}

static int validStencilOp(GLenum op)
{
    switch (op)
    {
    case GL_KEEP: case GL_ZERO: case GL_REPLACE: case GL_INCR: case GL_DECR:
    case GL_INVERT: case GL_INCR_WRAP: case GL_DECR_WRAP: return 1;
    default: return 0;
    }
}

void jkaGLStencilOp(GLenum fail, GLenum zfail, GLenum zpass)
{
    if (!validStencilOp(fail) || !validStencilOp(zfail) || !validStencilOp(zpass))
    { jkaSetError(GL_INVALID_ENUM); jkaGL_Log("jkaGL: StencilOp invalid op"); return; }
    jkaState.stFail = fail; jkaState.stZFail = zfail; jkaState.stZPass = zpass;
    jkaState.stFailB = fail; jkaState.stZFailB = zfail; jkaState.stZPassB = zpass;
    jkaState.stencilSeparate = GL_FALSE;
}

void jkaGLStencilOpSeparate(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass)
{
    if (!validStencilOp(sfail) || !validStencilOp(dpfail) || !validStencilOp(dppass))
    { jkaSetError(GL_INVALID_ENUM); return; }
    if (face == GL_FRONT || face == GL_FRONT_AND_BACK)
    { jkaState.stFail = sfail; jkaState.stZFail = dpfail; jkaState.stZPass = dppass; }
    if (face == GL_BACK || face == GL_FRONT_AND_BACK)
    { jkaState.stFailB = sfail; jkaState.stZFailB = dpfail; jkaState.stZPassB = dppass; }
    if (face != GL_FRONT && face != GL_BACK && face != GL_FRONT_AND_BACK)
    { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.stencilSeparate =
        (jkaState.stFail != jkaState.stFailB || jkaState.stZFail != jkaState.stZFailB ||
         jkaState.stZPass != jkaState.stZPassB) ? GL_TRUE : GL_FALSE;
}

void jkaGLStencilMask(GLuint mask) { jkaState.stencilWriteMask = mask; }

void jkaGLCullFace(GLenum mode)
{
    if (mode != GL_FRONT && mode != GL_BACK && mode != GL_FRONT_AND_BACK)
    { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.cullMode = mode;
}

void jkaGLFrontFace(GLenum mode)
{
    if (mode != GL_CW && mode != GL_CCW) { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.frontFace = mode;
}

void jkaGLPolygonMode(GLenum face, GLenum mode)
{
    if (face != GL_FRONT && face != GL_BACK && face != GL_FRONT_AND_BACK)
    { jkaSetError(GL_INVALID_ENUM); return; }
    if (mode != GL_POINT && mode != GL_LINE && mode != GL_FILL)
    { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.polyMode = mode;
    if (mode != GL_FILL)
        JKA_LOG_ONCE("jkaGL: PolygonMode(%s) degrades to FILL in this layer (wireframe is not a shipping feature, scope 2.6)",
                     mode == GL_LINE ? "GL_LINE" : "GL_POINT");
}

void jkaGLPolygonOffset(GLfloat factor, GLfloat units)
{
    jkaState.polyFactor = factor; jkaState.polyUnits = units;
}

void jkaGLScissor(GLint x, GLint y, GLsizei width, GLsizei height)
{
    if (width < 0 || height < 0) { jkaSetError(GL_INVALID_VALUE); return; }
    jkaState.scissor[0] = x; jkaState.scissor[1] = y;
    jkaState.scissor[2] = width; jkaState.scissor[3] = height;
}

void jkaGLColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha)
{
    jkaState.colorMask[0] = red ? GL_TRUE : GL_FALSE;
    jkaState.colorMask[1] = green ? GL_TRUE : GL_FALSE;
    jkaState.colorMask[2] = blue ? GL_TRUE : GL_FALSE;
    jkaState.colorMask[3] = alpha ? GL_TRUE : GL_FALSE;
}

void jkaGLShadeModel(GLenum mode)
{
    if (mode != GL_FLAT && mode != GL_SMOOTH) { jkaSetError(GL_INVALID_ENUM); return; }
    jkaState.shadeModel = mode; /* recorded; vertex colours are interpolated by the GPU either way at this subset's fidelity */
}

void jkaGLLineWidth(GLfloat width)
{
    if (width <= 0.0f) { jkaSetError(GL_INVALID_VALUE); return; }
    jkaState.lineWidth = width; /* recorded; lines are dropped-with-log in the draw path this pass */
}

/* ------------------------------------------------------------------ */
/* Fog (§2.6) — recorded; LUT built from these real parameters at      */
/* emission time in gl_core.c.                                         */
/* ------------------------------------------------------------------ */
void jkaGLFogf(GLenum pname, GLfloat param)
{
    switch (pname)
    {
    case GL_FOG_MODE:
        if (param != (GLfloat)GL_LINEAR && param != (GLfloat)GL_EXP && param != (GLfloat)GL_EXP2)
        { jkaSetError(GL_INVALID_ENUM); return; }
        jkaState.fogMode = (GLenum)param; break;
    case GL_FOG_DENSITY: jkaState.fogDensity = param; break;
    case GL_FOG_START:   jkaState.fogStart = param; break;
    case GL_FOG_END:     jkaState.fogEnd = param; break;
    default: jkaSetError(GL_INVALID_ENUM); break;
    }
}

void jkaGLFogi(GLenum pname, GLint param) { jkaGLFogf(pname, (GLfloat)param); }

void jkaGLFogfv(GLenum pname, const GLfloat *params)
{
    if (!params) { jkaSetError(GL_INVALID_VALUE); return; }
    if (pname == GL_FOG_COLOR)
    {
        jkaState.fogColor[0] = params[0]; jkaState.fogColor[1] = params[1];
        jkaState.fogColor[2] = params[2]; jkaState.fogColor[3] = params[3];
        return;
    }
    jkaGLFogf(pname, params[0]);
}

/* ------------------------------------------------------------------ */
/* TexEnv (§2.6): five classic modes are REAL (programmed as TEV       */
/* stages at draw time in gl_core.c). COMBINE is dead-by-capability:   */
/* log by name + MODULATE fallback (§3.2).                             */
/* ------------------------------------------------------------------ */
void jkaGLTexEnvf(GLenum target, GLenum pname, GLfloat param)
{
    GLenum mode;
    if (target != GL_TEXTURE_ENV) { jkaSetError(GL_INVALID_ENUM); return; }
    if (pname != GL_TEXTURE_ENV_MODE)
    {
        jkaSetError(GL_INVALID_ENUM);
        JKA_LOG_ONCE("jkaGL: TexEnvf unsupported pname 0x%x (GL_TEXTURE_ENV_COLOR is set via jkaGLTexEnvfv)", pname);
        return;
    }
    mode = (GLenum)param;
    switch (mode)
    {
    case GL_MODULATE: case GL_DECAL: case GL_BLEND: case GL_REPLACE: case GL_ADD:
        jkaState.texEnvMode[jkaState.activeUnit] = mode; break;
    case GL_COMBINE:
        jkaGL_Log("jkaGL: TexEnv GL_COMBINE requested on unit %d (combiner path; capability story says it should not happen, scope 3.2) — falling back to MODULATE",
                  jkaState.activeUnit);
        jkaState.texEnvMode[jkaState.activeUnit] = GL_MODULATE;
        break;
    default:
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: TexEnvf invalid mode 0x%x", mode);
        break;
    }
}

/* TexEnvfv (M1 addition): the only route to GL_TEXTURE_ENV_COLOR.
 * rd-vanilla never calls it (its called set uses TexEnvf only), but
 * without it the GL_BLEND TexEnv constant was stuck at the GL default
 * (0,0,0,0). MODE via fv delegates to the f form, per spec. */
void jkaGLTexEnvfv(GLenum target, GLenum pname, const GLfloat *params)
{
    if (target != GL_TEXTURE_ENV) { jkaSetError(GL_INVALID_ENUM); return; }
    if (!params) { jkaSetError(GL_INVALID_VALUE); return; }
    if (pname == GL_TEXTURE_ENV_COLOR)
    {
        jkaState.texEnvColor[jkaState.activeUnit][0] = params[0];
        jkaState.texEnvColor[jkaState.activeUnit][1] = params[1];
        jkaState.texEnvColor[jkaState.activeUnit][2] = params[2];
        jkaState.texEnvColor[jkaState.activeUnit][3] = params[3];
        return;
    }
    if (pname == GL_TEXTURE_ENV_MODE)
    {
        jkaGLTexEnvf(target, pname, params[0]);
        return;
    }
    jkaSetError(GL_INVALID_ENUM);
    JKA_LOG_ONCE("jkaGL: TexEnvfv unsupported pname 0x%x", pname);
}
