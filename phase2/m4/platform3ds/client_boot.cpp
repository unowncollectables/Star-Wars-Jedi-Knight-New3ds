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
 * that never activates is one. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h" /* Com_Init / Com_Frame */
#include "sys/sys_public.h"  /* Sys_Milliseconds */

#include "../source/harness_log.h"
#include "m4_platform.h"
#include "jka_gl.h"          /* M4-4: jkaGLClear* for the menu-entry clean frame */
#include "jka_gl_platform.h" /* JkaGlSubmitStats draw-activity probe + M4-4 arms */

/* M5B4: no map command is baked in — the client boots to its own
 * main menu (see the header comment). The M5_BADMAP_PROBE variant
 * is retired with the bypass it probed. */
#define M4_CMDLINE "+set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka " \
				   "+set com_bootlogo 0 +set s_initsound 0 +set r_picmip 1"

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

void M4_RunClient(void) {
	char cmdline[1024];
	strncpy(cmdline, M4_CMDLINE, sizeof(cmdline) - 1);
	cmdline[sizeof(cmdline) - 1] = 0;

	HLog("M4 client boot: Com_Init cmdline = \"%s\"", cmdline);
	/* M4-7 (via m4-7-clamp.patch): the M4-5 DEMOTE A/B phase-A
	 * HLog that stood here is DELETED with the demote rebuild
	 * (cheatsheet-texture-audit.md). There is no phase A: the
	 * clamp is unconditional from the first bind — NoMip
	 * textures sample level 0 only, on their load-time bytes. */
	HLog("M4-7: clamp build — NoMip textures pinned to maxLevel 0 from first bind, load-time bytes untouched (no phase A/B, no demote switch)");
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

	/* M5B4 PARACHUTE (menu-path load headroom): gate runs 4 and 6
	 * convicted a deterministic menu-path load failure the cold
	 * +map loads never hit — deep in academy5's load (renderer
	 * texture phase), a 1,048,621-byte Z_Malloc (TAG_FILESYS) fails
	 * with the 96 MiB main heap at 95.9 MB used / 4.68 MB free in
	 * 8,419 blocks: no contiguous hole big enough. The menu-first
	 * path reaches the load with the menu's full resident set in
	 * the heap; the cold path loaded before that set existed.
	 * Reserve one contiguous 3 MiB block NOW, while the heap is
	 * fresh, and release it the moment a load starts (see the
	 * frame loop): the release re-opens a >=3 MiB contiguous hole
	 * exactly when the load's large FS reads arrive. If the
	 * reserve itself fails, log it and continue without — the
	 * menu still works; only the load is exposed. */
	static void *s_parachute = NULL;
	s_parachute = malloc(3u * 1024u * 1024u);
	HLog("M5B4 PARACHUTE: %s (3 MiB contiguous, held until load start)",
		 s_parachute ? "reserved at boot" : "RESERVE FAILED — continuing without");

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
	bool loadStarted = false;   /* M5B4: a menu-initiated load has begun */
	unsigned loadStartFrame = 0; /* M5B4: frame of M5 LOAD STARTED */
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
			/* M5B4 PARACHUTE release: the first frame the
			 * connection state shows a load under way (the map
			 * command's own frame returns in a forward state —
			 * CONNECTING/CHALLENGING/CONNECTED — before the
			 * load's deep phases run in later frames), drop the
			 * boot reserve so its contiguous hole is available
			 * to the load's large FS reads. */
			if (s_parachute && (st == CA_CONNECTING || st == CA_CHALLENGING ||
								st == CA_CONNECTED || st == CA_LOADING ||
								st == CA_PRIMED || st == CA_CINEMATIC ||
								st == CA_ACTIVE)) {
				free(s_parachute);
				s_parachute = NULL;
				HLog("M5B4 PARACHUTE released at load start (state=%d frames=%u)", st, frames);
				/* M5B5 (verdict-m5-4 §9.4): the LOAD STARTED
				 * witness below is keyed to the first
				 * CA_LOADING/PRIMED/CINEMATIC frame — but the
				 * M5B4 hardware load died before any of those
				 * states was ever observed, so the line never
				 * printed even though the load demonstrably
				 * started here. Fire the same witness on the
				 * parachute's release condition: the release
				 * IS the load-start proof (the connection
				 * state first moved forward), and the NOT
				 * REACHED budget now starts from a line that
				 * cannot be skipped by dying early. */
				if (!loadStarted) {
					loadStarted = true;
					loadStartFrame = frames;
					HLog("M5 LOAD STARTED (menu-initiated) state=%d frames=%u (parachute-release witness, M5B5)", st, frames);
				}
			}
			/* QUIET SCREENS (M5 rung 1): the bottom screen's one
			 * status line tracks the load while it runs. HStatus
			 * redraws only on change, so polling per frame here
			 * costs nothing after the first call. The loadscreen's
			 * LOAD line keeps its own row during the load. M5B4:
			 * the strings are generic — with a menu-first boot the
			 * host does not know (and must not presume) which map
			 * the player picked. */
			if (st == CA_LOADING || st == CA_PRIMED || st == CA_CINEMATIC) {
				if (!loadStarted) {
					/* M5B4: the menu-initiated load's first frame.
					 * This line is the log's proof the game's own
					 * UI flow started a level (no +map exists in
					 * this build to start one any other way). */
					loadStarted = true;
					loadStartFrame = frames;
					HLog("M5 LOAD STARTED (menu-initiated) state=%d frames=%u", st, frames);
				}
				HStatus("Loading...");
			}
			if (st == CA_ACTIVE) {
				mapLogged = true;
				HStatus("In game");
				HLog("M5 MAP REACHED state=%d frames=%u", st, frames);
				StackMark("at M5 MAP REACHED");
				HLog("M5 MAPZONE post-load zone dump follows (zone_details)");
				Cbuf_AddText("zone_details\n");
				Cbuf_Execute();
				HLog("M5 SOUND CENSUS CG_S_REGISTERSOUND calls during load = %d (s_initsound 0, null backend)",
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
			} else if (!mapMissLogged && loadStarted && frames - loadStartFrame >= M5_MAP_FRAME_BUDGET) {
				mapMissLogged = true;
				HLog("M5 MAP NOT REACHED lastState=%d frames=%u (budget %d from LOAD START exhausted; loop continues)",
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
				HStatus("Menu");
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
			HLog("M4 frames=%u elapsed=%llu ms fps=%.1f state=%d draws(submits w/g=%u/%u verts=%u fetchVerts=%u) layerFrames=%u texSubApplied=%u texSubDropped=%u texSubFrozen=%u ring(vHigh=%u iHigh=%u flushes=%u) copiesReleased=%u(%uB) previewDraws=%u(%u verts)", frames,
				 (unsigned long long)ms, ms ? (double)frames * 1000.0 / (double)ms : 0.0,
				 M4_CLSState(), ls.submits[0], ls.submits[1],
				 ls.verts[0] + ls.verts[1], ls.fetchVerts,
				 jkaGL_PlatformFrameCount(),
				 jkaGLDebugTexSubApplied(), jkaGLDebugTexSubDropped(),
				 jkaGLDebugTexSubFrozen(), rvh, rih, rfl, crel, (unsigned)cbytes,
				 pvsub, pvverts);
		}
	}

	g_m4RecoveryArmed = false;
	u64 ms = osGetTime() - loopT0;
	HLog("M4 EXIT requested (START/HOME): frames=%u elapsed=%llu ms — leaving client loop cleanly",
		 frames, (unsigned long long)ms);
}
