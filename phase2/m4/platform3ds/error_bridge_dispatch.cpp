/* M4 error bridge — dispatch TU. Compiled WITH exceptions (client-side
 * flags): the call to the real Com_Error below is an ordinary
 * client-stack call, so its throw (ERR_DROP / ERR_DISCONNECT) unwinds
 * only through exception-enabled frames into the catch (int) of the
 * Com_Init / Com_Frame try whose pad landed us here.
 * Design: phase2/night-shift-m4-errorbridge.md §3.3. */
#include "error_bridge.h"

/* The real client error entry point (code/qcommon/common.cpp). */
void Com_Error(int code, const char *fmt, ...); /* C++ linkage, as in qcommon.h */

void EB_DispatchPending(void) {
	g_ebDispatching = true;
	/* R4 verbatim: the recorded message is data, never a format string.
	 * Noreturn on all paths: Com_Error throws for DROP/DISCONNECT and
	 * exits via Sys_Error for FATAL. g_ebDispatching is cleared by the
	 * catch (int) bodies in common.cpp (M4 PATCH EB, rule R6). */
	Com_Error(g_ebRecord.code, "%s", g_ebRecord.msg);
}
