/* M4 platform glue shared between the host (source/main.cpp), the
 * platform3ds/ seam implementations and the client boot loop.
 * Everything here is worker-thread state unless noted: the client,
 * the bridge and the pads all live on the harness worker thread;
 * the main thread only sets g_m4ExitRequested (apt/HOME path). */
#ifndef M4_PLATFORM_H
#define M4_PLATFORM_H

#include <setjmp.h>

/* Set by the main thread (aptMainLoop false / HOME) or by IN_Frame
 * (START). Polled by the client boot loop between Com_Frame calls
 * and by IN_Frame itself. */
extern volatile bool g_m4ExitRequested;

/* Sys_Error / Sys_Quit recovery: armed by M4_RunClient around the
 * whole client run. Sys_Error longjmps here with kind SYSERROR,
 * Sys_Quit with kind QUIT — the platform Sys_Error never returns to
 * engine code, exactly as upstream (process exit there, clean
 * worker-thread unwind here). */
enum M4ExitKind {
	M4_EXIT_NONE = 0,
	M4_EXIT_QUIT = 1,		/* Sys_Quit */
	M4_EXIT_SYSERROR = 2,	/* Sys_Error */
};
extern jmp_buf			g_m4Recovery;
extern volatile bool	g_m4RecoveryArmed;
extern volatile int		g_m4ExitKind;
extern char				g_m4ExitMessage[1024];

/* Load bar (source/loadscreen.cpp; GL layer, worker thread only).
 * Also driven from Sys_Print's engine-line watcher in sys_3ds.cpp. */
void M4_LoadStage(int pct, const char *stage);

/* Client-state probe (platform3ds/cl_probe.cpp; reads cls). */
int M4_CLSState(void);		/* connstate_t: CA_DISCONNECTED == 0 */
int M4_KeyCatchers(void);	/* KEYCATCH_* bitmask (q_shared.h) */

/* The client boot loop (platform3ds/client_boot.cpp). Runs entirely
 * on the worker thread; returns when the client exits or errors. */
void M4_RunClient(void);

#endif /* M4_PLATFORM_H */
