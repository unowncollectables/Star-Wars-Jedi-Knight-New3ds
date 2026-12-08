/* M4 load bar — the M2 harness's LoadScreen (Build 15/16, including
 * the F2 tex2d save/restore fix), re-pointed at the real client's
 * boot stages (scope §3 M4-1): driven by the host at platform init
 * and Com_Init entry, and by Sys_Print's engine-line watcher in
 * sys_3ds.cpp for the FS / renderer / complete stages. Drawn through
 * the GL layer itself; every stage lands in the log as a LOADSTAGE
 * line and (M5B14) in the bottom UI's headline via JKBtm_SetStage —
 * the positioned console LOAD line this file used to print is gone
 * with the console itself. */
#include <3ds.h>
#include <stdio.h>

#include "../platform3ds/m4_platform.h"
#include "../platform3ds/jk_btm.h"
#include "harness_log.h"
#include "jka_gl.h"
#include "jka_gl_platform.h"

/* Set to 0 to make every stage log-only. Kept as a switch because
 * of the Azahar present-path hunt (night-shift-m4-impl.md, runs
 * 3-12): in Azahar the top screen reliably shows LoadScreen
 * presents while renderer presents land only intermittently; on
 * hardware the harness's identical path displayed correctly. */
#define M4_LOADSCREEN_DRAW 1

void M4_LoadStage(int pct, const char *stage) {
	/* M5B14 Lane D: the LOADSTAGE SD-log line below is byte-identical
	 * to M5B13's and stays. The console LOAD line that stood here is
	 * DELETED (the console is replaced, bottom-ui-impl-spec §2/§7);
	 * the stage NAME now feeds the bottom UI's headline via
	 * JKBtm_SetStage. The pct argument is NOT forwarded — host-
	 * assigned stage estimates are not measured progress (§5.5). */
	HLog("LOADSTAGE %d%% %s", pct, stage);
	JKBtm_SetStage(stage);
#if !M4_LOADSCREEN_DRAW
	(void)pct; (void)stage;
	return;
#else
	jkaGL_PlatformBeginFrame();
	jkaGLViewport(0, 0, 400, 240);
	jkaGLDisable(GL_DEPTH_TEST);
	jkaGLDisable(GL_BLEND);
	jkaGLDisable(GL_ALPHA_TEST);
	jkaGLDisable(GL_STENCIL_TEST);
	jkaGLDisable(GL_FOG);
	jkaGLDisable(GL_CULL_FACE);
	jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
	const GLboolean saveTex2d0 = jkaGLIsEnabled(GL_TEXTURE_2D);
	jkaGLDisable(GL_TEXTURE_2D);
	jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
	const GLboolean saveTex2d1 = jkaGLIsEnabled(GL_TEXTURE_2D);
	jkaGLDisable(GL_TEXTURE_2D);
	jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
	jkaGLMatrixMode(GL_PROJECTION);
	jkaGLLoadIdentity();
	jkaGLOrtho(0.0, 400.0, 240.0, 0.0, -1.0, 1.0);
	jkaGLMatrixMode(GL_MODELVIEW);
	jkaGLLoadIdentity();
	/* background */
	jkaGLBegin(GL_QUADS);
	jkaGLColor4f(0.05f, 0.06f, 0.09f, 1.0f);
	jkaGLVertex2f(0.0f, 0.0f); jkaGLVertex2f(400.0f, 0.0f);
	jkaGLVertex2f(400.0f, 240.0f); jkaGLVertex2f(0.0f, 240.0f);
	jkaGLEnd();
	/* bar track */
	jkaGLBegin(GL_QUADS);
	jkaGLColor4f(0.22f, 0.24f, 0.30f, 1.0f);
	jkaGLVertex2f(40.0f, 148.0f); jkaGLVertex2f(360.0f, 148.0f);
	jkaGLVertex2f(360.0f, 164.0f); jkaGLVertex2f(40.0f, 164.0f);
	jkaGLEnd();
	/* bar fill */
	if (pct > 0) {
		float x1 = 40.0f + 320.0f * (pct / 100.0f);
		jkaGLBegin(GL_QUADS);
		jkaGLColor4f(0.95f, 0.75f, 0.20f, 1.0f);
		jkaGLVertex2f(40.0f, 148.0f); jkaGLVertex2f(x1, 148.0f);
		jkaGLVertex2f(x1, 164.0f); jkaGLVertex2f(40.0f, 164.0f);
		jkaGLEnd();
	}
	/* Restore the borrowed per-unit tex2d enables (Build 16 F2 fix). */
	jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
	if (saveTex2d0) jkaGLEnable(GL_TEXTURE_2D); else jkaGLDisable(GL_TEXTURE_2D);
	jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
	if (saveTex2d1) jkaGLEnable(GL_TEXTURE_2D); else jkaGLDisable(GL_TEXTURE_2D);
	jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
	jkaGL_PlatformPresent(0);
	/* Re-open a frame so the client's next draws land inside a begun
	 * frame again (WIN_Present's present-then-open discipline). */
	jkaGL_PlatformBeginFrame();
#endif
}
