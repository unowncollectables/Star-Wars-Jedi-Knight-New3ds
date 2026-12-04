/*
 * gl_stubs.c — entry points whose honest disposition this pass is a
 * logged stub, plus the DEAD-BY-CAPABILITY set. House rule: no silent
 * no-ops — every stub here logs once by name.
 *
 * Display lists (audit §2f, FINAL disposition, not a placeholder):
 * the only list rd-vanilla ever compiles is the NV-combiner glow list
 * in tr_arb.cpp, which is dead under our capability story; the other
 * two CallList sites replay that same glow list and a never-fed stub
 * (RB_SurfaceDisplayList, whose listNum is never assigned). Record/
 * replay was CUT by the M0 audit — log-once no-ops are the correct
 * final implementation.
 */
#include "jka_gl_internal.h"

/* ------------------------------------------------------------------ */
/* Display lists (§2.8 as amended by audit §2f)                        */
/* ------------------------------------------------------------------ */
static GLuint jkaListBase = 1;

GLuint jkaGLGenLists(GLsizei range)
{
    GLuint base;
    if (range < 0) { jkaSetError(GL_INVALID_VALUE); return 0; }
    JKA_LOG_ONCE("jkaGL: GenLists: display lists are log-once no-ops in this layer (audit 2f: the only list ever compiled is the dead NV-combiner glow list)");
    base = jkaListBase;
    jkaListBase += (GLuint)range;
    return base;
}

void jkaGLNewList(GLuint list, GLenum mode)
{
    (void)list; (void)mode;
    JKA_LOG_ONCE("jkaGL: NewList: no-op (display lists cut by audit 2f; only the dead glow combiner list is ever compiled)");
}

void jkaGLEndList(void)
{
    JKA_LOG_ONCE("jkaGL: EndList: no-op (display lists cut by audit 2f)");
}

void jkaGLCallList(GLuint list)
{
    (void)list;
    JKA_LOG_ONCE("jkaGL: CallList: no-op (audit 2f: sites replay the dead glow list or a never-fed stub surface)");
}

void jkaGLDeleteLists(GLuint list, GLsizei range)
{
    (void)list; (void)range;
    JKA_LOG_ONCE("jkaGL: DeleteLists: no-op (display lists cut by audit 2f)");
}

/* ------------------------------------------------------------------ */
/* ReadPixels (§2.7): real readback is M4 work (cost-flagged). This    */
/* pass: log-once stub; the destination is zero-filled so callers      */
/* (screenshot / save-thumbnail paths) get defined data, never garbage.*/
/* ------------------------------------------------------------------ */
void jkaGLReadPixels(GLint x, GLint y, GLsizei width, GLsizei height,
                     GLenum format, GLenum type, GLvoid *pixels)
{
    (void)x; (void)y;
    JKA_LOG_ONCE("jkaGL: ReadPixels: STUB (M4) — framebuffer readback not implemented this pass; destination zero-filled");
    if (pixels && width > 0 && height > 0 && type == GL_UNSIGNED_BYTE)
    {
        int bpp;
        switch (format)
        {
        case GL_RGBA: bpp = 4; break;
        case GL_RGB: bpp = 3; break;
        case GL_LUMINANCE_ALPHA: bpp = 2; break;
        case GL_ALPHA: case GL_LUMINANCE: bpp = 1; break;
        default: bpp = 4; break;
        }
        memset(pixels, 0, (size_t)width * (size_t)height * bpp);
    }
}

/* ------------------------------------------------------------------ */
/* CopyTex* (§2.5): framebuffer-to-texture copies are M4 work.         */
/* TexSubImage2D (§2.5): tiled sub-uploads are M4 (videomap hookup).   */
/* All stub-logged with call counters.                                 */
/* ------------------------------------------------------------------ */
static unsigned jkaTexSubCount, jkaCopyTexCount, jkaCopyTexSubCount;

void jkaGLTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,
                        GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels)
{
    (void)target; (void)level; (void)xoffset; (void)yoffset;
    (void)width; (void)height; (void)format; (void)type; (void)pixels;
    jkaTexSubCount++;
    JKA_LOG_ONCE("jkaGL: TexSubImage2D: STUB-LOGGED (M4, videomap/RoQ hookup); sub-upload dropped, counted");
}

void jkaGLCopyTexImage2D(GLenum target, GLint level, GLenum internalformat,
                         GLint x, GLint y, GLsizei width, GLsizei height, GLint border)
{
    (void)target; (void)level; (void)internalformat; (void)x; (void)y;
    (void)width; (void)height; (void)border;
    jkaCopyTexCount++;
    JKA_LOG_ONCE("jkaGL: CopyTexImage2D: STUB-LOGGED (M4); framebuffer-to-texture copy dropped, counted");
}

void jkaGLCopyTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,
                            GLint x, GLint y, GLsizei width, GLsizei height)
{
    (void)target; (void)level; (void)xoffset; (void)yoffset;
    (void)x; (void)y; (void)width; (void)height;
    jkaCopyTexSubCount++;
    JKA_LOG_ONCE("jkaGL: CopyTexSubImage2D: STUB-LOGGED (M4); framebuffer-to-texture copy dropped, counted");
}

/* ------------------------------------------------------------------ */
/* ClipPlane (§2.1 + audit §2d): the single site is the PORTAL view    */
/* clip in RB_BeginDrawingView (backEnd.viewParms.isPortal). No        */
/* substitute exists in this layer and PICA200 has no user clip        */
/* planes. The equation is recorded; the fallback is a logged no-op,   */
/* flagged as a real future item that stands or falls with portal      */
/* view rendering — it must not silently accompany live portal views.  */
/* ------------------------------------------------------------------ */
void jkaGLClipPlane(GLenum plane, const GLdouble *equation)
{
    if (plane != GL_CLIP_PLANE0)
    {
        jkaSetError(GL_INVALID_ENUM);
        jkaGL_Log("jkaGL: ClipPlane unsupported plane 0x%x (only GL_CLIP_PLANE0 exists in rd-vanilla's usage)", plane);
        return;
    }
    if (equation)
    {
        jkaState.clipPlaneEq[0] = equation[0]; jkaState.clipPlaneEq[1] = equation[1];
        jkaState.clipPlaneEq[2] = equation[2]; jkaState.clipPlaneEq[3] = equation[3];
    }
    JKA_LOG_ONCE("jkaGL: ClipPlane(GL_CLIP_PLANE0): recorded, NOT applied — this is the portal-view clip (audit 2d); no shader-side clip exists yet, flagged as a portal-rendering item");
}

/* ------------------------------------------------------------------ */
/* DrawBuffer (§2.7): REAL disposition is record + log once — front/   */
/* back selection collapses to the single citro3d target.             */
/* ------------------------------------------------------------------ */
void jkaGLDrawBuffer(GLenum mode)
{
    jkaState.drawBuffer = mode;
    JKA_LOG_ONCE("jkaGL: DrawBuffer(0x%x): recorded; collapses to the single citro3d render target", mode);
}

/* ------------------------------------------------------------------ */
/* DEAD-BY-CAPABILITY set (§3.2): link-satisfying only. Each logs      */
/* once if ever called — being called at all means the capability      */
/* story leaked (the glow gate should have kept these unreachable).    */
/* ------------------------------------------------------------------ */
void jkaGLCombinerInputNV(GLenum stage, GLenum portion, GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage)
{
    (void)stage; (void)portion; (void)variable; (void)input; (void)mapping; (void)componentUsage;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: CombinerInputNV called — NV register combiners are dead-by-capability (scope 3.2)");
}
void jkaGLFinalCombinerInputNV(GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage)
{
    (void)variable; (void)input; (void)mapping; (void)componentUsage;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: FinalCombinerInputNV called — dead-by-capability (scope 3.2)");
}
void jkaGLCombinerOutputNV(GLenum stage, GLenum portion, GLenum abOutput, GLenum cdOutput, GLenum sumOutput, GLenum scale, GLenum bias, GLboolean abDotProduct, GLboolean cdDotProduct, GLboolean muxSum)
{
    (void)stage; (void)portion; (void)abOutput; (void)cdOutput; (void)sumOutput;
    (void)scale; (void)bias; (void)abDotProduct; (void)cdDotProduct; (void)muxSum;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: CombinerOutputNV called — dead-by-capability (scope 3.2)");
}
void jkaGLCombinerParameteriNV(GLenum pname, GLint param)
{
    (void)pname; (void)param;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: CombinerParameteriNV called — dead-by-capability (scope 3.2)");
}
void jkaGLCombinerParameterfvNV(GLenum pname, const GLfloat *params)
{
    (void)pname; (void)params;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: CombinerParameterfvNV called — dead-by-capability (scope 3.2)");
}
void jkaGLBindProgramARB(GLenum target, GLuint program)
{
    (void)target; (void)program;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: BindProgramARB called — ARB programs are dead-by-capability (scope 3.2)");
}
void jkaGLProgramStringARB(GLenum target, GLenum format, GLsizei len, const GLvoid *string)
{
    (void)target; (void)format; (void)len; (void)string;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramStringARB called — dead-by-capability (scope 3.2)");
}
void jkaGLGenProgramsARB(GLsizei n, GLuint *programs)
{
    (void)n; (void)programs;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GenProgramsARB called — dead-by-capability (scope 3.2)");
}
void jkaGLDeleteProgramsARB(GLsizei n, const GLuint *programs)
{
    (void)n; (void)programs;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: DeleteProgramsARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramEnvParameter4fARB(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w)
{
    (void)target; (void)index; (void)x; (void)y; (void)z; (void)w;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramEnvParameter4fARB called — dead-by-capability (scope 3.2)");
}

/* Rest of the ARB program family (Build 8): same disposition — each
 * logs once if ever called, so a recurrence through ANY entry point
 * names itself in the log. Get* variants write defined zeroes (and
 * GetProgramStringARB an empty string) so callers never read garbage;
 * IsProgramARB honestly answers GL_FALSE — no program objects exist. */
void jkaGLProgramEnvParameter4dARB(GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w)
{
    (void)target; (void)index; (void)x; (void)y; (void)z; (void)w;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramEnvParameter4dARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramEnvParameter4dvARB(GLenum target, GLuint index, const GLdouble *params)
{
    (void)target; (void)index; (void)params;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramEnvParameter4dvARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramEnvParameter4fvARB(GLenum target, GLuint index, const GLfloat *params)
{
    (void)target; (void)index; (void)params;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramEnvParameter4fvARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramLocalParameter4dARB(GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w)
{
    (void)target; (void)index; (void)x; (void)y; (void)z; (void)w;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramLocalParameter4dARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramLocalParameter4dvARB(GLenum target, GLuint index, const GLdouble *params)
{
    (void)target; (void)index; (void)params;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramLocalParameter4dvARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramLocalParameter4fARB(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w)
{
    (void)target; (void)index; (void)x; (void)y; (void)z; (void)w;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramLocalParameter4fARB called — dead-by-capability (scope 3.2)");
}
void jkaGLProgramLocalParameter4fvARB(GLenum target, GLuint index, const GLfloat *params)
{
    (void)target; (void)index; (void)params;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: ProgramLocalParameter4fvARB called — dead-by-capability (scope 3.2)");
}
void jkaGLGetProgramEnvParameterdvARB(GLenum target, GLuint index, GLdouble *params)
{
    (void)target; (void)index;
    if (params) { params[0] = 0.0; params[1] = 0.0; params[2] = 0.0; params[3] = 0.0; }
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GetProgramEnvParameterdvARB called — dead-by-capability (scope 3.2); returning zeroes");
}
void jkaGLGetProgramEnvParameterfvARB(GLenum target, GLuint index, GLfloat *params)
{
    (void)target; (void)index;
    if (params) { params[0] = 0.0f; params[1] = 0.0f; params[2] = 0.0f; params[3] = 0.0f; }
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GetProgramEnvParameterfvARB called — dead-by-capability (scope 3.2); returning zeroes");
}
void jkaGLGetProgramLocalParameterdvARB(GLenum target, GLuint index, GLdouble *params)
{
    (void)target; (void)index;
    if (params) { params[0] = 0.0; params[1] = 0.0; params[2] = 0.0; params[3] = 0.0; }
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GetProgramLocalParameterdvARB called — dead-by-capability (scope 3.2); returning zeroes");
}
void jkaGLGetProgramLocalParameterfvARB(GLenum target, GLuint index, GLfloat *params)
{
    (void)target; (void)index;
    if (params) { params[0] = 0.0f; params[1] = 0.0f; params[2] = 0.0f; params[3] = 0.0f; }
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GetProgramLocalParameterfvARB called — dead-by-capability (scope 3.2); returning zeroes");
}
void jkaGLGetProgramivARB(GLenum target, GLenum pname, GLint *params)
{
    (void)target; (void)pname;
    if (params) params[0] = 0;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GetProgramivARB called — dead-by-capability (scope 3.2); returning 0");
}
void jkaGLGetProgramStringARB(GLenum target, GLenum pname, GLvoid *string)
{
    (void)target; (void)pname;
    if (string) ((char *)string)[0] = '\0';
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: GetProgramStringARB called — dead-by-capability (scope 3.2); returning empty string");
}
GLboolean jkaGLIsProgramARB(GLuint program)
{
    (void)program;
    JKA_LOG_ONCE("jkaGL: CAPABILITY LEAK: IsProgramARB called — dead-by-capability (scope 3.2); no program objects exist");
    return GL_FALSE;
}
