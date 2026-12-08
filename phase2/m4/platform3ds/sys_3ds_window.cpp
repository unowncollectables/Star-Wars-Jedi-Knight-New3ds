/* M4 platform3ds — window/GL seam (scope §1.4d, satisfied seam S2):
 * WIN_* over the clean-room GL layer, semantics copied from the M2
 * harness's proven ri.cpp implementations (RiWINInit/RiWINPresent/
 * RiWINSetGamma/RiGLGetProcAddress/RiGLExtensionSupported).
 * WIN_Init also brings input up, exactly where sdl_window.cpp called
 * IN_Init (sdl_window.cpp:778). */
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "sys/sys_public.h"
#include "sys/sys_local.h" /* IN_Init / IN_Shutdown decls */
#include "../rd-common/tr_public.h" /* full glconfig_t definition */

#include "jka_gl.h"
#include "jka_gl_platform.h"
#include "jka_witness.h" /* M5B12: THE WITNESS swap stamps (wp 4-5) */
#include "../source/harness_log.h"

/* Frame discipline: the harness loop called jkaGL_PlatformBeginFrame
 * once per frame before RenderScene. The client has no such external
 * loop hook, so WIN_Present owns the pairing: present the finished
 * frame, then immediately open the next one — the client's GL calls
 * for frame N+1 (RE_BeginFrame onward) always land inside a begun
 * citro3d frame. The very first present (R_Init splash, tr_init.cpp)
 * opens a frame first since none is in flight yet.
 *
 * M4-4 (registry class 13): the layer's begin is now idempotent and
 * return-tested (gl_core.c jkaBackend_BeginFrame), so this is a
 * SINGLE begin after the present. M4-1..M4-3 issued a second,
 * deliberate begin inside the already-open frame (mirroring the
 * LoadScreen interleave that Azahar's present path seemed to need);
 * that re-entrant call depended on the layer discarding
 * C3D_FrameBegin's FALSE return — Sam's queue-accumulation shape —
 * and is removed. LoadScreen's begin/present/begin interleave is
 * unaffected in effect: its re-entrant begins are now well-defined
 * no-ops when a frame is already open. */
static int s_presentCount = 0;
static bool s_frameBegun = false;

window_t WIN_Init(const windowDesc_t *desc, glconfig_t *glConfig) {
	glConfig->vidWidth = 400;
	glConfig->vidHeight = 240;
	glConfig->colorBits = 32;
	glConfig->depthBits = 24;
	glConfig->stencilBits = 8;
	glConfig->displayFrequency = 60;
	glConfig->isFullscreen = qtrue;
	glConfig->stereoEnabled = qfalse;
	glConfig->deviceSupportsGamma = qfalse;
	glConfig->textureCompression = TC_NONE;
	glConfig->textureEnvAddAvailable = qfalse; /* GLimp_InitExtensions sets it from our extension string */
	glConfig->textureFilterAnisotropicAvailable = qfalse;
	glConfig->clampToEdgeAvailable = qfalse;    /* GLimp_InitExtensions sets it */
	glConfig->maxTextureSize = 0;               /* renderer queries GL itself */
	glConfig->maxActiveTextures = 0;
	window_t win;
	win.handle = NULL;
	win.api = desc ? desc->api : GRAPHICS_API_OPENGL;
	HLog("WIN_Init: 400x240 color32 depth24 stencil8 (jkaGL layer, M4)");
	IN_Init(&win);
	return win;
}

void WIN_Present(window_t *window) {
	(void)window;
	if (!s_frameBegun) jkaGL_PlatformBeginFrame(); /* R_Init splash path */
	JKWitnessStamp(JK_WP_SWAP_CALL); /* M5B12 witness wp 4 */
	jkaGL_PlatformPresent(0);
	JKWitnessStamp(JK_WP_SWAP_RET); /* M5B12 witness wp 5 */
	s_presentCount++;
	jkaGL_PlatformBeginFrame(); /* open the next frame (single begin — M4-4 class 13) */
	s_frameBegun = true;
}

void WIN_SetGamma(glconfig_t *glConfig, byte red[256], byte green[256], byte blue[256]) {
	(void)glConfig; (void)red; (void)green; (void)blue;
	static bool logged = false;
	if (!logged) { logged = true; HLog("WIN_SetGamma: no-op (no hw gamma on this target)"); }
}

void WIN_Shutdown(void) {
	IN_Shutdown();
	HLog("WIN_Shutdown: presents=%d; GL layer shutdown is owned by the host", s_presentCount);
}

void *WIN_GL_GetProcAddress(const char *name) {
	struct ProcEntry { const char *name; void *fn; };
	static const ProcEntry procs[] = {
		{"glActiveTextureARB", (void *)jkaGLActiveTextureARB},
		{"glClientActiveTextureARB", (void *)jkaGLClientActiveTextureARB},
		{"glMultiTexCoord2fARB", (void *)jkaGLMultiTexCoord2fARB},
		{"glStencilOpSeparate", (void *)jkaGLStencilOpSeparate},
		{"glLockArraysEXT", (void *)jkaGLLockArraysEXT},
		{"glUnlockArraysEXT", (void *)jkaGLUnlockArraysEXT},
	};
	for (size_t i = 0; i < sizeof(procs) / sizeof(procs[0]); i++) {
		if (strcmp(name, procs[i].name) == 0) return procs[i].fn;
	}
	return NULL;
}

qboolean WIN_GL_ExtensionSupported(const char *extension) {
	/* Exactly what the layer advertises (see ri.cpp, Build 13 note
	 * on GL_EXT_compiled_vertex_array). */
	static const char *supported[] = {
		"GL_ARB_multitexture",
		"GL_EXT_texture_env_add",
		"GL_EXT_compiled_vertex_array",
	};
	for (size_t i = 0; i < sizeof(supported) / sizeof(supported[0]); i++) {
		if (strcmp(extension, supported[i]) == 0) return qtrue;
	}
	return qfalse;
}
