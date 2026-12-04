/* M4 client boot loop — replaces shared/sys/sys_main.cpp's main().
 * Runs entirely on the harness worker thread (1 MiB stack, scope
 * §1.4h/R6): Com_Init and every Com_Frame, with the Sys_Error /
 * Sys_Quit recovery pad armed around the whole run and STACK
 * watermarks bracketing Com_Init.
 *
 * Baked command line (scope §3 M4-1; Nate's no-config-swap rule):
 *   +set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka
 *   +set com_bootlogo 0   (M11: suppress the openinglogos cinematic)
 *   +set s_initsound 0    (M5: S_Init early-returns; null SNDDMA)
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
 *   +map academy5         (M5 rung 1: appended LAST so it executes
 *                         after Com_Init's defaults; drives the full
 *                         SV_SpawnServer -> SV_InitGameProgs ->
 *                         CL_InitCGame path. M5_BADMAP_PROBE builds
 *                         swap in a nonexistent map instead — the
 *                         Gate 1B failure-path probe, a build-time
 *                         variant, never a config swap.)
 * Watchdog: after >=300 Com_Frame iterations with cls.state ==
 * CA_DISCONNECTED and the UI key catcher active, print the scope's
 * M4 MENU REACHED line exactly once. M5 rung 1 adds a second
 * watchdog: first CA_ACTIVE prints M5 MAP REACHED + a zone_details
 * dump + STACK watermark + the CG_S_REGISTERSOUND census; if
 * CA_ACTIVE is never reached within M5_MAP_FRAME_BUDGET frames,
 * M5 MAP NOT REACHED names the last state so a silent hang is
 * distinguishable from an ERR_DROP recovery in the log alone. */
#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h" /* Com_Init / Com_Frame */
#include "sys/sys_public.h"  /* Sys_Milliseconds */

#include "../source/harness_log.h"
#include "m4_platform.h"
#include "jka_gl.h"          /* M4-4: jkaGLClear* for the menu-entry clean frame */
#include "jka_gl_platform.h" /* JkaGlSubmitStats draw-activity probe + M4-4 arms */

/* M4-5 build copy: the M5 rung-1 M5_MAP_COMMAND ("+map academy5")
 * is REMOVED — M4-5 is a menu build; the client must idle at the
 * main menu for the demote A/B + arms, not load a map. */
#define M4_CMDLINE "+set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka " \
				   "+set com_bootlogo 0 +set s_initsound 0 +set r_picmip 1"

/* M5 rung 1: frames without CA_ACTIVE before the NOT REACHED line.
 * Azahar runs at ~30% speed and the full client load is long; the
 * gate allows >=600 s wall before judging a hang. At the ~13 fps
 * Azahar frame reports show, 9000 frames is ~11 minutes of wall —
 * generous, and the line is diagnostic only (the loop keeps going). */
#define M5_MAP_FRAME_BUDGET 9000

static void StackMark(const char *where) {
	volatile char spMark;
	HLog("STACK %s sp ~0x%08x (worker thread, 1 MiB stack)", where, (unsigned)(uintptr_t)&spMark);
}

void M4_RunClient(void) {
	char cmdline[1024];
	strncpy(cmdline, M4_CMDLINE, sizeof(cmdline) - 1);
	cmdline[sizeof(cmdline) - 1] = 0;

	HLog("M4 client boot: Com_Init cmdline = \"%s\"", cmdline);
	/* M4-5 DEMOTE A/B (hardware-verdict-m4-4.md §10 witness 2):
	 * phase A starts NOW, before any texture's first bind — the
	 * layer's demote switch defaults OFF, so every NoMip demote is
	 * held and the menu renders M4-3-style (correct content, mip-
	 * sampled font) until the sequencer flips phase B at menu
	 * frame 30. If phase A reads correct and phase B reads noise,
	 * the rebuild path stands convicted independent of checksums;
	 * if phase B reads crisp, the M4-5 retire fix holds. */
	HLog("M4-5 DEMOTE A/B phase A: demote OFF from boot (M4-3 behaviour) — pending demotes held until phase B at menu frame 30");
	M4_LoadStage(24, "Com_Init entered (real client)");

	g_m4ExitKind = M4_EXIT_NONE;
	if (setjmp(g_m4Recovery) != 0) {
		/* Sys_Error / Sys_Quit landed here. */
		g_m4RecoveryArmed = false;
		if (g_m4ExitKind == M4_EXIT_QUIT) {
			HLog("M4 client exit via Sys_Quit (clean)");
		} else {
			HLog("M4 client exit via Sys_Error: %s", g_m4ExitMessage);
		}
		return;
	}
	g_m4RecoveryArmed = true;

	StackMark("before Com_Init");
	Com_Init(cmdline);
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
	int menuFrames = 0; /* M4-4: Com_Frame count since MENU REACHED (arm sequencer) */
	u64 loopT0 = osGetTime();
	u64 lastReport = loopT0;
	while (!g_m4ExitRequested) {
		Com_Frame();
		frames++;
		/* M5 rung 1 MAP watchdog (m5-plan.md §6.2 E13): CA_ACTIVE
		 * (connstate_t == 7, q_shared.h) means server + game +
		 * cgame init completed and the client primed. The zone dump
		 * + stack watermark + sound census are the rung's memory
		 * payload, taken at the first active frame. */
		if (!mapLogged) {
			int st = M4_CLSState();
			if (st == CA_ACTIVE) {
				mapLogged = true;
				HLog("M5 MAP REACHED state=%d frames=%u", st, frames);
				StackMark("at M5 MAP REACHED");
				HLog("M5 MAPZONE post-load zone dump follows (zone_details)");
				Cbuf_AddText("zone_details\n");
				Cbuf_Execute();
				HLog("M5 SOUND CENSUS CG_S_REGISTERSOUND calls during load = %d (s_initsound 0, null backend)",
					 M5_CGRegisterSoundCount());
			} else if (!mapMissLogged && frames >= M5_MAP_FRAME_BUDGET) {
				mapMissLogged = true;
				HLog("M5 MAP NOT REACHED lastState=%d frames=%u (budget %d exhausted; loop continues)",
					 st, frames, M5_MAP_FRAME_BUDGET);
				StackMark("at M5 MAP NOT REACHED");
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
				/* M4-5 DEMOTE A/B phase B: ~2 s of phase-A menu is on
				 * screen (and in any video); now let every held
				 * demote rebuild at its next bind, through the
				 * retire-list fix, with DEMOTECHK readbacks armed
				 * on the font (2083) and the cinematic (2056). */
				jkaGLDebugSetDemoteEnabled(1);
				HLog("M4-5 DEMOTE A/B phase B: demote ON — pending NoMip demotes rebuild at next bind (M4-5 retire path + DEMOTECHK)");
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
			jkaGLDebugGetSubmitStats(&ls);
			jkaGLDebugResetSubmitStats();
			HLog("M4 frames=%u elapsed=%llu ms fps=%.1f state=%d draws(submits w/g=%u/%u verts=%u fetchVerts=%u) layerFrames=%u texSubApplied=%u texSubDropped=%u texSubFrozen=%u", frames,
				 (unsigned long long)ms, ms ? (double)frames * 1000.0 / (double)ms : 0.0,
				 M4_CLSState(), ls.submits[0], ls.submits[1],
				 ls.verts[0] + ls.verts[1], ls.fetchVerts,
				 jkaGL_PlatformFrameCount(),
				 jkaGLDebugTexSubApplied(), jkaGLDebugTexSubDropped(),
				 jkaGLDebugTexSubFrozen());
		}
	}

	g_m4RecoveryArmed = false;
	u64 ms = osGetTime() - loopT0;
	HLog("M4 EXIT requested (START/HOME): frames=%u elapsed=%llu ms — leaving client loop cleanly",
		 frames, (unsigned long long)ms);
}
