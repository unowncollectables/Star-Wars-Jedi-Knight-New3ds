/* M4-1 host — the M2 harness host reused wholesale (scope S6/S8/S9):
 * worker thread with 1 MiB stack running the engine, main thread
 * pumping aptMainLoop and forwarding quit, 178 MB RSF profile, SD
 * log at sdmc:/jka/m4boot.log, GL layer up before the client.
 * The difference from m2/source/main.cpp: RunBuild's hand-driven
 * renderer sequence is replaced by M4_RunClient() — the real
 * openjk_sp client booting itself (platform3ds/client_boot.cpp).
 *
 * Log: sdmc:/jka/m4boot.log
 */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "harness_log.h"
#include "../platform3ds/m4_platform.h"
#include "jka_gl.h"
#include "jka_gl_platform.h"

#define BUILD_TAG "M4BOOT5"
#define LOG_PATH "sdmc:/jka/m4boot.log"
#define PORT_DIR "sdmc:/jka"
#define EXPECTED_COMMIT_178 (186646528LL)

u32 __ctru_heap_size = 96 * 1024 * 1024;
u32 __ctru_linear_heap_size = 48 * 1024 * 1024;

static volatile bool g_workerDone = false;

static void WorkerMain(void *arg) {
	(void)arg;
	{
		volatile char spMark;
		HLog("STACK worker entry sp ~0x%08x, stack size = 1 MiB (threadCreate)",
			 (unsigned)(uintptr_t)&spMark);
	}

	bool isN3DS = false;
	APT_CheckNew3DS(&isN3DS);
	HLog("MODEL new3ds=%d", isN3DS ? 1 : 0);

	Handle resLimit = 0;
	if (R_SUCCEEDED(svcGetResourceLimit(&resLimit, CUR_PROCESS_HANDLE))) {
		ResourceLimitType names[1] = { RESLIMIT_COMMIT };
		s64 lim[1] = {0};
		if (R_SUCCEEDED(svcGetResourceLimitLimitValues(lim, resLimit, names, 1))) {
			HLog("APPMEMALLOC limit = %lld bytes (%.1f MiB) verdict = %s", lim[0], lim[0] / 1048576.0,
				 lim[0] == EXPECTED_COMMIT_178 ? "MATCHES 178MB PROFILE" : "NOT 178MB (.3dsx run or profile did not take)");
		}
		svcCloseHandle(resLimit);
	}

	/* GL layer up first: the client's WIN_Init only reports config,
	 * and the load bar draws through the layer from stage 8 on. */
	jkaGL_SetLogFn(HLogLayer);
	if (!jkaGL_PlatformInit()) {
		HLog("FATAL: GL layer platform init failed");
		g_workerDone = true;
		return;
	}
	HLog("CAPABILITY VERSION = %s", (const char *)jkaGLGetString(GL_VERSION));
	HLog("CAPABILITY RENDERER = %s", (const char *)jkaGLGetString(GL_RENDERER));
	HLog("CAPABILITY EXTENSIONS = %s", (const char *)jkaGLGetString(GL_EXTENSIONS));
	M4_LoadStage(8, "platform init (sys_3ds + GL layer)");

	M4_RunClient();

	/* M4-5: name the trigger that ended the client loop BEFORE the
	 * teardown ladder runs, so the exit is on record from the first
	 * input to the final marker with no silent gap: START is logged
	 * at the input site (sys_3ds_input.cpp "IN: START pressed"),
	 * the parked signal is logged by main() when APT delivers it,
	 * the loop-exit line is client_boot's, and this line ties the
	 * return to its cause. (M4-4's hardware log contained no exit
	 * at all; Nate: "was no clean exit for it either that time.") */
	HLog("M4 EXIT: client loop returned — trigger=%s",
		 g_m4ExitParked ? "parked (HOME/APT)" :
		 g_m4ExitKind == M4_EXIT_QUIT ? "Sys_Quit" :
		 g_m4ExitKind == M4_EXIT_SYSERROR ? "Sys_Error" :
		 "START (voluntary)");

	/* M4-4 (registry class 44, audit-class44.md §2.3): the teardown
	 * ladder below waits on the GX command queue with NO deadline —
	 * C3D_RenderTargetDelete and C3D_Fini both end in
	 * gxCmdQueueWait(-1), and the frame close (C3D_FrameEnd) waits
	 * on the same queue. On a voluntary START exit GSP is alive and
	 * they return promptly (three-for-three clean on record). On a
	 * parked HOME/APT exit the service being waited on is the one
	 * the exit starved — B2W2's 25-boot hang shape. So: parked =>
	 * skip the waits whole, one flushed SKIPPED line each (HLog
	 * flushes per line), and let process exit reclaim the GPU
	 * state; unparked => keep the ladder, bracketed so a future
	 * hang names its step. */
	if (g_m4ExitParked) {
		HLog("M4 EXIT: SKIPPED frame close (C3D_FrameEnd) — parked exit (class 44)");
		HLog("M4 EXIT: SKIPPED GL layer teardown — C3D_RenderTargetDelete + C3D_Fini (parked)");
	} else {
		HLog("M4 host: GL layer shutdown begin");
		/* WIN_Present's discipline leaves one citro3d frame open (the
		 * next frame's). Close it before shutdown: deleting the render
		 * target mid-frame svcBreaks inside C3D_RenderTargetDelete
		 * (Azahar run 3 exit dialog, PC=svcBreak LR=C3D_RenderTargetDelete). */
		jkaGL_PlatformPresent(0);
		jkaGL_PlatformShutdown();
		HLog("M4 host: GL layer shutdown done");
	}
	g_workerDone = true;
}

int main(int argc, char **argv) {
	(void)argc; (void)argv;

	gfxInitDefault();
	consoleInit(GFX_BOTTOM, NULL);
	printf("JEDI KNIGHT 3DS - %s\nM4-5: demote-rebuild conviction build\n", BUILD_TAG);

	mkdir(PORT_DIR, 0777);
	HLogOpen(LOG_PATH);
	HLog("JKA3DS tag=%s rsf-SystemModeExt=178MB (M4-5 on M4-4 real client)", BUILD_TAG);

	s32 mainPrio = 0x30;
	svcGetThreadPriority(&mainPrio, CUR_THREAD_HANDLE);
	Thread worker = threadCreate(WorkerMain, NULL, 1024 * 1024, mainPrio, -2, false);
	if (!worker) {
		HLog("FATAL: threadCreate(1 MiB stack) failed — running on the main thread as a last resort (client stack depth may overflow)");
		WorkerMain(NULL);
	} else {
		while (!g_workerDone) {
			if (!aptMainLoop()) {
				/* Parked (HOME/APT) exit: record WHY before asking the
				 * worker to leave the client loop — the worker's
				 * teardown branches on this flag (class 44). M4-5:
				 * the signal itself is logged here, at the moment
				 * APT delivers it — the first record of a parked
				 * attempt (HLog is mutex-serialised, M4-2). */
				HLog("M4 EXIT: parked exit signalled (aptMainLoop false — HOME/APT) — requesting worker exit (class 44 path)");
				g_m4ExitParked = true;
				g_m4ExitRequested = true;
			}
			svcSleepThread(10000000ULL); /* 10 ms */
		}
		threadJoin(worker, U64_MAX);
		threadFree(worker);
	}

	if (g_m4ExitParked) {
		/* gfxExit waits unbounded on VBlank0 when it holds the GPU
		 * right (audit-class44.md §0) — on a parked exit that event
		 * is exactly what APT stopped delivering. Skip it; the
		 * process is exiting anyway. */
		HLog("M4 EXIT: SKIPPED gfxExit (parked)");
		HLog("JKA3DS tag=%s EXIT clean (parked — teardown waits skipped, class 44)", BUILD_TAG);
	} else {
		HLog("JKA3DS tag=%s EXIT clean", BUILD_TAG);
		gfxExit();
	}
	return 0;
}
