/* M4 client boot loop — replaces shared/sys/sys_main.cpp's main().
 * Runs entirely on the harness worker thread (1 MiB stack, scope
 * §1.4h/R6): Com_Init and every Com_Frame, with the Sys_Error /
 * Sys_Quit recovery pad armed around the whole run and STACK
 * watermarks bracketing Com_Init.
 *
 * Baked command line (scope §3 M4-1; Nate's no-config-swap rule):
 *   +set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka
 *   +set com_bootlogo 0   (M11: suppress the openinglogos cinematic)
 *   +set s_initsound 1    (M5B10: the NDSP backend is live;
 *                         was 0 through M5B9 — S_Init early-
 *                         returned over the null SNDDMA stub)
 *   +set r_picmip 1       (M4-5: KEPT at the M4-4-proven 1. 0 was
 *                         tried first in this build with the 1024
 *                         texture cap (audit gap 3 fold-in) and the
 *                         Azahar gate killed the pair: ~40 MB of
 *                         level-0 texture pixels on the menu path,
 *                         mip chains exhausted the 48 MB linear
 *                         heap, fatal 16 MB zone alloc before MENU
 *                         REACHED. Ships bounded: cap 512 + picmip
 *                         1; full-res waits for the M5 residency
 *                         measurement. See m4-5-impl.md §5.)
 *   NO +map.              (M5B4, Nate's real-user-path rule, Dec 5
 *                         2026: the port boots to the client's own
 *                         main menu and the player navigates and
 *                         starts the game himself — menu -> New
 *                         Game -> academy5 through the game's own
 *                         UI flow. The M5 rung-1 "+map academy5"
 *                         auto-launch is REMOVED, and with it the
 *                         M5_BADMAP_PROBE gate variant: there is
 *                         no bypass left to probe. One part
 *                         complete and working at a time, menus
 *                         first — the same rule that ended Jak's
 *                         flyover era.)
 * Watchdog: after >=300 Com_Frame iterations with cls.state ==
 * CA_DISCONNECTED and the UI key catcher active, print the scope's
 * M4 MENU REACHED line exactly once. M5 rung 1 adds a second
 * watchdog: first CA_ACTIVE prints M5 MAP REACHED + a zone_details
 * dump + STACK watermark + the CG_S_REGISTERSOUND census. M5B4:
 * the NOT REACHED budget now runs from LOAD START (the first
 * CA_LOADING/PRIMED/CINEMATIC frame, logged as M5 LOAD STARTED)
 * instead of from boot — with a menu-first boot, sitting in the
 * menu is a legitimate state, not a hang; only a started load
 * that never activates is one.
 * M5B11: the LOAD STARTED witness is RE-SITED (see
 * M5_LoadStartedHook below). The M5B4/M5B5 triggers polled the
 * connection state between Com_Frame calls — and the M5B10
 * hardware run proved them structurally blind on the SP menu
 * path: BEGIN's server spawn and the entire load execute
 * inside ONE Com_Frame, so no frame boundary ever observes a
 * load state, and a mid-load death longjmps out before the
 * loop iterates again (neither the parachute release nor the
 * rider fired in m5b10.log although the load ran for
 * minutes). The witness now fires from inside the load, at
 * CM's disk-image claim on the BSP slot — the first
 * allocation a starting load provably makes. */
/* JK M5B45: the in-game A/B windows (async FrameBegin and r_lodbias /
 * r_lodscale cycled every 10 s) are off in normal builds. Changing the
 * archived r_lodbias every window made the engine rewrite openjk_sp.cfg
 * to the SD card every 10 s during play (M5B44 log). */
#ifndef JK_INGAME_AB
#define JK_INGAME_AB 0
#endif
#include "../source/jk_loadprof.h" /* M5B37 LOADPROF */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h" /* Com_Init / Com_Frame */
#include "sys/sys_public.h"  /* Sys_Milliseconds */

#include "../source/harness_log.h"
#include "m4_platform.h"
extern "C" void JK_LastWords_Census(const char *when); /* M5B49 (jk_lastwords.cpp) */
#include "jka_gl.h"          /* M4-4: jkaGLClear* for the menu-entry clean frame */
#include "jka_gl_platform.h" /* JkaGlSubmitStats draw-activity probe + M4-4 arms */
#include "jka_witness.h"     /* M5B12: THE WITNESS init/shutdown (Item 2) */
#include "client/keycodes.h" /* M5B53 BINDS log */
extern "C" void JK_SaveUsedFiles(void); /* M5B55 FILESUSED (files.cpp) */
#include "jk_btm.h"          /* M5B14: bottom-screen spec UI state landmarks */
int M5B14_ZoneLiveBytes(void); /* M5B14: zone live figure (z_memman_pc.cpp) */
#include "jka_framet.h"      /* M5B14 Lane G: FRAMET accumulators + G2COST timers + SKINCHK re-arm (ingame-perf-plan §3) */

/* M5B14 LOGICT accumulators (defined in common.cpp; game leg
 * bracketed in sv_main.cpp). */
extern "C" {
extern volatile unsigned long long jkaLogicSvTicks;
extern volatile unsigned long long jkaLogicGameTicks;
extern volatile unsigned int jkaLogicCollideEvents;
extern volatile unsigned long long jkaLogicCollideTicks;
extern volatile unsigned long long jkaLogicClTicks, jkaLogicScrTicks, jkaLogicSndTicks; /* M5B55 CLSPLIT */
extern volatile unsigned long long jkaCgTicks[8]; /* M5B57 CGSPLIT */
extern volatile unsigned long long jkaGlBeginWaitTicks; /* M5B57 BEGINWAIT (gl_core.c) */
}

/* M5B14 Lane G in-game instrument bundle state (ingame-perf-plan
 * §3): snapshots so each 10 s report window prints deltas. The
 * bundle prints ONLY after MAP REACHED — its gate is that the
 * first in-game log carries all eight instruments. */
static unsigned long long s_ftSnap[JKA_FT_N];
static unsigned int s_ftSurfSnap[JKA_FT_N];
static unsigned long long s_logicSvSnap = 0, s_logicGameSnap = 0;
static unsigned long long s_logicClSnap = 0, s_logicScrSnap = 0, s_logicSndSnap = 0; /* M5B55 CLSPLIT */
static unsigned long long s_cgSnap[8]; /* M5B57 CGSPLIT */
static unsigned long long s_beginWaitSnap = 0; /* M5B57 BEGINWAIT */
static unsigned s_collideEvSnap = 0; static unsigned long long s_collideTkSnap = 0; /* M5B61 LOGICT per window */
static unsigned int s_frameHist[4] = { 0, 0, 0, 0 }; /* <=16.7 / <=33.3 / <=50 / >50 ms */
/* JK M5B60 SLOWFRAME: one line for each long single frame in play, with
 * where its time went, so a hitch's cause can be read off the console
 * log (the 10 s windows only give averages). */
extern u64 g_jkLogSyncTicks;	/* harness_log.cpp: card writes a logging thread waited on */
extern volatile unsigned long long jkSaveWriteTicks;	/* sv_savegame.cpp */
extern volatile unsigned int jkSaveWrites;
extern "C" volatile unsigned long long jkaFrameSleepTicks, jkaFrameInputTicks;	/* common.cpp */
struct JkSlowSnap {
	unsigned long long sv, game, cl, scr, snd, bw, logsync, save, sleep, input;
	unsigned long long prof[16];
	unsigned int profN[16];
	unsigned long long ft[JKA_FT_N];
	unsigned int saves;
};
static void JK_SlowSnap(JkSlowSnap &z)
{
	z.sv = jkaLogicSvTicks; z.game = jkaLogicGameTicks; z.cl = jkaLogicClTicks; z.scr = jkaLogicScrTicks;
	z.snd = jkaLogicSndTicks; z.bw = jkaGlBeginWaitTicks; z.logsync = g_jkLogSyncTicks;
	z.save = jkSaveWriteTicks; z.saves = jkSaveWrites; z.sleep = jkaFrameSleepTicks; z.input = jkaFrameInputTicks;
	for (int i = 0; i < 16; i++) { z.prof[i] = jkProfTicks[i]; z.profN[i] = jkProfCount[i]; }
	for (int i = 0; i < JKA_FT_N; i++) z.ft[i] = jkaFtTicks[i];
}
static double s_slowAvgMs = 0.0;	/* running average frame time in play */
static unsigned s_slowLogged = 0, s_slowSkipped = 0, s_slowLastFrame = 0;
static double s_frameWorstMs = 0.0;
static unsigned s_bundleWin = 0;
static unsigned s_lastBundleFrame = 0;
static unsigned s_mipWin = 0;	/* M5B63 MIPAB: frame windows since this level loaded */
static int s_asyncCur = 0; /* optimisation #1(a): async state during the window being printed */
static void BundleSnapReset(void)
{
	for (int i = 0; i < JKA_FT_N; i++) { s_ftSnap[i] = jkaFtTicks[i]; s_ftSurfSnap[i] = jkaFtSurfs[i]; }
	s_logicSvSnap = jkaLogicSvTicks; s_logicGameSnap = jkaLogicGameTicks;
	s_logicClSnap = jkaLogicClTicks; s_logicScrSnap = jkaLogicScrTicks; s_logicSndSnap = jkaLogicSndTicks; /* M5B55 CLSPLIT */
	for (int i = 0; i < 8; i++) s_cgSnap[i] = jkaCgTicks[i]; /* M5B57 CGSPLIT */
	jkaG2TimReset();
	jkaGLDebugResetTexFrameStats();
	s_frameHist[0] = s_frameHist[1] = s_frameHist[2] = s_frameHist[3] = 0;
	s_frameWorstMs = 0.0;
}

/* M5B4: no map command is baked in — the client boots to its own
 * main menu (see the header comment). The M5_BADMAP_PROBE variant
 * is retired with the bypass it probed.
 *
 * M5B7 gate twins (diagnostic configurations, NEVER shipped —
 * the rung-2 JK_PNG_ARENA_DISABLE precedent): the ship cmdline
 * below is the default. JK_GATE_SPLIT_OFF appends the skin-split
 * cvar's off setting for the gate's A/B run. JK_GATE_CENSUS is
 * the hunk-census instrument: it bakes +map yavin1 and full
 * skin verification so the gate can measure the TAG_HUNKALLOC
 * traffic and dual-check every skinned surface on the real load
 * code path. The +map there is a measuring instrument for the
 * allocator census, not a ship-gate bypass — the ship binary's
 * load leg stays hardware-first on its test card, and no census
 * number is ever read as a load verdict. */
/* JK M5B52 LOWSPEC (Nate, Dec 21: an old PC game need not run at the
 * PC's top settings): PC-era extras that cost GPU passes, triangles or
 * memory on the New 3DS are lowered at every boot (command line, so an
 * old archived openjk_sp.cfg value can't bring them back).
 *   r_subdivisions 12  curved surfaces (arches, pipes) built from ~1/9
 *                      the triangles of the default 4 (latched, map load)
 *   r_detailtextures 0 no detail-texture stage: one fewer pass and one
 *                      fewer texture on surfaces that have one
 *   r_dynamiclight 0   no extra lighting pass from sabers, shots, explosions
 *   r_surfaceSprites 0 no grass/foliage sprites (hundreds of small draws)
 *   r_flares 0         no light flares (each one is a depth read-back)
 *   cg_marks 0         no scorch/blood decals
 * Music, textures' picmip 1 and model detail are unchanged. */
#define M4_CMDLINE_BASE "+set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka " \
				   "+set com_bootlogo 0 +set s_initsound 1 +set r_picmip 1 " \
				   "+set r_subdivisions 12 +set r_detailtextures 0 +set r_dynamiclight 0 " \
				   "+set r_surfaceSprites 0 +set r_flares 0 +set cg_marks 0"
#ifdef JK_GATE_CENSUS
#define M4_CMDLINE M4_CMDLINE_BASE " +set jk_skin_verify 1 +map yavin1"
#elif defined(JK_GATE_SPLIT_OFF)
#define M4_CMDLINE M4_CMDLINE_BASE " +set jk_skin_split 0"
#else
#define M4_CMDLINE M4_CMDLINE_BASE
#endif

/* M5 rung 1: frames without CA_ACTIVE before the NOT REACHED line,
 * counted from LOAD START since M5B4 (see the header comment).
 * Azahar runs at ~30% speed and the full client load is long; the
 * gate allows >=600 s wall before judging a hang. At the ~13 fps
 * Azahar frame reports show, 9000 frames is ~11 minutes of wall —
 * generous, and the line is diagnostic only (the loop keeps going). */
#define M5_MAP_FRAME_BUDGET 9000

static void StackMark(const char *where) {
	volatile char spMark;
	HLog("STACK %s sp ~0x%08x (worker thread, 1 MiB stack)", where, (unsigned)(uintptr_t)&spMark);
}

/* M5B11 Item 3 — load-start state, shared between the frame
 * loop below and the re-sited witness hook. Through M5B10
 * these lived as M4_RunClient locals driven by state polling
 * (see the header note for why that cannot fire on the SP
 * path). s_frameNow is the loop's current frame, updated
 * every iteration, so the hook — called from inside the
 * load's own Com_Frame — can anchor the NOT REACHED budget
 * to the frame the load started in. */
static void    *s_parachute = NULL;	/* M5B4 boot reserve, released at load start */
static bool     s_loadStarted = false;
static unsigned s_loadStartFrame = 0;
static unsigned s_frameNow = 0;

/* Called from the zone layer (z_memman_pc.cpp) when CM's
 * disk-image claim on the BSP slot is SERVED — the first
 * allocation a starting load provably makes, fired from
 * inside the load itself (M5B10 evidence: the claim printed
 * immediately after "Server: yavin1", minutes before that
 * run's death; the frame-loop rider printed nothing). The
 * hook does the two jobs the old polling trigger did, at the
 * moment they are actually true: it releases the M5B4
 * parachute (its 3 MiB contiguous hole is the load's, from
 * the load's first big read onward — not from some later
 * frame boundary the SP path may never present) and it
 * prints the LOAD STARTED witness + anchors the NOT REACHED
 * budget. One-shot: later claims (respawns, second maps)
 * return immediately. Runs on the engine client thread —
 * the same thread that runs the frame loop and reserved the
 * parachute — so the free and the flag writes need no
 * synchronisation. */
void M5_LoadStartedHook(void) {
	if (s_loadStarted) {
		return;
	}
	s_loadStarted = true;
	s_loadStartFrame = s_frameNow;
	if (s_parachute) {
		free(s_parachute);
		s_parachute = NULL;
		HLog("M5B19 PARACHUTE released at load start (CM disk-image claim witness, frames=%u)", s_frameNow);
	}
	HLog("M5 LOAD STARTED (menu-initiated) frames=%u (CM-claim witness, M5B12)", s_frameNow);
	jkProfLoadStart = jkProfNow(); /* M5B37 LOADPROF */
	JKBtm_SetState(JKBTM_LOADING); /* M5B14 Lane D step 5 landmark */
}

/* M5B14 exit-receipts funnel (exit-funnel-final.md §3, changes
 * 1-4): the ONLY way out of M4_RunClient. Every route that
 * returns control to the platform passes through here exactly
 * once and leaves both receipts. This is the ONLY caller of
 * JKWitnessShutdown() and of SNDDMA_Shutdown() in this file.
 * No shared header in the tree declares the SNDDMA entry
 * points, so both are declared here at the call site.
 *
 * Order is load-bearing: witness FIRST (W31END is written by
 * the sampler on its loop-break and the witness file is closed
 * before JKWitnessShutdown() returns), sound SECOND.
 *
 * Checked property (not an assumption): the funnel adds NO
 * allocation to the error path — neither call touches zone
 * memory (JKWitnessShutdown: stop flag + join; SNDDMA_Shutdown:
 * NDSP state, its own linear buffer, its own statics), so on
 * the R5 recursive-error route, where the zone allocator has
 * just failed, neither call can re-enter that failure. Do NOT
 * route the sound call through S_Shutdown()/CL_Shutdown() —
 * both are gated and are the silence mechanisms this funnel
 * exists to bypass.
 *
 * Change 4 (threadJoin timeout branch) DEVIATION, stated
 * precisely: the join lives inside JKWitnessShutdown()
 * (jk_witness.cpp), whose thread handle is file-private there;
 * this lane may not edit that file and no funnel-level code can
 * observe the join result, so the timeout branch (log + skip
 * threadFree) cannot be implemented from client_boot.cpp. It
 * remains owed in jk_witness.cpp itself, exactly as
 * exit-funnel-final.md §3 item 5 specifies. */
void SNDDMA_Shutdown(void);
int SNDDMA_HasShutdownRun(void);

static void M4_ClientExitReceipts(const char *why) {
	HLog("M5B19 exit receipts via %s", why ? why : "loop_exit");
	/* 1. Witness first — unchanged call, unchanged semantics. */
	JKWitnessShutdown();
	/* 2. Sound receipt — only if the engine sequence never ran
	 * it (R3/R4 set the flag themselves; the query then skips
	 * the duplicate, so SNDSHUTDOWN appears exactly once). */
	if (!SNDDMA_HasShutdownRun()) {
		SNDDMA_Shutdown();
	}
}

void M4_RunClient(void) {
	char cmdline[1024];
	strncpy(cmdline, M4_CMDLINE, sizeof(cmdline) - 1);
	cmdline[sizeof(cmdline) - 1] = 0;

	HLog("M4 client boot: Com_Init cmdline = \"%s\"", cmdline);
	/* M5B14 Change 3 (exit-funnel-final.md §3 item 4): the
	 * recovery pad is armed BEFORE JKWitnessInit() — do not
	 * "restore" the M5B12 order. The sampler still starts
	 * before Com_Init (the reason for the original order is
	 * preserved; only the pad moved), but a Sys_Error landing
	 * in the init window now reaches the recovery branch
	 * instead of the unarmed R7 abort. A pre-init landing is
	 * safe: the funnel's JKWitnessShutdown() is a no-op before
	 * init via its existing jkWitThread != NULL guard, and the
	 * funnel's sound call is gated on the has-run flag. */
	g_m4ExitKind = M4_EXIT_NONE;
	if (setjmp(g_m4Recovery) != 0) {
		/* Sys_Error / Sys_Quit landed here. */
		g_m4RecoveryArmed = false;
		if (g_m4ExitKind == M4_EXIT_QUIT) {
			HLog("M4 client exit via Sys_Quit (clean)");
		} else {
			HLog("M4 client exit via Sys_Error: %s", g_m4ExitMessage);
		}
		jkProfReport("exit"); /* M5B38: timers survive a failed load */
		M4_ClientExitReceipts("sys_error");	/* M5B14: W31END + SNDSHUTDOWN, tail of log on R5 */
		return;
	}
	g_m4RecoveryArmed = true;

	/* M5B12 Item 2 (THE WITNESS): the sampler starts BEFORE
	 * Com_Init, so it spans every load this boot makes; it is
	 * stopped only through the M5B14 exit-receipts funnel
	 * (the recovery-branch return and the post-loop
	 * fallthrough above/below). Nothing in any load path
	 * joins it. */
	JKWitnessInit();
	/* M4-7 (via m4-7-clamp.patch): the M4-5 DEMOTE A/B phase-A
	 * HLog that stood here is DELETED with the demote rebuild
	 * (cheatsheet-texture-audit.md). There is no phase A: the
	 * clamp is unconditional from the first bind — NoMip
	 * textures sample level 0 only, on their load-time bytes. */
	HLog("M4-7: clamp build — NoMip textures pinned to maxLevel 0 from first bind, load-time bytes untouched (no phase A/B, no demote switch)");
	M4_LoadStage(24, "Com_Init entered (real client)");

	/* M5B4 PARACHUTE (menu-path load headroom): gate runs 4 and 6
	 * convicted a deterministic menu-path load failure the cold
	 * +map loads never hit — deep in academy5's load (renderer
	 * texture phase), a 1,048,621-byte Z_Malloc (TAG_FILESYS) fails
	 * with the 96 MiB main heap at 95.9 MB used / 4.68 MB free in
	 * 8,419 blocks: no contiguous hole big enough. The menu-first
	 * path reaches the load with the menu's full resident set in
	 * the heap; the cold path loaded before that set existed.
	 * Reserve one contiguous 3 MiB block NOW, while the heap is
	 * fresh, and release it the moment a load starts: the
	 * release re-opens a >=3 MiB contiguous hole exactly when
	 * the load's large FS reads arrive. If the reserve itself
	 * fails, log it and continue without — the menu still
	 * works; only the load is exposed. (M5B11: the release is
	 * fired by M5_LoadStartedHook at the load's CM claim, not
	 * by frame-loop state polling — see the header note.) */
	s_parachute = malloc(3u * 1024u * 1024u);
	HLog("M5B4 PARACHUTE: %s (3 MiB contiguous, held until load start)",
		 s_parachute ? "reserved at boot" : "RESERVE FAILED — continuing without");

	StackMark("before Com_Init");
	Com_Init(cmdline);
	Cvar_Get("r_jkVramTex", "1", 0);	/* M5B62 VRAMTEX: not archived, so the default reaches every run */
	Cvar_Get("r_jkMips", "1", 0);	/* M5B63 MIPS: distance copies after each load; 0 = off (not archived) */
	Cvar_Get("r_jkMipAB", "1", 0);	/* M5B63 MIPAB: switch them off and on in the first minute to measure */
	/* M5B61 HANGWATCH test only: "jk_teststall" keeps the game thread busy
	 * for 9 s without passing a stage mark, so the watchdog can be checked.
	 * Nothing in the game calls it. */
	Cmd_AddCommand("jk_teststall", [](void) {
		HLog("M5B61 HANGWATCH test: game thread busy for 9 s");
		const u64 end = svcGetSystemTick() + 9ULL * 268111856ULL;
		volatile unsigned spin = 0;
		while (svcGetSystemTick() < end) spin++;
	});
	/* JK M5B52 LOWSPEC: confirm the lowered settings took (an archived
	 * config or a latch could otherwise leave the PC defaults). */
	HLog("M5B52 LOWSPEC r_subdivisions=%d r_detailtextures=%d r_dynamiclight=%d r_surfaceSprites=%d r_flares=%d cg_marks=%d r_picmip=%d",
	     Cvar_VariableIntegerValue("r_subdivisions"), Cvar_VariableIntegerValue("r_detailtextures"),
	     Cvar_VariableIntegerValue("r_dynamiclight"), Cvar_VariableIntegerValue("r_surfaceSprites"),
	     Cvar_VariableIntegerValue("r_flares"), Cvar_VariableIntegerValue("cg_marks"),
	     Cvar_VariableIntegerValue("r_picmip"));
	/* JK M5B53 BINDS: what the 3DS buttons' keys do with this player's
	 * own config (button -> key per sys_3ds_input.cpp). */
	{
		extern const char *Key_GetBinding( int keynum );
		static const struct { int key; const char *btn; } kb[] = {
			{ A_ENTER, "A" }, { A_SPACE, "X" }, { A_TAB, "Y" }, { 'c', "B(game)/L-hold" },
			{ A_MOUSE1, "ZR" }, { A_MOUSE2, "ZL" }, { 'f', "R" }, { 'l', "L-tap" },
			{ ']', "DPAD-UP" }, { '[', "DPAD-DOWN" }, { 'q', "DPAD-LEFT" }, { 'e', "DPAD-RIGHT" },
			{ A_CURSOR_UP, "PAD-UP" }, { A_CURSOR_DOWN, "PAD-DOWN" }, { 'a', "PAD-LEFT" }, { 'd', "PAD-RIGHT" },
			{ A_SHIFT, "WALK" },
		};
		char line[768]; size_t n = 0;
		n += snprintf(line + n, sizeof(line) - n, "M5B53 BINDS");
		for (size_t i = 0; i < sizeof(kb) / sizeof(kb[0]) && n < sizeof(line) - 48; i++) {
			const char *b = Key_GetBinding(kb[i].key);
			n += snprintf(line + n, sizeof(line) - n, " %s=%s", kb[i].btn, (b && *b) ? b : "(none)");
		}
		HLog("%s", line);
	}
	StackMark("after Com_Init");

#ifdef M5_CMPROBE
	/* M5 rung 0: exercise only the real client's CM loader and zone
	 * allocator before the normal frame loop. No server spawn, no map
	 * command, no game/cgame initialisation and no savegame contact. */
	M5_CMProbe();
#endif

	HLog("M4 main loop: entering Com_Frame loop (state=%d)", M4_CLSState());

	unsigned frames = 0;
	bool menuLogged = false;
	bool mapLogged = false;     /* M5 rung 1: M5 MAP REACHED printed */
	bool mapMissLogged = false; /* M5 rung 1: M5 MAP NOT REACHED printed */
	bool ingamePanelLogged = false; /* JK M5B30 T3: panel INGAME hook latch */
	bool prevLoadStarted = false;   /* JK M5B30 T3: load-start edge (latch re-arm) */
	/* M5B11: loadStarted/loadStartFrame are the file statics
	 * s_loadStarted/s_loadStartFrame now — set by
	 * M5_LoadStartedHook from inside the load, not by this
	 * loop's state polling (see the header note). */
	int menuFrames = 0; /* M4-4: Com_Frame count since MENU REACHED (arm sequencer) */
	u64 loopT0 = osGetTime();
	u64 lastReport = loopT0;
	while (!g_m4ExitRequested) {
		const u64 jkaFrameT0 = svcGetSystemTick(); /* M5B14 FRAMEHIST */
		JkSlowSnap jkSlow0 = {};
		if (mapLogged) JK_SlowSnap(jkSlow0);
		Com_Frame();
		JK_FrameDone();	/* M5B61 HANGWATCH */
		if (JK_InLoad() && M4_CLSState() == CA_ACTIVE) {
			JK_SetInLoad(0);
			/* M5B62 VRAMTEX: count which textures this level draws most,
			 * then move them into VRAM (gl_texture.c); r_jkVramTex 0 = off */
			jkaGLVramArm(Cvar_VariableIntegerValue("r_jkVramTex"));
			/* M5B63 MIPS: then build distance copies of what it draws */
			jkaGLMipArm(Cvar_VariableIntegerValue("r_jkMips"));
			jkaGLMipSample(1);
			s_mipWin = 0;
		}
		if (mapLogged) {
			/* M5B60: in ms. Up to M5B59 this divided osGetTime's milliseconds
			 * by 1000, so every frame landed in the <=16.7 bucket and "worst"
			 * was in seconds. */
			const double jkaFrameMs = (double)(svcGetSystemTick() - jkaFrameT0) / 268111.856;
			/* M5B60 SLOWFRAME: a frame at least 1.8x the running average and
			 * over 70 ms; at most one line every 30 frames, and the line says
			 * how many slow frames it left out since the last one. */
			if (M4_CLSState() == CA_ACTIVE && s_slowAvgMs > 0.0 && jkaFrameMs > 70.0 &&
				jkaFrameMs > s_slowAvgMs * 1.8) {
				if (frames - s_slowLastFrame >= 30) {
					JkSlowSnap z; JK_SlowSnap(z);
					const double tpm = 268111.856;
					#define JKD(f) ((double)(z.f - jkSlow0.f) / tpm)
					#define JKP(i) ((double)(z.prof[i] - jkSlow0.prof[i]) / tpm)
					#define JKF(i) ((double)(z.ft[i] - jkSlow0.ft[i]) / tpm)
					HLog("M5B60 SLOWFRAME f=%u ms=%.0f avg=%.0f | game=%.1f server-rest=%.1f client=%.1f (scene=%.1f sound=%.1f) gpuwait=%.1f capsleep=%.1f input+cmds=%.1f untimed=%.1f | "
						 "renderer front=%.1f world=%.1f ghoul2=%.1f other=%.1f present=%.1f | "
						 "fileread=%.1f (%u) imgdecode=%.1f (%u) upload=%.1f etc1=%.1f texpack=%.1f shaderparse=%.1f (%u) sndreg=%.1f (%u) modelreg=%.1f (%u) | logwait=%.1f save=%.1f (%u) skipped=%u",
						 frames, jkaFrameMs, s_slowAvgMs,
						 JKD(game), JKD(sv) - JKD(game), JKD(cl), JKD(scr), JKD(snd), JKD(bw), JKD(sleep), JKD(input),
						 jkaFrameMs - JKD(sv) - JKD(cl) - JKD(sleep) - JKD(input),
						 JKF(JKA_FT_FRONT), JKF(JKA_FT_WORLD), JKF(JKA_FT_GHOUL2), JKF(JKA_FT_OTHER), JKF(JKA_FT_PRESENT),
						 JKP(JKP_FSREAD), z.profN[JKP_FSREAD] - jkSlow0.profN[JKP_FSREAD],
						 JKP(JKP_IMGDECODE), z.profN[JKP_IMGDECODE] - jkSlow0.profN[JKP_IMGDECODE],
						 JKP(JKP_IMGUPLOAD), JKP(JKP_ETC1), JKP(JKP_PNGDECODE),
						 JKP(JKP_SHADERPARSE), z.profN[JKP_SHADERPARSE] - jkSlow0.profN[JKP_SHADERPARSE],
						 JKP(JKP_SNDREG), z.profN[JKP_SNDREG] - jkSlow0.profN[JKP_SNDREG],
						 JKP(JKP_MODELREG), z.profN[JKP_MODELREG] - jkSlow0.profN[JKP_MODELREG],
						 JKD(logsync), JKD(save), z.saves - jkSlow0.saves, s_slowSkipped);
					#undef JKD
					#undef JKP
					#undef JKF
					s_slowLastFrame = frames; s_slowLogged++; s_slowSkipped = 0;
				} else {
					s_slowSkipped++;
				}
			}
			if (M4_CLSState() == CA_ACTIVE) {
				/* average over ~30 frames; one hitch moves it only a little */
				const double capped = jkaFrameMs > 250.0 ? 250.0 : jkaFrameMs;
				s_slowAvgMs = (s_slowAvgMs == 0.0) ? capped : s_slowAvgMs + (capped - s_slowAvgMs) / 30.0;
			} else {
				s_slowAvgMs = 0.0;	/* loading or a cutscene: start afresh */
			}
			if (jkaFrameMs > s_frameWorstMs) s_frameWorstMs = jkaFrameMs;
			s_frameHist[jkaFrameMs <= 16.7 ? 0 : jkaFrameMs <= 33.3 ? 1 : jkaFrameMs <= 50.0 ? 2 : 3]++;
		}
		/* M5B14 integration — bottom-UI frame-loop poll: A1's one
		 * sanctioned JKBtm_SetWitnessLive caller, the PAUSED /
		 * CREATION landmarks the module cannot see from its own
		 * files, and the LOADING counts feed (BSP DONE = the CM
		 * claim serve the load-start hook witnessed; ENTITIES has
		 * no truthful host-visible source yet, so it feeds -1 and
		 * renders "-" per the honesty rule; ZONE is the zone
		 * layer's live figure). All setters are change-compared. */
		JKBtm_SetWitnessLive(JKWitnessStreamLive());
		if (mapLogged) {
			JKBtm_SetState((M4_KeyCatchers() & KEYCATCH_UI) ? JKBTM_PAUSED : JKBTM_INGAME);
		} else if (menuLogged && M4_CLSState() == CA_DISCONNECTED) {
			/* CREATION discriminator, recency form (gate fix):
			 * jkaGLDebugPreviewSeen() is a latch and the census
			 * counts any engine sub-rect submit, so a bare latch
			 * read parks the UI in CREATION for the whole menu
			 * session (observed in the M5B14G gate soak). The
			 * creation preview redraws continuously (the model
			 * turntable), so CREATION = the preview submit count
			 * moved within the last 90 frames. The GL layer now
			 * excludes the bottom hook's own submits from the
			 * census, so the count is engine-only. */
			static unsigned s_prevSubmits = 0;
			static int s_prevChangeFrame = -1000000;
			unsigned pvSubmits = 0, pvVerts = 0;
			jkaGLDebugPreviewDraws(&pvSubmits, &pvVerts);
			if (pvSubmits != s_prevSubmits) {
				s_prevSubmits = pvSubmits;
				s_prevChangeFrame = frames;
			}
			if (frames - s_prevChangeFrame <= 90)
				JKBtm_SetState(JKBTM_CREATION);
			else
				JKBtm_SetState(JKBTM_MENU); /* change-compared: free */
		}
		if (s_loadStarted && !mapLogged) {
			JKBtm_SetCounts(1, -1, -1, (float)M5B14_ZoneLiveBytes() / 1048576.0f);
		}
		frames++;
		s_frameNow = frames;	/* M5B11: the load-start hook anchors to this */
		/* M5 rung 1 MAP watchdog (m5-plan.md §6.2 E13): CA_ACTIVE
		 * (connstate_t == 7, q_shared.h) means server + game +
		 * cgame init completed and the client primed. The zone dump
		 * + stack watermark + sound census are the rung's memory
		 * payload, taken at the first active frame. */
		if (!mapLogged) {
			int st = M4_CLSState();
			/* M5B11: the M5B4 parachute-release block and the
			 * M5B4/M5B5 LOAD STARTED state-poll triggers that
			 * stood here are REMOVED — both polled connection
			 * states between frames, and the SP load presents
			 * no such boundary (see the header note and
			 * M5_LoadStartedHook). The parachute release and
			 * the witness now fire from the load's CM claim;
			 * this loop only reads the statics the hook sets
			 * (the NOT REACHED budget below). */
			/* QUIET SCREENS (M5 rung 1): the bottom screen's one
			 * status line tracks the load while it runs. HStatus
			 * redraws only on change, so polling per frame here
			 * costs nothing after the first call. The loadscreen's
			 * LOAD line keeps its own row during the load. M5B4:
			 * the strings are generic — with a menu-first boot the
			 * host does not know (and must not presume) which map
			 * the player picked. */
			if (st == CA_LOADING || st == CA_PRIMED || st == CA_CINEMATIC) {
				HStatus("Loading...");
			}
			if (st == CA_ACTIVE) {
				mapLogged = true;
				HStatus("In game");
				JKBtm_SetState(JKBTM_INGAME); /* M5B14 Lane D step 5 landmark */
				HLog("M5 MAP REACHED state=%d frames=%u", st, frames);
				jkProfReport("mapreached"); /* M5B37 LOADPROF */
				StackMark("at M5 MAP REACHED");
				HLog("M5 MAPZONE post-load zone dump follows (zone_details)");
				Cbuf_AddText("zone_details\n");
				Cbuf_Execute();
				HLog("M5 SOUND CENSUS CG_S_REGISTERSOUND calls during load = %d (M5B19: s_initsound 1, NDSP backend)",
					 M5_CGRegisterSoundCount());
				/* M5B4 RING: the staging ring's since-boot record at
				 * the moment the level is up — high-waters prove
				 * submissions appended (a single draw's footprint
				 * is far below these), the flush count names how
				 * many wraps fenced before reusing ring space. */
				{
					unsigned rvh, rih, rfl;
					jkaGLDebugRingStats(&rvh, &rih, &rfl);
					HLog("M5B4 RING at MAP REACHED (since boot): vertex high-water=%u/65536 index high-water=%u/65536 flushes=%u",
						 rvh, rih, rfl);
				}
				/* M5B4 COPY RELEASE: retained level-0 CPU copies
				 * freed at build (mip-chain/ETC builds) since boot —
				 * the main-heap headroom the menu-path load needed
				 * (gate runs 4/6/7). */
				{
					unsigned crel; size_t cbytes;
					jkaGLDebugCopyStats(&crel, &cbytes);
					HLog("M5B4 COPY RELEASE at MAP REACHED (since boot): copies released=%u bytes returned=%u",
						 crel, (unsigned)cbytes);
				}
				/* JK M5B31 T1/R5: the ETC encode aggregate, on
				 * the COPY RELEASE line's cadence and place —
				 * the load's encode share, measured on hardware
				 * for the first time (lane 4 R5 / lane 7). */
				{
					unsigned ecalls, ems, eblocks;
					jkaGLDebugEtcStats(&ecalls, &ems, &eblocks);
					HLog("M5B31 ETCENCODE at MAP REACHED (since boot): calls=%u ms=%u blocks=%u",
						 ecalls, ems, eblocks);
				}
				/* M5B7 Item 1: thread/core census in game — the
				 * skin worker's job totals and tick split land
				 * here, next to the load's other receipts. */
				JKLogThreadCensus("in game");
				/* M5B14 Lane G: the in-game instrument bundle
				 * starts here — SKINCHK re-armed so >=1 in-game
				 * MATCH set prints, TEXFRAME/FRAMET/G2 baselines
				 * reset so the first window is purely in-game. */
				JKA_SkinChkRearmInGame();
				BundleSnapReset();
				s_lastBundleFrame = frames;
				HLog("M5B19 INSTRUMENTS in-game bundle armed (FRAMET G2COST SKINFRAME/SKINCHK ctx=ingame LOGICT TEXFRAME RE FRAMEHIST; async A/B + r_lodbias preseed windows cycle per window)");
			} else if (!mapMissLogged && s_loadStarted && frames - s_loadStartFrame >= M5_MAP_FRAME_BUDGET) {
				mapMissLogged = true;
				HLog("M5 MAP NOT REACHED lastState=%d frames=%u (budget %d from LOAD START exhausted; loop continues)",
					 st, frames, M5_MAP_FRAME_BUDGET);
				StackMark("at M5 MAP NOT REACHED");
			}
			/* JK M5B30 T3 — the panel's INGAME hook. Through
			 * M5B29 the MAP REACHED block above was the panel's
			 * only INGAME caller, and it is gated on CA_ACTIVE.
			 * B29's hardware run completed its load, autosaved
			 * and played its opening cinematic at CA_PRIMED /
			 * CA_CINEMATIC, then died ~7 s in — CA_ACTIVE never
			 * occurred, MAP REACHED never printed, and the
			 * panel sat in LOADING for the whole run
			 * (hardware-verdict-m5b29.md section 6). The load
			 * is DONE at CA_PRIMED (gamestate in, first frame
			 * pending — the harness's own load bracket closes
			 * there), so the panel's transition latches at the
			 * first of CA_PRIMED / CA_CINEMATIC / CA_ACTIVE
			 * after a load start, logged with its trigger
			 * state. The MAP REACHED landmark itself does not
			 * move: the instrument bundle above stays
			 * CA_ACTIVE-gated, and the per-frame poll's
			 * PAUSED/INGAME discipline still takes over once
			 * mapLogged sets. The latch re-arms on each load
			 * start's rising edge. */
			if (s_loadStarted && !prevLoadStarted) {
				ingamePanelLogged = false;
			}
			prevLoadStarted = s_loadStarted;
			if (!ingamePanelLogged && s_loadStarted &&
				(st == CA_PRIMED || st == CA_CINEMATIC || st == CA_ACTIVE)) {
				ingamePanelLogged = true;
				JKBtm_SetState(JKBTM_INGAME);
				HLog("M5B30 JKBTM INGAME hook fired at map entry state=%d frames=%u (panel leaves LOADING; M5 MAP REACHED remains the CA_ACTIVE landmark)",
					 st, frames);
				JK_SaveUsedFiles(); /* M5B55 FILESUSED: the level's file list to SD */
			}
		}
		if (!menuLogged && frames >= 300) {
			int state = M4_CLSState();
			int catchers = M4_KeyCatchers();
			if (state == CA_DISCONNECTED && (catchers & KEYCATCH_UI)) {
				u64 ms = osGetTime() - loopT0;
				HLog("LOADSTAGE 100%% UI init complete / menu frames presenting (log-only: in-loop LoadScreen drawing suspended — see work notes, present-freeze probe)");
				HLog("M4 MENU REACHED state=CA_DISCONNECTED frames=%u fps=%.1f keyCatchers=0x%x",
					 frames, ms ? (double)frames * 1000.0 / (double)ms : 0.0, catchers);
				menuLogged = true;
				/* M5B7 Item 5: the menu status line carries the
				 * build tag (g_m4BuildTag — the same source the
				 * log filename and header derive from). */
				HStatus("Jedi Knight %s - menu", g_m4BuildTag);
				JKBtm_SetState(JKBTM_MENU); /* M5B14 Lane D step 5 landmark */
				/* M5B7 Item 1: thread/core census at the menu. */
				JKLogThreadCensus("at menu");
				/* M4-4 FIX 1 — yellow bar (m4-3-yellowbar.md, verdict
				 * §9.2): the bar is the host loadscreen's 88%
				 * progress-fill, still sitting in the presented frame
				 * because menu frames never clear and the 100% stage
				 * is log-only. Present ONE clean opaque frame now,
				 * before the menu's own frames accumulate: clear
				 * colour + depth in the currently open frame (the
				 * WIN_Present discipline leaves one open), present
				 * it, and re-open the next frame for the client.
				 * No loadscreen residue — fill, track, or background
				 * — can survive this present. (The splash goes with
				 * it: it was the same residue class, and the menu
				 * now accumulates on black.) */
				jkaGLClearColor(0.0f, 0.0f, 0.0f, 1.0f);
				jkaGLClearDepth(1.0);
				jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
				jkaGL_PlatformPresent(0);
				jkaGL_PlatformBeginFrame();
				HLog("M4 MENU CLEAN FRAME: clear+present at menu entry — loadscreen residue (yellow bar) cannot survive (M4-4)");
				/* M4-3 submit census (kept, periodic): logs the next
				 * 80 submits, one line each — see the M4-3 impl doc
				 * for why the census replaced the one-shot arms. */
				jkaGLDebugArmCensus(80);
				HLog("M4 CENSUS ARMED: next 80 submits logged with rect/tex/mean/colour (M4-3, kept in M4-4)");
				/* M4-4 CENSUS2 (art-absence §7 P1): 40 submits with
				 * the emitted-state fields the census never logged.
				 * The frame arms (B depth kill / C emit-all /
				 * D isolation / E cinematic freeze) are driven by
				 * the sequencer below, one menu frame each. */
				jkaGLDebugArmCensus2(40);
				HLog("M4 CENSUS2 ARMED: next 40 submits logged with emitted-state fields (M4-4 P1)");
			} else if ((frames % 300) == 0) {
				HLog("M4 watchdog: frames=%u state=%d keyCatchers=0x%x (menu condition not met yet)",
					 frames, state, catchers);
			}
		}
		/* M4-4 arm sequencer (art-absence §7 + verdict §9b): one arm
		 * per menu frame, set here so it governs the NEXT Com_Frame's
		 * submits. Menu frames never clear, so art that lands during
		 * an armed frame persists on screen — Nate's single photo,
		 * taken after the sequence, reads the accumulated result,
		 * and these markers name which arm was live for each frame:
		 *   B (next frame): depth kill-switch — depth convicted or
		 *      dead for good (P2).
		 *   C (frame after): emit-everything — emit-diffing/shadow
		 *      desync convicted or dead (P3).
		 *   D (frame after): isolation — ONLY submit #6 (fullscreen
		 *      main_background, the highest-signal victim) draws;
		 *      inter-submit interference convicted or dead (P5).
		 *   E (frames 6..1206): cinematic TexSub freeze — the
		 *      corner block must stop changing while the menu keeps
		 *      animating; if it does, the block IS tex 2056 (§9b). */
		if (menuLogged) {
			menuFrames++;
			if (menuFrames == 1) {
				jkaGLDebugSetDepthKill(1);
				HLog("M4-4 ARM B ON: depth kill-switch governs the NEXT menu frame (art-absence P2)");
			} else if (menuFrames == 2) {
				jkaGLDebugSetDepthKill(0);
				jkaGLDebugSetEmitAll(1);
				HLog("M4-4 ARM B OFF / ARM C ON: emit-everything governs the NEXT menu frame (art-absence P3)");
			} else if (menuFrames == 3) {
				jkaGLDebugSetEmitAll(0);
				jkaGLDebugSetIsolateSubmit(6);
				HLog("M4-4 ARM C OFF / ARM D ON: isolation — only submit #6 draws in the NEXT menu frame (art-absence P5)");
			} else if (menuFrames == 4) {
				jkaGLDebugSetIsolateSubmit(-1);
				HLog("M4-4 ARM D OFF: arms B-D complete — all submits draw normally from here");
			} else if (menuFrames == 6) {
				jkaGLDebugSetTexSubFreeze(1);
				HLog("M4-4 ARM E ON: cinematic TexSub freeze — the corner block must stop changing (verdict 9b)");
			} else if (menuFrames == 30) {
				/* M4-7 (via m4-7-clamp.patch): this slot held the
				 * M4-5 demote A/B phase-B flip. It is DELETED with
				 * the demote rebuild (cheatsheet-texture-audit.md):
				 * jkaGLDebugSetDemoteEnabled no longer exists.
				 * The clamp build has no phase B — NoMip textures
				 * carry maxLevel = 0 from their first bind, on
				 * their load-time bytes. This line marks the
				 * point in the sequence so the log reader is not
				 * left looking for the flip. */
				HLog("M4-7: clamp build — no demote phase B at this point in the sequence (deleted with the rebuild; CLAMP lines at load/bind are the NoMip record)");
			} else if (menuFrames == 1206) {
				jkaGLDebugSetTexSubFreeze(0);
				HLog("M4-4 ARM E OFF: cinematic freeze window ended (texSubFrozen=%u)", jkaGLDebugTexSubFrozen());
			}
		}
		/* Visual probe (Azahar run 4): two unmistakable load-bar
		 * positions after menu-reached. If the display tracks them,
		 * presents flip fine and any menu-rendering issue is in the
		 * client's drawing, not the present path. */
		/* (probes removed: in-loop LoadScreen drawing is the prime
		 * suspect for the present freeze — see work notes) */
		u64 now = osGetTime();
		if (now - lastReport >= 10000) {
			lastReport = now;
			u64 ms = now - loopT0;
			/* Draw-activity probe: layer submit counters since last
			 * report — distinguishes "backend not drawing" from
			 * "drawing but not displaying". */
			JkaGlSubmitStats ls;
			unsigned rvh, rih, rfl;
			unsigned crel; size_t cbytes;
			unsigned pvsub, pvverts;
			jkaGLDebugGetSubmitStats(&ls);
			jkaGLDebugResetSubmitStats();
			jkaGLDebugRingStats(&rvh, &rih, &rfl);
			jkaGLDebugCopyStats(&crel, &cbytes);
			jkaGLDebugPreviewDraws(&pvsub, &pvverts);
			/* M5B15 F2 readout: the bottom UI's draw/transfer
			 * counters ride this line so the Azahar gate can
			 * separate "the hook never draws" from "it draws
			 * but the bottom target never presents" without a
			 * clean exit (the JKBTM exit stats need one). */
			int btmDraws = 0, btmTransfers = 0;
			JKBtm_Stats(&btmDraws, &btmTransfers);
			HLog("M4 frames=%u elapsed=%llu ms fps=%.1f state=%d draws(submits w/g=%u/%u verts=%u fetchVerts=%u) layerFrames=%u texSubApplied=%u texSubDropped=%u texSubFrozen=%u ring(vHigh=%u iHigh=%u flushes=%u) copiesReleased=%u(%uB) previewDraws=%u(%u verts) btmDraws=%d btmTransfers=%d", frames,
				 (unsigned long long)ms, ms ? (double)frames * 1000.0 / (double)ms : 0.0,
				 M4_CLSState(), ls.submits[0], ls.submits[1],
				 ls.verts[0] + ls.verts[1], ls.fetchVerts,
				 jkaGL_PlatformFrameCount(),
				 jkaGLDebugTexSubApplied(), jkaGLDebugTexSubDropped(),
				 jkaGLDebugTexSubFrozen(), rvh, rih, rfl, crel, (unsigned)cbytes,
				 pvsub, pvverts, btmDraws, btmTransfers);
			JK_LastWords_Census(mapLogged ? "in game" : "before the map"); /* M5B49 */
			/* M5B14 Lane G: the eight-instrument bundle, in-game
			 * only (ingame-perf-plan §3 gate: a MAP REACHED log
			 * missing any of these is a failed gate). */
			if (mapLogged) {
				const unsigned wf = frames - s_lastBundleFrame;
				if (wf > 0) {
					const double wallMs = 10000.0 / (double)wf;
					double sec[JKA_FT_N];
					for (int i = 0; i < JKA_FT_N; i++)
						sec[i] = (double)(jkaFtTicks[i] - s_ftSnap[i]) / 268123.480 / (double)wf;
					const double resid = wallMs - (sec[JKA_FT_FRONT] + sec[JKA_FT_WORLD] + sec[JKA_FT_GHOUL2] + sec[JKA_FT_OTHER] + sec[JKA_FT_PRESENT] + sec[JKA_FT_HARNESS]);
					float gpuDraw = 0.0f, gpuProc = 0.0f; unsigned asyncMiss = 0;
					jkaGLDebugGpuTimes(&gpuDraw, &gpuProc);
					const int asyncWas = jkaGLDebugFrameBeginAsync(&asyncMiss);
					cvar_t *lodBias = Cvar_Get("r_lodbias", "0", 0);
					cvar_t *lodScale = Cvar_Get("r_lodscale", "10", 0);
					HLog("M5B19 FRAMET win=%uf wall=%.2f front=%.2f world=%.2f ghoul2=%.2f other=%.2f present=%.2f harness=%.2f resid=%.2f surfs(w/g/o)=%.1f/%.1f/%.1f g2surf=%.2f g2flush=%.2f wflush=%.2f shade=%.2f draws=%u gpudraw=%.2f gpuproc=%.2f async=%d asyncmiss=%u",
						 wf, wallMs, sec[JKA_FT_FRONT], sec[JKA_FT_WORLD], sec[JKA_FT_GHOUL2], sec[JKA_FT_OTHER], sec[JKA_FT_PRESENT], sec[JKA_FT_HARNESS], resid,
						 (double)(jkaFtSurfs[JKA_FT_WORLD] - s_ftSurfSnap[JKA_FT_WORLD]) / (double)wf,
						 (double)(jkaFtSurfs[JKA_FT_GHOUL2] - s_ftSurfSnap[JKA_FT_GHOUL2]) / (double)wf,
						 (double)(jkaFtSurfs[JKA_FT_OTHER] - s_ftSurfSnap[JKA_FT_OTHER]) / (double)wf,
						 sec[JKA_FT_G2SURF], sec[JKA_FT_G2FLUSH], sec[JKA_FT_WFLUSH], sec[JKA_FT_SHADE],
						 ls.submits[0] + ls.submits[1], gpuDraw, gpuProc, asyncWas, asyncMiss);
					for (int sl = 0; sl < JKA_G2_MAX_SLOTS; sl++) {
						const char *model = jkaG2SlotModel(sl);
						if (!model || !model[0]) continue;
						HLog("M5B19 G2COST slot=%d model=%s skel=%.3f ms/f skin=%.3f ms/f verts=%.0f/f skelcalls=%u lodbias=%d lodscale=%.1f",
							 sl, model,
							 (double)jkaG2SkelTicks[sl] / 268123.480 / (double)wf,
							 (double)jkaG2SkinTicks[sl] / 268123.480 / (double)wf,
							 (double)jkaG2SkinVerts[sl] / (double)wf,
							 (unsigned)jkaG2SkelCalls[sl], lodBias->integer, lodScale->value);
					}
					HLog("M5B19 LOGICT sv=%.2f game=%.2f collide_events=%u collide_ms=%.2f",
						 (double)(jkaLogicSvTicks - s_logicSvSnap) / 268123.480 / (double)wf,
						 (double)(jkaLogicGameTicks - s_logicGameSnap) / 268123.480 / (double)wf,
						 (unsigned)(jkaLogicCollideEvents - s_collideEvSnap), (double)(jkaLogicCollideTicks - s_collideTkSnap) / 268123.480 / (double)wf);
					/* M5B61: per window now. Up to M5B60 collide_events and
					 * collide_ms were counted from boot, so collide_ms was the
					 * whole session's trace time over this window's frames. */
					s_collideEvSnap = jkaLogicCollideEvents; s_collideTkSnap = jkaLogicCollideTicks;
					{ extern void SV_TraceByReport(unsigned frames); SV_TraceByReport(wf); }	/* M5B61 TRACEBY */
					/* M5B55 CLSPLIT: client side, ms per frame. cgame (scene
					 * building, effects) is scr minus FRAMET's renderer sections. */
					HLog("M5B55 CLSPLIT cl=%.2f scr=%.2f snd=%.2f (ms/frame; cgame+client draw = scr - front-world-ghoul2-other-present)",
						 (double)(jkaLogicClTicks - s_logicClSnap) / 268123.480 / (double)wf,
						 (double)(jkaLogicScrTicks - s_logicScrSnap) / 268123.480 / (double)wf,
						 (double)(jkaLogicSndTicks - s_logicSndSnap) / 268123.480 / (double)wf);
					/* M5B57 CGSPLIT: cgame's frame by part, ms per frame. portal and
					 * draw include the renderer's scene setup they call. */
					{ double c[8]; for (int i = 0; i < 8; i++) c[i] = (double)(jkaCgTicks[i] - s_cgSnap[i]) / 268123.480 / (double)wf;
					  HLog("M5B57 CGSPLIT cg=%.2f snap+predict=%.2f portal=%.2f ents=%.2f marks+misc=%.2f fx=%.2f localents=%.2f draw=%.2f rest=%.2f",
						   c[7], c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7] - (c[0]+c[1]+c[2]+c[3]+c[4]+c[5]+c[6])); }
					{ unsigned tu = 0, tb = 0; unsigned long long tt = 0;
					  jkaGLDebugTexFrameStats(&tu, &tb, &tt);
					  HLog("M5B19 TEXFRAME uploads=%u bytes=%u ms=%.2f", tu, tb, (double)tt / 268123.480); }
					HLog("M5B19 RE submits=%u verts=%u fetchVerts=%u fetchUnique=%u emits=%u fetchms=%.2f emitms=%.2f drawms=%.2f beginwaitms=%.2f (M5B57: GL layer ms per frame; fetch includes the begin wait)",
						 ls.submits[0] + ls.submits[1], ls.verts[0] + ls.verts[1],
						 ls.fetchVerts, ls.fetchUniqueVerts, ls.emits[0] + ls.emits[1],
						 (double)ls.fetchTicks / 268123.480 / (double)wf, (double)ls.emitTicks / 268123.480 / (double)wf,
						 (double)ls.drawTicks / 268123.480 / (double)wf,
						 (double)(jkaGlBeginWaitTicks - s_beginWaitSnap) / 268123.480 / (double)wf);
					s_beginWaitSnap = jkaGlBeginWaitTicks;
					HLog("M5B19 FRAMEHIST le16=%u le33=%u le50=%u gt50=%u worst=%.2f",
						 s_frameHist[0], s_frameHist[1], s_frameHist[2], s_frameHist[3], s_frameWorstMs);
					BundleSnapReset();
					s_lastBundleFrame = frames;
					s_bundleWin++;
					{	/* M5B63 MIPAB: the window that just ended ran with the
						 * distance copies sampled or not; windows 3-8 of each
						 * level alternate (off, on, off, on, off, on), the rest on,
						 * so one console run measures what they save */
						unsigned mb = 0, mk = 0, mms = 0; int ms = 1;
						jkaGLMipStats(&mb, &mk, &mms, &ms);
						HLog("M5B63 MIPAB window %u of this level: distance copies %s; built so far %u textures (+%u KB) in %u ms",
							 s_mipWin, ms ? "ON" : "off", mb, mk >> 10, mms);
						s_mipWin++;
						const int ab = Cvar_VariableIntegerValue("r_jkMipAB");
						jkaGLMipSample(!(ab && s_mipWin >= 3 && s_mipWin <= 8 && (s_mipWin & 1)));
					}
					/* M5B60 KICKAB removed in M5B61: the early GPU start is off by
					 * default until a console run proves it (r_jkEarlyKick). */
					/* Optimisation #1(a): alternate the async
					 * FrameBegin A/B per window (window 0 = shipped
					 * SYNCDRAW control). #2(a): cycle the four
					 * ghoul2-crowd-research r_lodbias arms per
					 * window via cvar preseed (defaults unchanged
					 * outside the in-game A/B windows). */
#if JK_INGAME_AB
					s_asyncCur = (s_bundleWin % 2 == 1) ? 1 : 0;
					jkaGLDebugSetFrameBeginAsync(s_asyncCur);
					{ static const int armBias[4] = { 0, 1, 0, 1 };
					  static const int armScale[4] = { 10, 10, 20, 20 };
					  const int arm = (int)(s_bundleWin % 4);
					  char cmd[64];
					  snprintf(cmd, sizeof(cmd), "set r_lodbias %d\nset r_lodscale %d\n", armBias[arm], armScale[arm]);
					  Cbuf_AddText(cmd); Cbuf_Execute();
					  HLog("M5B19 PRESEED win=%u async=%d lodarm=%d (r_lodbias=%d r_lodscale=%d for the next window)", s_bundleWin, s_asyncCur, arm, armBias[arm], armScale[arm]); }
#endif /* JK_INGAME_AB */
				}
			}
		}
	}

	g_m4RecoveryArmed = false;
	u64 ms = osGetTime() - loopT0;
	JK_SaveUsedFiles(); /* M5B55 FILESUSED */
	HLog("M4 EXIT requested (START/HOME): frames=%u elapsed=%llu ms — leaving client loop cleanly",
		 frames, (unsigned long long)ms);
	M4_ClientExitReceipts(g_m4ExitParked ? "home_park" : "start_exit");	/* M5B14: W31END + SNDSHUTDOWN */
}
