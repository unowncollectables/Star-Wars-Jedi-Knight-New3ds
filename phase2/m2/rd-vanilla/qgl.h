/*
 * qgl.h — RETARGETED for the Jedi Knight 3DS clean-room GL layer.
 *
 * This file replaces rd-vanilla's stock qgl.h in a port build tree.
 * Every qgl* macro the renderer uses now resolves to OUR entry points
 * (jka_gl.h). rd-vanilla's sources are otherwise unmodified — this
 * header is the entire seam (spike-a-gl-scope.md §1.3).
 *
 * The stock qgl.h mapped qglX -> glX (system GL). Here qglX -> jkaGLX.
 * Extension procs that rd-vanilla loads dynamically in the stock build
 * (ARB multitexture, EXT compiled vertex array) are direct calls into
 * the layer: we implement both units and the lock semantics ourselves.
 * The NV-combiner / ARB-program set maps to the layer's DEAD set
 * (jka_gl.h) — link-satisfying, log-once, never reached under our
 * capability story (scope §3.2).
 */
#ifndef JKA_QGL_H
#define JKA_QGL_H

#include "jka_gl.h"

#define qglAlphaFunc            jkaGLAlphaFunc
#define qglArrayElement         jkaGLArrayElement
#define qglBegin                jkaGLBegin
#define qglBindTexture          jkaGLBindTexture
#define qglBlendFunc            jkaGLBlendFunc
#define qglCallList             jkaGLCallList
#define qglClear                jkaGLClear
#define qglClearColor           jkaGLClearColor
#define qglClearDepth           jkaGLClearDepth
#define qglClearStencil         jkaGLClearStencil
#define qglClipPlane            jkaGLClipPlane
#define qglColor3f              jkaGLColor3f
#define qglColor4f              jkaGLColor4f
#define qglColor4ub             jkaGLColor4ub
#define qglColor4ubv            jkaGLColor4ubv
#define qglColorMask            jkaGLColorMask
#define qglColorPointer         jkaGLColorPointer
#define qglCopyTexImage2D       jkaGLCopyTexImage2D
#define qglCopyTexSubImage2D    jkaGLCopyTexSubImage2D
#define qglCullFace             jkaGLCullFace
#define qglDeleteLists          jkaGLDeleteLists
#define qglDeleteTextures       jkaGLDeleteTextures
#define qglDepthFunc            jkaGLDepthFunc
#define qglDepthMask            jkaGLDepthMask
#define qglDepthRange           jkaGLDepthRange
#define qglDisable              jkaGLDisable
#define qglDisableClientState   jkaGLDisableClientState
#define qglDrawArrays           jkaGLDrawArrays
#define qglDrawBuffer           jkaGLDrawBuffer
#define qglDrawElements         jkaGLDrawElements
#define qglEnable               jkaGLEnable
#define qglEnableClientState    jkaGLEnableClientState
#define qglEnd                  jkaGLEnd
#define qglEndList              jkaGLEndList
#define qglFinish               jkaGLFinish
#define qglFogf                 jkaGLFogf
#define qglFogfv                jkaGLFogfv
#define qglFogi                 jkaGLFogi
#define qglGenLists             jkaGLGenLists
#define qglGetDoublev           jkaGLGetDoublev
#define qglGetError             jkaGLGetError
#define qglGetFloatv            jkaGLGetFloatv
#define qglGetIntegerv          jkaGLGetIntegerv
#define qglGetString            jkaGLGetString
#define qglIsEnabled            jkaGLIsEnabled
#define qglLineWidth            jkaGLLineWidth
#define qglLoadIdentity         jkaGLLoadIdentity
#define qglLoadMatrixf          jkaGLLoadMatrixf
#define qglMatrixMode           jkaGLMatrixMode
#define qglNewList              jkaGLNewList
#define qglOrtho                jkaGLOrtho
#define qglPolygonMode          jkaGLPolygonMode
#define qglPolygonOffset        jkaGLPolygonOffset
#define qglPopMatrix              jkaGLPopMatrix
#define qglPushMatrix             jkaGLPushMatrix
#define qglReadPixels           jkaGLReadPixels
#define qglScissor              jkaGLScissor
#define qglShadeModel           jkaGLShadeModel
#define qglStencilFunc          jkaGLStencilFunc
#define qglStencilMask          jkaGLStencilMask
#define qglStencilOp            jkaGLStencilOp
#define qglStencilOpSeparate    jkaGLStencilOpSeparate
#define qglTexCoord2f           jkaGLTexCoord2f
#define qglTexCoord2fv          jkaGLTexCoord2fv
#define qglTexCoordPointer      jkaGLTexCoordPointer
#define qglTexEnvf              jkaGLTexEnvf
#define qglTexImage2D           jkaGLTexImage2D
#define qglTexParameterf        jkaGLTexParameterf
#define qglTexParameterfv       jkaGLTexParameterfv
#define qglTexParameteri        jkaGLTexParameteri
#define qglTexSubImage2D        jkaGLTexSubImage2D
#define qglTranslatef           jkaGLTranslatef
#define qglVertex2f             jkaGLVertex2f
#define qglVertex3f             jkaGLVertex3f
#define qglVertex3fv            jkaGLVertex3fv
#define qglVertexPointer        jkaGLVertexPointer
#define qglViewport             jkaGLViewport

/* ARB multitexture / EXT compiled vertex array — implemented by the
 * layer as direct entry points (2 real texture units; §2.3/§2.5). */
#define qglActiveTextureARB        jkaGLActiveTextureARB
#define qglClientActiveTextureARB  jkaGLClientActiveTextureARB
#define qglMultiTexCoord2fARB      jkaGLMultiTexCoord2fARB
#define qglLockArraysEXT           jkaGLLockArraysEXT
#define qglUnlockArraysEXT         jkaGLUnlockArraysEXT

/* DEAD-BY-CAPABILITY (§3.2): NV register combiners + ARB programs.
 * Mapped so a stray reference still links; each logs once if called. */
#define qglCombinerInputNV            jkaGLCombinerInputNV
#define qglFinalCombinerInputNV       jkaGLFinalCombinerInputNV
#define qglCombinerOutputNV           jkaGLCombinerOutputNV
#define qglCombinerParameteriNV       jkaGLCombinerParameteriNV
#define qglCombinerParameterfvNV      jkaGLCombinerParameterfvNV
#define qglBindProgramARB             jkaGLBindProgramARB
#define qglProgramStringARB           jkaGLProgramStringARB
#define qglGenProgramsARB             jkaGLGenProgramsARB
#define qglDeleteProgramsARB          jkaGLDeleteProgramsARB
#define qglProgramEnvParameter4fARB   jkaGLProgramEnvParameter4fARB
/* Rest of the ARB program family (Build 8): mapped to the layer's
 * leak-logging stubs so a reference from ANY TU names itself in the
 * log. tr_init.cpp #undefs every one of these (M2 PATCH 01) and uses
 * its own pointer variables, which stay NULL — the honest verdict. */
#define qglProgramEnvParameter4dARB     jkaGLProgramEnvParameter4dARB
#define qglProgramEnvParameter4dvARB    jkaGLProgramEnvParameter4dvARB
#define qglProgramEnvParameter4fvARB    jkaGLProgramEnvParameter4fvARB
#define qglProgramLocalParameter4dARB   jkaGLProgramLocalParameter4dARB
#define qglProgramLocalParameter4dvARB  jkaGLProgramLocalParameter4dvARB
#define qglProgramLocalParameter4fARB   jkaGLProgramLocalParameter4fARB
#define qglProgramLocalParameter4fvARB  jkaGLProgramLocalParameter4fvARB
#define qglGetProgramEnvParameterdvARB  jkaGLGetProgramEnvParameterdvARB
#define qglGetProgramEnvParameterfvARB  jkaGLGetProgramEnvParameterfvARB
#define qglGetProgramLocalParameterdvARB jkaGLGetProgramLocalParameterdvARB
#define qglGetProgramLocalParameterfvARB jkaGLGetProgramLocalParameterfvARB
#define qglGetProgramivARB              jkaGLGetProgramivARB
#define qglGetProgramStringARB          jkaGLGetProgramStringARB
#define qglIsProgramARB                 jkaGLIsProgramARB

#endif /* JKA_QGL_H */
