/* M4 error bridge — renderer side. Compiled -fno-exceptions -fno-rtti
 * (renderer-side flags, see Makefile): callable from the renderer's
 * world, never throws, no allocation, no objects with destructors.
 * Design: phase2/night-shift-m4-errorbridge.md §3. */
#include "error_bridge.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../source/harness_log.h"

EBRecord	g_ebRecord;
jmp_buf		g_ebJump;
bool		g_ebArmed = false;
bool		g_ebDispatching = false;
static unsigned g_ebSeq = 0;

/* Sys_Error is the platform noreturn (sys_3ds.cpp). Declared here to
 * keep this TU free of engine headers. */
void Sys_Error(const char *error, ...); /* C++ linkage, as in sys_public.h */

void EB_RendererError(int errorLevel, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(g_ebRecord.msg, sizeof(g_ebRecord.msg), fmt, ap);
	va_end(ap);

	g_ebRecord.code = errorLevel;
	g_ebRecord.origin = EB_ORIGIN_RENDERER_REFIMPORT;
	g_ebRecord.seq = ++g_ebSeq;

	/* R5 log-first: the record hits the SD log before any jump, so a
	 * failure inside dispatch still leaves the renderer error. */
	HLog("EB-ERROR seq=%u code=%d origin=renderer-refimport: %s",
		 g_ebRecord.seq, g_ebRecord.code, g_ebRecord.msg);

	if (g_ebDispatching) {
		/* Mirror of com_errorEntered: an error arrived while the pad
		 * was re-dispatching one. Never longjmp into a consuming pad,
		 * never overwrite the record being dispatched. */
		HLog("EB recursive error (while dispatching seq=%u)", g_ebRecord.seq);
		Sys_Error("EB recursive error after: %s", g_ebRecord.msg);
		/* Sys_Error is noreturn */
	}
	if (g_ebArmed) {
		longjmp(g_ebJump, 1);
		/* noreturn */
	}
	/* No pad armed (shutdown paths, Sys_Error handling): the harness
	 * RiDie fallback with Sys_Error in place of abort(). The slot
	 * never returns (R2). */
	HLog("EB-ERROR (no pad armed) — falling back to Sys_Error");
	Sys_Error("%s", g_ebRecord.msg);
	/* noreturn */
}
