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

/* M4-4 (registry class 44, programme-support/audit-class44.md §2.3):
 * WHY the exit was requested. Set by the main thread ONLY when
 * aptMainLoop() returns false — i.e. a parked (HOME/APT) exit, where
 * GSP stops delivering events and every GX-queue wait in the
 * teardown libraries (C3D_RenderTargetDelete / C3D_Fini, both
 * gxCmdQueueWait(-1); gfxExit's VBlank wait) is unbounded. A START
 * exit never sets it. When parked, the host skips the teardown
 * waits whole (flushed SKIPPED lines); process exit reclaims
 * everything. Read by the worker (teardown) and main (gfxExit). */
extern volatile bool g_m4ExitParked;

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

/* M5 rung 0 collision-only probe (platform3ds/cm_probe.cpp). Compiled
 * into every M4-based binary but called only by M5 rung-0 builds. */
void M5_CMProbe(void);

/* M5 rung 1 sound-off census (code/client/cl_cgame.cpp, vendored M5
 * patch): number of CG_S_REGISTERSOUND syscalls cgame has made into
 * the never-started sound system since boot. */
int M5_CGRegisterSoundCount(void);

/* M5B7 (second-core build) — C-linkage block shared by the host
 * (source/main.cpp), the client boot loop (client_boot.cpp) and
 * the renderer (rd-vanilla/tr_ghoul2.cpp).
 *
 * g_jkCoreGranted: the raw svcCreateThread probe results from
 * main.cpp's boot probe (Sam's B22 pattern — a core counts only
 * when a probe thread was created on it AND ran). Index 0 is the
 * boot core (always 1); 1/2 are set by the probe before the
 * client starts. The renderer's skin worker reads these to pick
 * its core; nothing else interprets them.
 *
 * g_m4BuildTag: the build tag string (BUILD_TAG from the build
 * script — the single source of truth the log filename, the log
 * header and the bottom-screen status all derive from).
 *
 * JKLogThreadCensus: host-side thread/core census (every thread,
 * its core, its role), called at boot, at MENU REACHED and at
 * MAP REACHED.
 *
 * JKA_SkinWorkerCore / JKA_SkinWorkerCounts: renderer-side
 * getters for the census (implemented in tr_ghoul2.cpp). Core
 * returns -2 when the worker was never attempted, -1 when the
 * split is disabled (no proven core / create failed), else the
 * core the worker runs on. */
#ifdef __cplusplus
extern "C" {
#endif
extern volatile int g_jkCoreGranted[3];
extern const char *g_m4BuildTag;
void JKLogThreadCensus(const char *when);
int JKA_SkinWorkerCore(void);
void JKA_SkinWorkerCounts(int *pEnqueued, int *pDone,
						   unsigned long long *pWorkerTicks,
						   unsigned long long *pSnapTicks);
#ifdef __cplusplus
}
#endif

#endif /* M4_PLATFORM_H */
