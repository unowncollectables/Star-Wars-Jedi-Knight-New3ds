/*
 * jka_gl.h — Jedi Knight 3DS clean-room GL-1.x-subset layer: public API.
 *
 * Written from the OpenGL 1.x specification, the citro3d documentation,
 * and rd-vanilla's measured call profile (phase1/spike-a-gl-scope.md §2).
 * No code from any other GL implementation is used or reproduced; enum
 * numeric values are the published GL specification constants.
 *
 * Every entry point is prefixed jkaGL so our symbols can never collide
 * with a system GL on desktop compile-checks. rd-vanilla reaches these
 * through the retargeted qgl.h (include/qgl.h): #define qglX jkaGLX.
 *
 * Disposition of every entry point (REAL / RECORDED / STUB-LOGGED /
 * DEAD) is tracked in docs/implementation-status.md. Nothing in this
 * layer fails silently: unsupported requests set the GL error flag
 * and/or emit a log line through the log hook (jkaGL_SetLogFn).
 */
#ifndef JKA_GL_H
#define JKA_GL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Types (GL 1.1)                                                      */
/* ------------------------------------------------------------------ */
typedef unsigned int  GLenum;
typedef unsigned char GLboolean;
typedef unsigned int  GLbitfield;
typedef signed char   GLbyte;
typedef short         GLshort;
typedef int           GLint;
typedef int           GLsizei;
typedef unsigned char GLubyte;
typedef unsigned short GLushort;
typedef unsigned int  GLuint;
typedef float         GLfloat;
typedef float         GLclampf;
typedef double        GLdouble;
typedef double        GLclampd;
typedef void          GLvoid;

/* ------------------------------------------------------------------ */
/* Constants (GL specification values)                                 */
/* ------------------------------------------------------------------ */
#define GL_FALSE                0
#define GL_TRUE                 1

#define GL_NONE                 0
#define GL_ZERO                 0
#define GL_ONE                  1

/* primitives */
#define GL_POINTS               0x0000
#define GL_LINES                0x0001
#define GL_LINE_LOOP            0x0002
#define GL_LINE_STRIP           0x0003
#define GL_TRIANGLES            0x0004
#define GL_TRIANGLE_STRIP       0x0005
#define GL_TRIANGLE_FAN         0x0006
#define GL_QUADS                0x0007
#define GL_QUAD_STRIP           0x0008
#define GL_POLYGON              0x0009

/* clear bits */
#define GL_DEPTH_BUFFER_BIT     0x00000100
#define GL_STENCIL_BUFFER_BIT   0x00000400
#define GL_COLOR_BUFFER_BIT     0x00004000

/* enable caps */
#define GL_FOG                  0x0B60
#define GL_TEXTURE_2D           0x0DE1
#define GL_DEPTH_TEST           0x0B71
#define GL_BLEND                0x0BE2
#define GL_ALPHA_TEST           0x0BC0
#define GL_STENCIL_TEST         0x0B90
#define GL_CULL_FACE            0x0B44
#define GL_SCISSOR_TEST         0x0C11
#define GL_POLYGON_OFFSET_FILL  0x8037
#define GL_POLYGON_OFFSET_LINE  0x2A02
#define GL_CLIP_PLANE0          0x3000
#define GL_TEXTURE_RECTANGLE_ARB 0x84F5
#define GL_REGISTER_COMBINERS_NV 0x8522
#define GL_VERTEX_PROGRAM_ARB   0x8620
#define GL_FRAGMENT_PROGRAM_ARB 0x8804

/* client state */
#define GL_VERTEX_ARRAY         0x8074
#define GL_COLOR_ARRAY          0x8076
#define GL_TEXTURE_COORD_ARRAY  0x8078

/* matrix modes */
#define GL_MODELVIEW            0x1700
#define GL_PROJECTION           0x1701
#define GL_TEXTURE              0x1702

/* texture targets / params */
#define GL_TEXTURE_ENV          0x2300
#define GL_TEXTURE_ENV_MODE     0x2200
#define GL_TEXTURE_ENV_COLOR    0x2201
#define GL_TEXTURE_WRAP_S       0x2802
#define GL_TEXTURE_WRAP_T       0x2803
#define GL_TEXTURE_MAG_FILTER   0x2800
#define GL_TEXTURE_MIN_FILTER   0x2801
#define GL_TEXTURE_PRIORITY     0x8066
#define GL_NEAREST              0x2600
#define GL_LINEAR               0x2601
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_LINEAR_MIPMAP_NEAREST  0x2701
#define GL_NEAREST_MIPMAP_LINEAR  0x2702
#define GL_LINEAR_MIPMAP_LINEAR   0x2703
#define GL_CLAMP                0x2900
#define GL_CLAMP_TO_EDGE        0x812F
#define GL_REPEAT               0x2901
#define GL_MIRRORED_REPEAT      0x8370

/* texenv modes */
#define GL_MODULATE             0x2100
#define GL_DECAL                0x2101
#define GL_BLEND                0x0BE2 /* also the cap */
#define GL_REPLACE              0x1E01
#define GL_ADD                  0x0104
#define GL_COMBINE              0x8570

/* pixel formats / types */
#define GL_RGB                  0x1907
#define GL_RGBA                 0x1908
#define GL_ALPHA                0x1906
#define GL_LUMINANCE            0x1909
#define GL_LUMINANCE_ALPHA      0x190A
#define GL_UNSIGNED_BYTE        0x1401
#define GL_UNSIGNED_SHORT       0x1403
#define GL_UNSIGNED_INT         0x1405
#define GL_FLOAT                0x1406
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#define GL_UNSIGNED_SHORT_4_4_4_4 0x8033
#define GL_UNSIGNED_SHORT_5_5_5_1 0x8034

/* blend / depth / alpha / stencil funcs */
#define GL_NEVER                0x0200
#define GL_LESS                 0x0201
#define GL_EQUAL                0x0202
#define GL_LEQUAL               0x0203
#define GL_GREATER              0x0204
#define GL_NOTEQUAL             0x0205
#define GL_GEQUAL               0x0206
#define GL_ALWAYS               0x0207
#define GL_SRC_COLOR            0x0300
#define GL_ONE_MINUS_SRC_COLOR  0x0301
#define GL_SRC_ALPHA            0x0302
#define GL_ONE_MINUS_SRC_ALPHA  0x0303
#define GL_DST_ALPHA            0x0304
#define GL_ONE_MINUS_DST_ALPHA  0x0305
#define GL_DST_COLOR            0x0306
#define GL_ONE_MINUS_DST_COLOR  0x0307
#define GL_SRC_ALPHA_SATURATE   0x0308

/* stencil ops */
#define GL_KEEP                 0x1E00
#define GL_INCR                 0x1E02
#define GL_DECR                 0x1E03
#define GL_INVERT               0x150A
#define GL_INCR_WRAP            0x8507
#define GL_DECR_WRAP            0x8508

/* faces / polygon mode / shade */
#define GL_FRONT                0x0404
#define GL_BACK                 0x0405
#define GL_FRONT_AND_BACK       0x0408
#define GL_CW                   0x0900
#define GL_CCW                  0x0901
#define GL_POINT                0x1B00
#define GL_LINE                 0x1B01
#define GL_FILL                 0x1B02
#define GL_FLAT                 0x1D00
#define GL_SMOOTH               0x1D01

/* fog */
#define GL_FOG_MODE             0x0B65
#define GL_FOG_DENSITY          0x0B62
#define GL_FOG_START            0x0B63
#define GL_FOG_END              0x0B64
#define GL_FOG_COLOR            0x0B66
#define GL_EXP                  0x0800
#define GL_EXP2                 0x0801
#define GL_LINEAR               0x2601 /* also filter */

/* errors */
#define GL_NO_ERROR             0
#define GL_INVALID_ENUM         0x0500
#define GL_INVALID_VALUE        0x0501
#define GL_INVALID_OPERATION    0x0502
#define GL_OUT_OF_MEMORY        0x0505

/* GetString */
#define GL_VENDOR               0x1F00
#define GL_RENDERER             0x1F01
#define GL_VERSION              0x1F02
#define GL_EXTENSIONS           0x1F03

/* Get* queries */
#define GL_MODELVIEW_MATRIX     0x0BA6
#define GL_PROJECTION_MATRIX    0x0BA7
#define GL_MAX_TEXTURE_SIZE     0x0D33
#define GL_MAX_TEXTURE_UNITS_ARB 0x84E2
#define GL_ACTIVE_TEXTURE_ARB   0x84E0
#define GL_CLIENT_ACTIVE_TEXTURE_ARB 0x84E1

/* buffers */
#define GL_FRONT                0x0404
#define GL_BACK                 0x0405
#define GL_BACK_LEFT            0x0402
#define GL_BACK_RIGHT           0x0403

/* multitexture */
#define GL_TEXTURE0_ARB         0x84C0
#define GL_TEXTURE1_ARB         0x84C1
#define GL_TEXTURE2_ARB         0x84C2

/* Calling-convention macros: empty on every platform we target.
 * rd-vanilla uses APIENTRY in the ArrayElement hot-path signatures
 * (it arrives via <GL/gl.h> in the stock build; M0 compile-check F1). */
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef GLAPIENTRY
#define GLAPIENTRY
#endif

/* Constants rd-vanilla uses directly from <GL/gl.h>/glext.h (not via
 * qgl calls) — added per M0 compile-check fault F1, spec values. */
#define GL_RGB5                 0x8050
#define GL_RGB8                 0x8051
#define GL_RGBA4                0x8056
#define GL_RGBA8                0x8058
#define GL_RGBA16               0x805B
#define GL_DEPTH_COMPONENT      0x1902
#define GL_STENCIL_INDEX        0x1901
#define GL_TEXTURE_BORDER_COLOR 0x1004
#define GL_DEPTH_CLEAR_VALUE    0x0B73
#define GL_TEXTURE3_ARB         0x84C3
#define GL_TEXTURE_MAX_ANISOTROPY_EXT     0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#define GL_RGB4_S3TC            0x83A1
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT   0x83F0
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT  0x83F3
/* DEAD-path constants (compile-only; the paths stay dead per §3.2) */
#define GL_PROGRAM_FORMAT_ASCII_ARB   0x8875
#define GL_PROGRAM_ERROR_POSITION_ARB 0x864B
#define GL_PROGRAM_ERROR_STRING_ARB   0x8874
#define GL_NUM_GENERAL_COMBINERS_NV   0x854E
#define GL_COMBINER0_NV         0x8550
#define GL_COMBINER1_NV         0x8551
#define GL_VARIABLE_A_NV        0x8523
#define GL_VARIABLE_B_NV        0x8524
#define GL_VARIABLE_C_NV        0x8525
#define GL_VARIABLE_D_NV        0x8526
#define GL_CONSTANT_COLOR0_NV   0x852A
#define GL_SPARE0_NV            0x852E
#define GL_SPARE1_NV            0x852F
#define GL_DISCARD_NV           0x8530
#define GL_UNSIGNED_IDENTITY_NV 0x8536
#define GL_UNSIGNED_INVERT_NV   0x8537

/* ------------------------------------------------------------------ */
/* Log hook — the layer never writes files itself. The host (engine    */
/* GLimp or a test app) routes these lines wherever its log goes.      */
/* Default: stderr/printf.                                             */
/* ------------------------------------------------------------------ */
typedef void (*jkaGLLogFn)(const char *line);
void jkaGL_SetLogFn(jkaGLLogFn fn);
void jkaGL_Log(const char *fmt, ...); /* internal + host diagnostics */

/* ------------------------------------------------------------------ */
/* State enable / disable (§2.1)                                       */
/* ------------------------------------------------------------------ */
void      jkaGLEnable(GLenum cap);
void      jkaGLDisable(GLenum cap);
GLboolean jkaGLIsEnabled(GLenum cap);

/* ------------------------------------------------------------------ */
/* Immediate mode (§2.2)                                               */
/* ------------------------------------------------------------------ */
void jkaGLBegin(GLenum mode);
void jkaGLEnd(void);
void jkaGLVertex2f(GLfloat x, GLfloat y);
void jkaGLVertex3f(GLfloat x, GLfloat y, GLfloat z);
void jkaGLVertex3fv(const GLfloat *v);
void jkaGLTexCoord2f(GLfloat s, GLfloat t);
void jkaGLTexCoord2fv(const GLfloat *v);
void jkaGLMultiTexCoord2fARB(GLenum target, GLfloat s, GLfloat t);
void jkaGLColor3f(GLfloat r, GLfloat g, GLfloat b);
void jkaGLColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void jkaGLColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a);
void jkaGLColor4ubv(const GLubyte *v);

/* ------------------------------------------------------------------ */
/* Client arrays (§2.3)                                                */
/* ------------------------------------------------------------------ */
void jkaGLEnableClientState(GLenum array);
void jkaGLDisableClientState(GLenum array);
void jkaGLVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);
void jkaGLTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);
void jkaGLColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);
void jkaGLDrawArrays(GLenum mode, GLint first, GLsizei count);
void jkaGLArrayElement(GLint i);
void jkaGLDrawElements(GLenum mode, GLsizei count, GLenum type, const GLvoid *indices);
void jkaGLLockArraysEXT(GLint first, GLsizei count);
void jkaGLUnlockArraysEXT(void);
void jkaGLActiveTextureARB(GLenum texture);
void jkaGLClientActiveTextureARB(GLenum texture);

/* ------------------------------------------------------------------ */
/* Matrices + queries (§2.4)                                           */
/* ------------------------------------------------------------------ */
void jkaGLMatrixMode(GLenum mode);
void jkaGLLoadIdentity(void);
void jkaGLLoadMatrixf(const GLfloat *m);
void jkaGLPushMatrix(void);
void jkaGLPopMatrix(void);
void jkaGLOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar);
void jkaGLTranslatef(GLfloat x, GLfloat y, GLfloat z);
void jkaGLViewport(GLint x, GLint y, GLsizei width, GLsizei height);
void jkaGLDepthRange(GLclampd zNear, GLclampd zFar);
void jkaGLGetFloatv(GLenum pname, GLfloat *params);
void jkaGLGetDoublev(GLenum pname, GLdouble *params);
void jkaGLGetIntegerv(GLenum pname, GLint *params);

/* ------------------------------------------------------------------ */
/* Textures (§2.5)                                                     */
/* ------------------------------------------------------------------ */
void jkaGLBindTexture(GLenum target, GLuint texture);
void jkaGLTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels);
void jkaGLTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels);
void jkaGLCopyTexImage2D(GLenum target, GLint level, GLenum internalformat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border);
void jkaGLCopyTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height);
void jkaGLTexParameteri(GLenum target, GLenum pname, GLint param);
void jkaGLTexParameterf(GLenum target, GLenum pname, GLfloat param);
void jkaGLTexParameterfv(GLenum target, GLenum pname, const GLfloat *params);
void jkaGLTexEnvf(GLenum target, GLenum pname, GLfloat param);
/* TexEnvfv is likewise not in rd-vanilla's called set (it only calls
 * TexEnvf), but GL_TEXTURE_ENV_COLOR cannot be set without it — the
 * GL_BLEND TexEnv constant lives behind this entry point. Layer
 * extension, added at M1; see docs/implementation-status.md. */
void jkaGLTexEnvfv(GLenum target, GLenum pname, const GLfloat *params);
void jkaGLDeleteTextures(GLsizei n, const GLuint *textures);

/* GenTextures is not in rd-vanilla's called set (it manages its own
 * texture numbers), but the smoke build and future tooling need it.
 * Layer extension, clearly ours. */
void jkaGLGenTextures(GLsizei n, GLuint *textures);

/* ------------------------------------------------------------------ */
/* Fixed-function state (§2.6)                                         */
/* ------------------------------------------------------------------ */
void jkaGLBlendFunc(GLenum sfactor, GLenum dfactor);
void jkaGLDepthFunc(GLenum func);
void jkaGLDepthMask(GLboolean flag);
void jkaGLAlphaFunc(GLenum func, GLclampf ref);
void jkaGLStencilFunc(GLenum func, GLint ref, GLuint mask);
void jkaGLStencilOp(GLenum fail, GLenum zfail, GLenum zpass);
void jkaGLStencilOpSeparate(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass);
void jkaGLStencilMask(GLuint mask);
void jkaGLCullFace(GLenum mode);
void jkaGLFrontFace(GLenum mode);
void jkaGLPolygonMode(GLenum face, GLenum mode);
void jkaGLPolygonOffset(GLfloat factor, GLfloat units);
void jkaGLScissor(GLint x, GLint y, GLsizei width, GLsizei height);
void jkaGLColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
void jkaGLShadeModel(GLenum mode);
void jkaGLLineWidth(GLfloat width);
void jkaGLClipPlane(GLenum plane, const GLdouble *equation);
void jkaGLFogf(GLenum pname, GLfloat param);
void jkaGLFogfv(GLenum pname, const GLfloat *params);
void jkaGLFogi(GLenum pname, GLint param);

/* ------------------------------------------------------------------ */
/* Framebuffer / misc (§2.7)                                           */
/* ------------------------------------------------------------------ */
void           jkaGLClear(GLbitfield mask);
void           jkaGLClearColor(GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha);
void           jkaGLClearDepth(GLclampd depth);
void           jkaGLClearStencil(GLint s);
void           jkaGLReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels);
void           jkaGLFinish(void);
GLenum         jkaGLGetError(void);
const GLubyte *jkaGLGetString(GLenum name);
void           jkaGLDrawBuffer(GLenum mode);

/* ------------------------------------------------------------------ */
/* Display lists (§2.8) — fallback disposition                         */
/* ------------------------------------------------------------------ */
GLuint jkaGLGenLists(GLsizei range);
void   jkaGLNewList(GLuint list, GLenum mode);
void   jkaGLEndList(void);
void   jkaGLCallList(GLuint list);
void   jkaGLDeleteLists(GLuint list, GLsizei range);
#define GL_COMPILE              0x1300
#define GL_COMPILE_AND_EXECUTE  0x1301

/* ------------------------------------------------------------------ */
/* DEAD-BY-CAPABILITY set (§3.2): symbols exist only so the linker is  */
/* satisfied if a dead path references them. Each logs once if ever    */
/* called — being called at all means the capability story leaked.     */
/* ------------------------------------------------------------------ */
void jkaGLCombinerInputNV(GLenum stage, GLenum portion, GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage);
void jkaGLFinalCombinerInputNV(GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage);
void jkaGLCombinerOutputNV(GLenum stage, GLenum portion, GLenum abOutput, GLenum cdOutput, GLenum sumOutput, GLenum scale, GLenum bias, GLboolean abDotProduct, GLboolean cdDotProduct, GLboolean muxSum);
void jkaGLCombinerParameteriNV(GLenum pname, GLint param);
void jkaGLCombinerParameterfvNV(GLenum pname, const GLfloat *params);
void jkaGLBindProgramARB(GLenum target, GLuint program);
void jkaGLProgramStringARB(GLenum target, GLenum format, GLsizei len, const GLvoid *string);
void jkaGLGenProgramsARB(GLsizei n, GLuint *programs);
void jkaGLDeleteProgramsARB(GLsizei n, const GLuint *programs);
void jkaGLProgramEnvParameter4fARB(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w);
/* Rest of the ARB program family (Build 8): leak-logging stubs so any
 * reference from any renderer TU links here and names itself, instead
 * of being reachable only through tr_init.cpp's never-loaded pointer
 * variables. All dead-by-capability (scope 3.2). */
void jkaGLProgramEnvParameter4dARB(GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w);
void jkaGLProgramEnvParameter4dvARB(GLenum target, GLuint index, const GLdouble *params);
void jkaGLProgramEnvParameter4fvARB(GLenum target, GLuint index, const GLfloat *params);
void jkaGLProgramLocalParameter4dARB(GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w);
void jkaGLProgramLocalParameter4dvARB(GLenum target, GLuint index, const GLdouble *params);
void jkaGLProgramLocalParameter4fARB(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w);
void jkaGLProgramLocalParameter4fvARB(GLenum target, GLuint index, const GLfloat *params);
void jkaGLGetProgramEnvParameterdvARB(GLenum target, GLuint index, GLdouble *params);
void jkaGLGetProgramEnvParameterfvARB(GLenum target, GLuint index, GLfloat *params);
void jkaGLGetProgramLocalParameterdvARB(GLenum target, GLuint index, GLdouble *params);
void jkaGLGetProgramLocalParameterfvARB(GLenum target, GLuint index, GLfloat *params);
void jkaGLGetProgramivARB(GLenum target, GLenum pname, GLint *params);
void jkaGLGetProgramStringARB(GLenum target, GLenum pname, GLvoid *string);
GLboolean jkaGLIsProgramARB(GLuint program);

#ifdef __cplusplus
}
#endif

#endif /* JKA_GL_H */
