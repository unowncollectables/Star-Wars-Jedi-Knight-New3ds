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
 *   +set r_picmip 1
 * Watchdog: after >=300 Com_Frame iterations with cls.state ==
 * CA_DISCONNECTED and the UI key catcher active, print the scope's
 * M4 MENU REACHED line exactly once. */
#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h" /* Com_Init / Com_Frame */
#include "sys/sys_public.h"  /* Sys_Milliseconds */

#include "../source/harness_log.h"
#include "m4_platform.h"
#include "jka_gl_platform.h" /* JkaGlSubmitStats draw-activity probe */

#define M4_CMDLINE "+set fs_basepath sdmc:/jka +set fs_homepath sdmc:/jka " \
				   "+set com_bootlogo 0 +set s_initsound 0 +set r_picmip 1"

static void StackMark(const char *where) {
	volatile char spMark;
	HLog("STACK %s sp ~0x%08x (worker thread, 1 MiB stack)", where, (unsigned)(uintptr_t)&spMark);
}

void M4_RunClient(void) {
	char cmdline[1024];
	strncpy(cmdline, M4_CMDLINE, sizeof(cmdline) - 1);
	cmdline[sizeof(cmdline) - 1] = 0;

	HLog("M4 client boot: Com_Init cmdline = \"%s\"", cmdline);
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

	HLog("M4 main loop: entering Com_Frame loop (state=%d)", M4_CLSState());

	unsigned frames = 0;
	bool menuLogged = false;
	u64 loopT0 = osGetTime();
	u64 lastReport = loopT0;
	while (!g_m4ExitRequested) {
		Com_Frame();
		frames++;
		if (!menuLogged && frames >= 300) {
			int state = M4_CLSState();
			int catchers = M4_KeyCatchers();
			if (state == CA_DISCONNECTED && (catchers & KEYCATCH_UI)) {
				u64 ms = osGetTime() - loopT0;
				HLog("LOADSTAGE 100%% UI init complete / menu frames presenting (log-only: in-loop LoadScreen drawing suspended — see work notes, present-freeze probe)");
				HLog("M4 MENU REACHED state=CA_DISCONNECTED frames=%u fps=%.1f keyCatchers=0x%x",
					 frames, ms ? (double)frames * 1000.0 / (double)ms : 0.0, catchers);
				menuLogged = true;
				/* M4-2 labels instrumentation (labels are OPEN — the
				 * font path is exonerated; this is capture, not a fix):
				 * arm the layer's one-shot CLIPLOG + STATELOG debug
				 * arms exactly once, here at MENU REACHED, so the next
				 * frames' submits — including any glyph StretchPic
				 * submits — land in m4boot.log with clip coords and
				 * the bound texture per unit. The arms are one-shot
				 * by design (each clears on its first submit), which
				 * is the disarm. */
				jkaGLDebugArmClipLog();
				jkaGLDebugArmStateLog();
				HLog("M4 LABELS-PROBE ARMED: CLIPLOG+STATELOG one-shot armed at MENU REACHED — next submits (incl. any glyph StretchPic) captured with clip coords + bound texture");
			} else if ((frames % 300) == 0) {
				HLog("M4 watchdog: frames=%u state=%d keyCatchers=0x%x (menu condition not met yet)",
					 frames, state, catchers);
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
			HLog("M4 frames=%u elapsed=%llu ms fps=%.1f state=%d draws(submits w/g=%u/%u verts=%u fetchVerts=%u) layerFrames=%u texSubApplied=%u texSubDropped=%u", frames,
				 (unsigned long long)ms, ms ? (double)frames * 1000.0 / (double)ms : 0.0,
				 M4_CLSState(), ls.submits[0], ls.submits[1],
				 ls.verts[0] + ls.verts[1], ls.fetchVerts,
				 jkaGL_PlatformFrameCount(),
				 jkaGLDebugTexSubApplied(), jkaGLDebugTexSubDropped());
		}
	}

	g_m4RecoveryArmed = false;
	u64 ms = osGetTime() - loopT0;
	HLog("M4 EXIT requested (START/HOME): frames=%u elapsed=%llu ms — leaving client loop cleanly",
		 frames, (unsigned long long)ms);
}
