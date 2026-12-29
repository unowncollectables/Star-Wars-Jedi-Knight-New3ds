/* M4-1 host — the M2 harness host reused wholesale (scope S6/S8/S9):
 * worker thread with 1 MiB stack running the engine, main thread
 * pumping aptMainLoop and forwarding quit, 178 MB RSF profile, SD
 * log, GL layer up before the client.
 * The difference from m2/source/main.cpp: RunBuild's hand-driven
 * renderer sequence is replaced by M4_RunClient() — the real
 * openjk_sp client booting itself (platform3ds/client_boot.cpp).
 *
 * Log: sdmc:/jka/<build tag, lowercased>.log — M5B7 Item 5 made
 * the filename carry the tag (it was the fixed "m4boot.log" for
 * the whole M5 line, and an M5B5 binary's log was filed as an
 * M5B6 verdict because nothing in the name or on screen said
 * otherwise). See JKLogPath() below.
 */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "harness_log.h"
#include "../platform3ds/m4_platform.h"
#include "../platform3ds/jk_btm.h"
#include "jka_gl.h"
#include "jka_gl_platform.h"

#ifndef BUILD_TAG
#define BUILD_TAG "M5B1"
#endif
#define PORT_DIR "sdmc:/jka"
#define EXPECTED_COMMIT_178 (186646528LL)

/* M5B7 Item 5 — self-identifying build. BUILD_TAG (passed by the
 * build script, which pairs it with the CIA -ver stamp in one
 * place) is the single source of truth: the log filename below,
 * the log header's first line and the bottom-screen status lines
 * all derive from it, so they can never drift apart. */
extern "C" const char *g_m4BuildTag = BUILD_TAG;

static char g_jkLogPath[64];
static const char *JKLogPath(void) {
	/* "sdmc:/jka/" + lowercased tag + ".log" (M5B7 -> m5b7.log) */
	const char *p = BUILD_TAG;
	char *o = g_jkLogPath;
	const char *pre = "sdmc:/jka/";
	while (*pre) *o++ = *pre++;
	while (*p && (o - g_jkLogPath) < 54) {
		char c = *p++;
		if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
		*o++ = c;
	}
	const char *suf = ".log";
	while (*suf) *o++ = *suf++;
	*o = 0;
	return g_jkLogPath;
}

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
/* M5B41 HEAPSHIFT: the build script moves 3 MiB from the linear heap
 * to the main (libc) heap. The IMAGESLOT shrinks by the same 3 MiB
 * (it never held more than 4 MiB), so linear room for textures stays
 * where it was while libc, which ran out in M5B38 and M5B40, gains
 * 3 MiB. The total declared stays 144 MiB. */
#ifndef JK_CTRU_MAIN_HEAP_MB
#define JK_CTRU_MAIN_HEAP_MB 96
#endif
u32 __ctru_heap_size = JK_CTRU_MAIN_HEAP_MB * 1024 * 1024;
/* M5B65 HEAPROOM: the program image (code + data + the ~31 MB of static
 * arenas) plus both heaps now fill the 178 MB mode to within a few KB:
 * M5B65's first build, 6.5 KB of code larger than M5B64, stopped at the
 * heap carve before the first log line (M5B63's 256 KB table did the same).
 * The linear heap gives up 512 KB so the next few changes have room; in
 * game the linear heap has 8-12 MB free and the distance textures keep at
 * least 5 MB free, so textures lose nothing. */
#ifndef JK_CTRU_LINEAR_TRIM_KB
#define JK_CTRU_LINEAR_TRIM_KB 512
#endif
u32 __ctru_linear_heap_size = JK_CTRU_LINEAR_HEAP_MB * 1024 * 1024 - JK_CTRU_LINEAR_TRIM_KB * 1024;

static volatile bool g_workerDone = false;

/* M5 rung 2 geometry probe: the process's CURRENT commit charge
 * against the RESLIMIT_COMMIT limit printed beside it. Boot +
 * post-client readings bracket everything the client commits
 * (image + both heaps + stacks + arenas), which is the number
 * the heap-split arithmetic in m5-2-impl.md stands on — on
 * hardware it settles what the real grant admits; in Azahar it
 * shows what the emulator's memory model charges. */
extern "C" void JK_SdSpeedProbe(void);	/* M5B45 SDPROBE (jk_sdfile.cpp) */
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

/* M5B7 Item 1 — core census + proof of grant.
 *
 * The probe is Sam's B22 pattern, verbatim in shape (Sam proved
 * cores 1 AND 2 grantable in this same 178 MB profile shape;
 * JK does NOT assume that result — it re-probes): a core counts
 * as granted only when a raw svcCreateThread on it succeeds AND
 * the probe thread actually runs. The svcGetProcessAffinityMask
 * readback is logged for the record and NEVER interpreted — Sam
 * B21 read its bytes as per-core booleans ([3,0,0,0]) and created
 * zero workers on hardware whose mask, read as a bitmask,
 * granted core 1. JK's RSF carries the same AffinityMask: 1 as
 * Sam's, so the probe is the only honest answer. */
extern "C" volatile int g_jkCoreGranted[3] = { 1, 0, 0 };
static volatile int g_jkProbeRan = 0;
static u8 g_jkProbeStack[8192] __attribute__((aligned(8)));
static s32 g_jkMainPrio = 0x30;

static void JKProbeEntry(void *arg) {
	(void)arg;
	g_jkProbeRan = 1;
	svcExitThread();
}

static int JKProbeCore(int core, s32 prio) {
	g_jkProbeRan = 0;
	Handle h = 0;
	Result rc = svcCreateThread(&h, JKProbeEntry, 0,
		(u32 *)(g_jkProbeStack + sizeof(g_jkProbeStack)), prio, (s32)core);
	int granted = (rc == 0 && h != 0);
	if (granted) {
		/* bounded wait (1 s) for the probe thread to actually run */
		for (int i = 0; i < 1000 && !g_jkProbeRan; i++) {
			svcSleepThread(1000000ULL);
		}
		svcCloseHandle(h);
	}
	HLog(BUILD_TAG " COREPROBE core=%d rc=0x%08x %s ran=%d",
		 core, (unsigned)rc, granted ? "GRANTED" : "REFUSED", (int)g_jkProbeRan);
	return granted;
}

static void JKProbeCores(s32 prio) {
	u8 aMask[4];
	memset(aMask, 0, sizeof(aMask));
	Result rcMask = svcGetProcessAffinityMask(aMask, CUR_PROCESS_HANDLE, 4);
	s32 iIdeal = -1;
	svcGetProcessIdealProcessor(&iIdeal, CUR_PROCESS_HANDLE);
	HLog(BUILD_TAG " COREPROBE affinity maskread rc=0x%08x bytes=[%d,%d,%d,%d] ideal=%d probe-prio=0x%x (record only — not interpreted; raw probes follow)",
		 (unsigned)rcMask, (int)aMask[0], (int)aMask[1], (int)aMask[2], (int)aMask[3],
		 (int)iIdeal, (unsigned)prio);
	g_jkCoreGranted[1] = JKProbeCore(1, prio);
	g_jkCoreGranted[2] = JKProbeCore(2, prio);
	HLog(BUILD_TAG " COREPROBE proven workers=%d (core1=%d core2=%d)",
		 (g_jkCoreGranted[1] ? 1 : 0) + (g_jkCoreGranted[2] ? 1 : 0),
		 (int)g_jkCoreGranted[1], (int)g_jkCoreGranted[2]);
}

/* Thread/core census: every thread, its core, its role. Called
 * at boot (after the probes), at MENU REACHED and at MAP
 * REACHED (the two client_boot call sites). */
extern "C" void JKLogThreadCensus(const char *when) {
	s32 iIdeal = -1;
	svcGetProcessIdealProcessor(&iIdeal, CUR_PROCESS_HANDLE);
	int skinEnq = 0, skinDone = 0;
	unsigned long long skinWorkerTicks = 0, skinSnapTicks = 0;
	JKA_SkinWorkerCounts(&skinEnq, &skinDone, &skinWorkerTicks, &skinSnapTicks);
	int skinCore = JKA_SkinWorkerCore();
	HLog(BUILD_TAG " CENSUS %s: main thread role=APT pump core=ideal(%d) prio=0x%x",
		 when, (int)iIdeal, (unsigned)g_jkMainPrio);
	HLog(BUILD_TAG " CENSUS %s: client thread role=engine client (Com_Init/Com_Frame) core=ideal(%d via threadCreate -2) prio=0x%x stack=1048576",
		 when, (int)iIdeal, (unsigned)g_jkMainPrio);
	if (skinCore == -2) {
		HLog(BUILD_TAG " CENSUS %s: skin thread role=Ghoul2 skin worker state=not-created (no Ghoul2 surface skinned yet)",
			 when);
	} else if (skinCore < 0) {
		HLog(BUILD_TAG " CENSUS %s: skin thread role=Ghoul2 skin worker state=disabled (no proven core or create failed) — serial skinning",
			 when);
	} else {
		HLog(BUILD_TAG " CENSUS %s: skin thread role=Ghoul2 skin worker core=%d stack=262144 jobs enqueued=%d done=%d workerticks=%llu (%.2f ms) snapticks=%llu (%.2f ms)",
			 when, skinCore, skinEnq, skinDone,
			 skinWorkerTicks, skinWorkerTicks / 268123.480,
			 skinSnapTicks, skinSnapTicks / 268123.480);
	}
}

extern "C" void JK_LastWords_Install(void);		/* M5B49 (jk_lastwords.cpp) */
extern "C" void JK_LastWords_MarkClientThread(void);	/* M5B49 */
/* JK M5B61 HANGWATCH: M5B60's first console run stopped seconds into
 * yavin1b and its log said nothing more: the log writer runs below the
 * game thread, and a game thread that never gives up its core keeps both
 * it and this main thread from running (a HOME close then logged nothing
 * either). This watchdog runs one priority step ABOVE the game, on the
 * same core, wakes once a second, and when the game thread has passed no
 * stage mark and finished no frame for 4 s in play (45 s, with no log
 * line from anyone either, during a level load or before the first
 * frame of play, since one load step can run that long), it
 * writes what the game thread is doing (its last mark and for how long),
 * into the log and into <tag>-watch.txt beside it, every 5 s, up to 12
 * times a stall. It only reads and writes; it never stops anything. */
extern "C" int JK_MusAheadUp( void );
static volatile bool g_jkWatchQuit = false;
static void JK_WatchMain(void *arg) {
	(void)arg;
	unsigned lastSeq = 0, lastFrames = 0, lastLines = 0, reports = 0;
	u64 still = 0, nextReport = 0;
	while (!g_jkWatchQuit) {
		svcSleepThread(1000000000ULL);
		unsigned seq = 0; unsigned long long tick = 0;
		const char *stage = JK_StageGet(&seq, &tick);
		const unsigned frames = JK_FramesDone();
		const u64 now = osGetTime();
		const bool loading = JK_InLoad() || !JK_PlayedOnce();
		const unsigned lines = HLogLineCount();
		if (seq != lastSeq || frames != lastFrames || (loading && lines != lastLines) || g_m4ExitRequested) {
			if (reports) HLog("M5B61 HANGWATCH the game thread moved on after the stall (stage now \"%s\")", stage);
			lastSeq = seq; lastFrames = frames; lastLines = HLogLineCount(); still = now;
			nextReport = now + (loading ? 45000 : 4000); reports = 0;
			continue;
		}
		if (loading && reports == 0 && now - still < 45000) continue;	/* went into a load mid-count */
		if (now < nextReport || reports >= 12) continue;
		char line[320];
		snprintf(line, sizeof(line), "M5B61 HANGWATCH game thread stalled %llu s%s: last mark \"%s\" %.1f s ago, frames=%u, music worker %s, log waiting %u bytes",
				 (unsigned long long)((now - still) / 1000), loading ? " in a level load" : "", stage ? stage : "?",
				 (double)(svcGetSystemTick() - tick) / 268111856.0, frames, JK_MusAheadUp() ? "up" : "off", HLogPendingBytes());
		const int wrote = HLogTryWriteNow(line);
		char path[64];
		snprintf(path, sizeof(path), "sdmc:/jka/%s-watch.txt", BUILD_TAG);
		FILE *f = fopen(path, "a");
		if (f) { fprintf(f, "%s (main log %s)\n", line, wrote ? "written" : "locked"); fclose(f); }
		reports++;
		nextReport = now + 5000;
	}
}

static void WorkerMain(void *arg) {
	(void)arg;
	JK_LastWords_MarkClientThread();
	JK_LastWords_Install();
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
	JK_SdSpeedProbe();	/* M5B45 SDPROBE */

	/* M5B7 Item 1: probe the cores BEFORE the client starts —
	 * the renderer's skin worker picks its core from these
	 * results (g_jkCoreGranted), and the boot census records
	 * the thread layout the menu starts from. Probe priority =
	 * this thread's own (the client worker's), Sam's pattern. */
	{
		s32 myPrio = 0x30;
		svcGetThreadPriority(&myPrio, CUR_THREAD_HANDLE);
		JKProbeCores(myPrio);
	}
	JKLogThreadCensus("at boot");

	/* GL layer up first: the client's WIN_Init only reports config,
	 * and the load bar draws through the layer from stage 8 on. */
	jkaGL_SetLogFn(HLogLayer);
	if (!jkaGL_PlatformInit()) {
		HLog("FATAL: GL layer platform init failed");
		g_workerDone = true;
		return;
	}
	/* M5B14 Lane D: bottom UI up with the GL layer — init composes
	 * BOOT from the pre-init latch, and the present-path hook +
	 * dirty query are registered once, here (the GL layer never
	 * includes a host header). Failure inside JKBtm_Init leaves
	 * the module inert; it is never a boot blocker. */
	JKBtm_Init();
	jkaGL_SetBottomDrawHook(JKBtm_DrawIntoFrame);
	jkaGL_SetBottomDirtyFn(JKBtm_TransferDirty);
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
	/* M5B14 Lane D step 8: the JKBTM exit receipts beside the M4
	 * EXIT receipts (gate D2 reads witlive= here). A plain-counter
	 * log read only — the one UI call the parked-exit path
	 * sanctions; no UI teardown happens on any exit path. */
	JKBtm_LogExitStats();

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
	/* M5B40: the CIA gets 804 MHz + L2 from its RSF; a .3dsx started from
	 * the Homebrew Launcher does not unless it asks. No-op on old 3DS. */
	osSetSpeedupEnable(true);
	/* M5B14 Lane D (bottom-ui-impl-spec §2): the libctru console
	 * init on the bottom screen is DELETED — it is replaced by the spec UI's
	 * citro3d bottom target, not coexisted with (two owners, one
	 * framebuffer). No PrintConsole is initialised on either screen
	 * in the ship build; gfxInitDefault() stays (it owns both
	 * framebuffers; the GL layer display-transfers to GFX_BOTTOM
	 * through it). The boot HStatus call below is unchanged — its
	 * sink changed under it (harness_log.cpp), and per impl spec §7
	 * the string itself dies there: the tag moves to the UI header
	 * (from g_m4BuildTag, the single source) and the activity
	 * becomes BOOT's strip line "Starting...". */
	HStatus("Jedi Knight %s - starting", BUILD_TAG);

	mkdir(PORT_DIR, 0777);
	/* M5B14 Lane D: BOOT's subline latches THIS boot's own data
	 * probe (impl spec §5.1) — the UI latches the result, it does
	 * not probe; the probe lives here, where the boot establishes
	 * the fact. Pre-init setter: latch only (§6.3). */
	{
		struct stat st;
		if (stat("sdmc:/jka/base", &st) == 0 && S_ISDIR(st.st_mode))
			JKBtm_SetDataLine("Data found: Jedi Academy base");
		else
			JKBtm_SetDataLine("No data found - see top screen");
	}
	HLogOpen(JKLogPath());
	HLog("JKA3DS tag=%s rsf-SystemModeExt=178MB (M5 rung 1 on M4-5 real client)", BUILD_TAG);

	s32 mainPrio = 0x30;
	svcGetThreadPriority(&mainPrio, CUR_THREAD_HANDLE);
	g_jkMainPrio = mainPrio;
	Thread worker = threadCreate(WorkerMain, NULL, 1024 * 1024, mainPrio, -2, false);
	{	/* M5B61 HANGWATCH: one step above the game thread, same core */
		Thread watch = threadCreate(JK_WatchMain, NULL, 32 * 1024, mainPrio - 1, -2, true);
		HLog("M5B61 HANGWATCH %s (prio 0x%x, core of the game thread)", watch ? "up" : "could not start", (unsigned)(mainPrio - 1));
	}
	if (!worker) {
		HLog("FATAL: threadCreate(1 MiB stack) failed — running on the main thread as a last resort (client stack depth may overflow)");
		WorkerMain(NULL);
	} else {
		u64 parkedAt = 0; /* M5B53 PARKEXIT: when the close was first seen */
		while (!g_workerDone) {
			if (parkedAt) {
				/* JK M5B53 PARKEXIT: after a close from HOME the GPU
				 * stops serving this app, so a worker inside a frame
				 * wait never comes back to see the request. M5B52
				 * logged the request every 10 ms for 43 s (4,324
				 * lines) until the system killed the app. Log once,
				 * give the worker 2 s, then end the process. */
				if (osGetTime() - parkedAt > 2000) {
					HLog("M5B53 PARKEXIT: worker still inside the client loop 2 s after the close (a GPU wait the system no longer serves) - ending the process");
					HLog("JKA3DS tag=%s EXIT parked (process ended by the main thread)", BUILD_TAG);
					svcExitProcess();
				}
			} else if (!aptMainLoop()) {
				/* Parked (HOME/APT) exit: record WHY before asking the
				 * worker to leave the client loop — the worker's
				 * teardown branches on this flag (class 44). M4-5:
				 * the signal itself is logged here, at the moment
				 * APT delivers it — the first record of a parked
				 * attempt (HLog is mutex-serialised, M4-2). */
				HLog("M4 EXIT: parked exit signalled (aptMainLoop false — HOME/APT) — requesting worker exit (class 44 path)");
				g_m4ExitParked = true;
				g_m4ExitRequested = true;
				parkedAt = osGetTime();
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
