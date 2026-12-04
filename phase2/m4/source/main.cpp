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

#define BUILD_TAG "M4BOOT2"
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

	/* WIN_Present's discipline leaves one citro3d frame open (the
	 * next frame's). Close it before shutdown: deleting the render
	 * target mid-frame svcBreaks inside C3D_RenderTargetDelete
	 * (Azahar run 3 exit dialog, PC=svcBreak LR=C3D_RenderTargetDelete). */
	jkaGL_PlatformPresent(0);
	jkaGL_PlatformShutdown();
	HLog("M4 host: GL layer shutdown done");
	g_workerDone = true;
}

int main(int argc, char **argv) {
	(void)argc; (void)argv;

	gfxInitDefault();
	consoleInit(GFX_BOTTOM, NULL);
	printf("JEDI KNIGHT 3DS - %s\nM4-2: row flip + real TexSubImage2D\n", BUILD_TAG);

	mkdir(PORT_DIR, 0777);
	HLogOpen(LOG_PATH);
	HLog("JKA3DS tag=%s rsf-SystemModeExt=178MB (M4-2 real client)", BUILD_TAG);

	s32 mainPrio = 0x30;
	svcGetThreadPriority(&mainPrio, CUR_THREAD_HANDLE);
	Thread worker = threadCreate(WorkerMain, NULL, 1024 * 1024, mainPrio, -2, false);
	if (!worker) {
		HLog("FATAL: threadCreate(1 MiB stack) failed — running on the main thread as a last resort (client stack depth may overflow)");
		WorkerMain(NULL);
	} else {
		while (!g_workerDone) {
			if (!aptMainLoop()) g_m4ExitRequested = true;
			svcSleepThread(10000000ULL); /* 10 ms */
		}
		threadJoin(worker, U64_MAX);
		threadFree(worker);
	}

	HLog("JKA3DS tag=%s EXIT clean", BUILD_TAG);
	gfxExit();
	return 0;
}
