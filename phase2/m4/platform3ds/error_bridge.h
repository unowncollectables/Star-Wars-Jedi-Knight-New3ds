/* M4 error bridge — renderer ri.Error -> client Com_Error transport.
 * Design: phase2/night-shift-m4-errorbridge.md (host-proven, PASS).
 *
 * The renderer's Error slot NEVER gets Com_Error directly: a renderer
 * ERR_DROP throw would have to unwind through -fno-exceptions renderer
 * frames (undefined; in practice terminate() with the message lost).
 * Instead EB_RendererError records (code, msg) and longjmps to a pad
 * inside Com_Init's / Com_Frame's own try scope, where the pad
 * re-dispatches through the real Com_Error on a clean client stack.
 * No C++ exception ever crosses a renderer frame; all Com_Error
 * policy (escalation, recursion guard, cvar, shutdown) is preserved
 * because the real Com_Error still runs — one stack-hop later.
 */
#ifndef M4_ERROR_BRIDGE_H
#define M4_ERROR_BRIDGE_H

#include <setjmp.h>

enum EBOrigin {
	EB_ORIGIN_NONE = 0,
	EB_ORIGIN_RENDERER_REFIMPORT = 1
};

struct EBRecord {
	int			code;		/* ERR_FATAL / ERR_DROP / ERR_DISCONNECT, verbatim */
	char		msg[1024];	/* formatted message; 1024 = tr_subs' own buffer size */
	int			origin;		/* EB_ORIGIN_* */
	unsigned	seq;		/* ++ per error */
};

extern EBRecord	g_ebRecord;
extern jmp_buf	g_ebJump;
extern bool		g_ebArmed;
extern bool		g_ebDispatching;

/* The refimport Error slot function. NORETURN on every path:
 * longjmp when a pad is armed, Sys_Error fallback when none is. */
void EB_RendererError(int errorLevel, const char *fmt, ...);

/* Dispatch TU (exceptions enabled): calls the real Com_Error with the
 * recorded (code, msg). Noreturn on all paths (throw or Sys_Error). */
void EB_DispatchPending(void);

/* Landing pad: textually inside Com_Init's / Com_Frame's try scope in
 * common.cpp (setjmp must live in the surviving frame). On landing,
 * re-dispatch through the real Com_Error — still inside the try, so
 * DROP/DISCONNECT throws are caught by the same catch (int). */
#define EB_PAD_TRY()												\
	if (setjmp(g_ebJump) != 0) {									\
		g_ebArmed = false;											\
		EB_DispatchPending();										\
	}																\
	g_ebArmed = true

#endif /* M4_ERROR_BRIDGE_H */
