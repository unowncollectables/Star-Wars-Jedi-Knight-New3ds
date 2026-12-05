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

#ifndef BUILD_TAG
#define BUILD_TAG "M5B1"
#endif
#define LOG_PATH "sdmc:/jka/m4boot.log"
#define PORT_DIR "sdmc:/jka"
#define EXPECTED_COMMIT_178 (186646528LL)

/* M5 rung 1 follow-up — heap layout (m5-1-impl.md, follow-up
 * section). Two measured facts set these numbers:
 *
 * (1) The branch-(c) fix is the TAG_TEMP_WORKSPACE arena in
 * z_memman_pc.cpp, NOT heap size: at 96 and at 112 MiB main the
 * load died on the same 4 MiB decode request with byte-identical
 * zone dumps (22.24 MB live / 32.62 MB peak) — interleave
 * fragmentation of the decode churn against permanent blocks,
 * convicted by two mallinfo snapshots (22.4 MB free in 8,943
 * blocks, avg ~2.6 KB). The arena takes the churn out of this
 * heap entirely.
 *
 * (2) The linear heap is sized from measured texture demand
 * under the all-linear destination policy: at 48 MiB the load
 * saturated the linear span exactly (highest pointer 0x16ffff00)
 * and still failed 100 C3D_TexInitMipmap allocations (~14.5 MiB
 * of unmet demand, mostly small textures — the heap was full,
 * not fragmented); at 32 MiB, 233 failed. An 80/64 split was
 * tried and REJECTED by the gate: the guest hung
 * deterministically (0% CPU, blocked) inside texture 2211's
 * staged-upload sequence in two consecutive runs — the upload
 * path's interlock is layout-sensitive, and 96/48 is the layout
 * in which uploads demonstrably flow (the pre-arena 96/48 build
 * uploaded through texture 2407 before dying on the Z_Malloc
 * request the arena now removes). So the split stays at the
 * original 96/48 and the residual linear shortfall is a named,
 * logged degradation (failed texture inits render unbound),
 * not a silent one.
 *
 * The TOTAL stays at the proven 144 MiB: a 160 MiB total panics
 * in crt0 heap init under Azahar (guest svcBreak PANIC at 2.4 s,
 * R3=112 MiB in hand — the emulated application region fits
 * 144, not 160), so the total is treated as the binding
 * constraint until hardware evidence says otherwise. The real
 * hardware grant is larger (APPMEMALLOC reads 186,646,528 in
 * every boot); if a future rung needs more, that is a
 * hardware-first decision, not an emulator guess.
 *
 * M5 rung 2 (m5-2-impl.md): that hardware-first decision is now
 * taken. The M5B1 hardware run proved the 100 failed texture
 * inits are real on hardware (same count as the gate), and the
 * demand side is fully measured from that run's log: 57.88 MiB
 * of texture storage built by MAP REACHED (381 textures), the
 * 100 failures carrying 14.54 MiB of mip chains, ~2.25 MiB more
 * streamed in after the load — a ~60.5 MiB live linear demand
 * including the GL layer's non-texture linear consumers
 * (cmdbuf + vertex/index buffers, ~0.3 MiB). The linear heap
 * is therefore declared at JK_CTRU_LINEAR_HEAP_MB (build-time:
 * 64 for the shipping rung-2 build; the Azahar gate twin keeps
 * 48, the largest split the emulator's 144 MiB model can host).
 * Main stays at 96: its measured working set (zone peak
 * 34.24 MB + the 16 MiB workspace arena + the rung-2 8 MiB PNG
 * arena + ~35 MB of other libc residents at the branch-(c)
 * failure snapshot) leaves no honest room to shrink it.
 * Whether the real grant admits a 160 MiB declaration total is
 * the rung's hardware-first question; the COMMIT current-value
 * prints (JKLogCommit, below) make Nate's run return the true
 * commit geometry either way. */
#ifndef JK_CTRU_LINEAR_HEAP_MB
#define JK_CTRU_LINEAR_HEAP_MB 48
#endif
u32 __ctru_heap_size = 96 * 1024 * 1024;
u32 __ctru_linear_heap_size = JK_CTRU_LINEAR_HEAP_MB * 1024 * 1024;

static volatile bool g_workerDone = false;

/* M5 rung 2 geometry probe: the process's CURRENT commit charge
 * against the RESLIMIT_COMMIT limit printed beside it. Boot +
 * post-client readings bracket everything the client commits
 * (image + both heaps + stacks + arenas), which is the number
 * the heap-split arithmetic in m5-2-impl.md stands on — on
 * hardware it settles what the real grant admits; in Azahar it
 * shows what the emulator's memory model charges. */
static void JKLogCommit(const char *when) {
	Handle resLimit = 0;
	if (R_SUCCEEDED(svcGetResourceLimit(&resLimit, CUR_PROCESS_HANDLE))) {
		ResourceLimitType names[1] = { RESLIMIT_COMMIT };
		s64 cur[1] = {0};
		if (R_SUCCEEDED(svcGetResourceLimitCurrentValues(cur, resLimit, names, 1))) {
			HLog("COMMIT current = %lld bytes (%.1f MiB) %s; heaps declared main=%u MiB linear=%u MiB",
				 cur[0], cur[0] / 1048576.0, when,
				 (unsigned)(__ctru_heap_size >> 20), (unsigned)(__ctru_linear_heap_size >> 20));
		} else {
			HLog("COMMIT current unavailable %s (svcGetResourceLimitCurrentValues failed)", when);
		}
		svcCloseHandle(resLimit);
	}
}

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

	JKLogCommit("at boot (pre-client)");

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

	JKLogCommit("after client loop returned");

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
	/* QUIET SCREENS (M5 rung 1): no banner firehose — the bottom
	 * screen opens on its one status line. The tag line lives in
	 * the SD log (the HLog immediately below), where it is read. */
	HStatus("Jedi Knight - starting");

	mkdir(PORT_DIR, 0777);
	HLogOpen(LOG_PATH);
	HLog("JKA3DS tag=%s rsf-SystemModeExt=178MB (M5 rung 1 on M4-5 real client)", BUILD_TAG);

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
