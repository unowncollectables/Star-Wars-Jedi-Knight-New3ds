/* Force-included platform prefix for the M2 renderer build.
 * q_platform.h (shared/qcommon) has no arm-none-eabi branch; its
 * catch-alls only require these macros to be defined. Values are the
 * honest ones for this target: New 3DS, ARMv6K, little-endian. */
#ifndef M4_PREFIX_H
#define M4_PREFIX_H
#define OS_STRING "3ds"
#define ARCH_STRING "armv6k"
#define DLL_EXT ".dll"
#define QINLINE inline
#define PATH_SEP '/'
#define Q3_LITTLE_ENDIAN
#endif

/* Additions surfaced by the M2 compile sweep (values are the upstream
 * ones, cited per line):
 * DEFAULT_MINS_2  — game/bg_public.h:51 (-24)
 * GL_STACK_OVERFLOW / GL_STACK_UNDERFLOW / GL_PACK_ALIGNMENT — core
 * GL 1.1 spec constants (0x0503 / 0x0504 / 0x0D05) that jka_gl.h does
 * not yet name (implementation-status.md, header problem #2). */
#define DEFAULT_MINS_2 (-24)
#define GL_STACK_OVERFLOW 0x0503
#define GL_STACK_UNDERFLOW 0x0504
#define GL_PACK_ALIGNMENT 0x0D05
