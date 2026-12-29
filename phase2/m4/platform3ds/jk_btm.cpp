/* jk_btm.cpp — M5B14 Lane D: bottom-screen spec UI (see jk_btm.h).
 *
 * DEVIATIONS FROM THE IMPL SPEC, named in the open (the impl doc
 * for M5B14 must record these):
 *  1. Text atlas: impl spec §3.6 specifies the libctru system font's
 *     sheet textures as the glyph atlas. Those sheets are GPU-side
 *     C3D_Tex objects; this module composes into a CPU cached
 *     surface (§3.4) and the GL layer exposes no path to bind a
 *     foreign C3D_Tex. This build therefore rasterises an embedded
 *     5x7 bitmap font (code-generated, no shipped font file, no game
 *     asset — §3.6's no-assets rule holds) into the cached surface.
 *     Consequence: glyph heights are 7px at scale 1 / 14px at
 *     scale 2, near but not exactly the §2 token sizes (wordmark 15,
 *     headline 17, body 10). The init receipt names the atlas
 *     honestly: atlas=builtin5x7.
 *  2. Composition is into a CPU RGBA surface (512x256 texture, the
 *     320x240 panel in its top-left) uploaded whole on transfer —
 *     the §3.4 cached-surface shape, with the upload as the transfer.
 *
 * INTEGRATION HOOKS (client_boot.cpp is another lane's file in
 * M5B14; these are the exact calls the integration pass adds there —
 * every one is a one-liner at an existing landmark):
 *  - MENU REACHED block:        JKBtm_SetState(JKBTM_MENU);
 *  - M5_LoadStartedHook():      JKBtm_SetState(JKBTM_LOADING);
 *                               + JKBtm_SetMapName(<bsp name>) —
 *                               the name latch itself rides the
 *                               cm_load.cpp hook (impl §6.2 #7).
 *  - MAP REACHED block:         JKBtm_SetState(JKBTM_INGAME);
 *  - per-frame poll (the one that already reads M4_CLSState() /
 *    M4_KeyCatchers()): CA_ACTIVE && KEYCATCH_UI -> PAUSED, cleared
 *    -> INGAME; preview discriminator (jkaGLDebugPreviewDraws
 *    totals rising while CA_DISCONNECTED) -> CREATION;
 *    JKBtm_SetWitnessLive(JKWitnessStreamLive()) — A1's one caller.
 *    NOTE: jk_witness.cpp publishes no stream-live accessor today;
 *    the witness lane adds JKWitnessStreamLive() (jkWitNetUp &&
 *    adopted/flowing, as the module itself reports it) to
 *    jka_witness.h. Until then witlive reads 0 (hollow dot) — a
 *    display default, never a dependency (gate D2).
 *  - LOADING counts feed from the same poll (<=10 Hz is enforced
 *    here): JKBtm_SetCounts(1, entN, entTotal, zoneMB) with the
 *    entity accessor (impl §6.2 #9) and the zone live-bytes getter
 *    (impl §6.2 #8, sum of zoneStats[].iCurrent in z_memman_pc.cpp).
 *    Until wired, ENTITIES/ZONE render "-" per the honesty rule.
 */

#include "../source/jk_loadprof.h" /* M5B37 LOADPROF */
#include "jk_btm.h"

#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#include "../source/harness_log.h"
#include "jka_gl.h"
#include "jka_gl_platform.h"
#include "m4_platform.h" /* g_m4BuildTag — the header tag's single source */
#include "client/keycodes.h" /* M5B14 integration: KEYS surface keynums */
#include "jk_btminfo.h" /* M5B61 BOTTOM */

/* M5B61 BOTTOM: engine entry points this module uses in game (all on the
 * client thread, as the rest of this module runs). */
void R_LoadImage(const char *shortname, unsigned char **pic, int *width, int *height);
void R_Free(void *ptr);
void Cbuf_AddText(const char *text);

/* M5B14 integration — the input seam's exported entry points
 * (sys_3ds_input.cpp, Lane E): state notification on every change
 * (values mirror JKIN_BS_*) and the KEYS surface's event queues. */
void IN_SetBottomState(int state);
void IN_QueueCharEvent(int ch);
void IN_QueueKeyEvent(int keynum, int down);
void IN_QueueConsoleToggle(void);

/* ------------------------------------------------------------------ */
/* Tokens (impl spec §3.8 / kit §2.2, JK column)                       */
/* ------------------------------------------------------------------ */
typedef struct { unsigned char r, g, b; } RGB;
static const RGB kBgTop    = { 0x04, 0x06, 0x10 };
static const RGB kBgBottom = { 0x09, 0x10, 0x2C };
static const RGB kAccent   = { 0x57, 0xB6, 0xFF }; /* saber blue */
static const RGB kAccent2  = { 0x9F, 0xB4, 0xD8 }; /* silver */
static const RGB kInk      = { 0xF0, 0xF4, 0xFA };
static const RGB kDim      = { 0x8C, 0x98, 0xAF };
static const RGB kStrip    = { 0x00, 0x00, 0x00 };
static const RGB kWhite    = { 0xFF, 0xFF, 0xFF };
/* bar track = bg-bottom lightened ~15% (toward white) */
static const RGB kTrack    = { 0x2E, 0x37, 0x4D };

/* Geometry (kit §1.1 grid; A3 slot). */
#define PANEL_W 320
#define PANEL_H 240
#define TEX_W 512
#define TEX_H 256
#define MARGIN 16
#define RULE_Y 40
#define STRIP_Y 216
#define PILL_X0 240
#define PILL_X1 304
#define PILL_Y0 219
#define PILL_Y1 237
#define BAR_X0 16
#define BAR_X1 272
#define BAR_Y 128
#define BAR_H 10

/* ------------------------------------------------------------------ */
/* 5x7 bitmap font (code-generated shapes; uppercase set — lowercase  */
/* folds to uppercase at draw time). Rows are 5 bits, MSB left.       */
/* ------------------------------------------------------------------ */
typedef struct { char c; unsigned char row[7]; } Glyph;
static const Glyph kGlyphs[] = {
	{ 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
	{ 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
	{ 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
	{ 'D', { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C } },
	{ 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
	{ 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
	{ 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
	{ 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
	{ 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
	{ 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C } },
	{ 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
	{ 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
	{ 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
	{ 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
	{ 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
	{ 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
	{ 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } },
	{ 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
	{ 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
	{ 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
	{ 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
	{ 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
	{ 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 } },
	{ 'X', { 0x11, 0x0A, 0x04, 0x04, 0x04, 0x0A, 0x11 } },
	{ 'Y', { 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04 } },
	{ 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
	{ '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
	{ '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
	{ '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
	{ '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
	{ '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
	{ '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
	{ '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
	{ '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
	{ '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
	{ '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
	{ '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } },
	{ ',', { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 } },
	{ ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } },
	{ ';', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08 } },
	{ '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
	{ '\'', { 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 } },
	{ '/', { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 } },
	{ '%', { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 } },
	{ '+', { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 } },
	{ '(', { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 } },
	{ ')', { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 } },
	{ '!', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 } },
	{ '?', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 } },
	{ '=', { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00 } },
	{ '<', { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02 } },
	{ '>', { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08 } },
	{ '_', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F } },
	{ ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
};
static const Glyph *GlyphFor(char c) {
	if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
	for (size_t i = 0; i < sizeof(kGlyphs) / sizeof(kGlyphs[0]); i++)
		if (kGlyphs[i].c == c) return &kGlyphs[i];
	return &kGlyphs[sizeof(kGlyphs) / sizeof(kGlyphs[0]) - 1]; /* space */
}
static int TextWidth(const char *s, int scale, int tracking) {
	int n = 0;
	while (*s++) n++;
	return n ? (n * 6 - 1 + (n - 1) * tracking) * scale : 0;
}

/* ------------------------------------------------------------------ */
/* Module state                                                        */
/* ------------------------------------------------------------------ */
static int   s_inited = 0;
static int   s_failed = 0;              /* §3.2: inert, logged once */
static int   s_state = JKBTM_BOOT;      /* latched pre-init too */
static char  s_status[128] = "";        /* HStatus feed (normalised) */
static int   s_statusFresh = 0;         /* feed set since state entry */
static char  s_stage[96] = "";          /* loadscreen stage headline */
static char  s_mapName[64] = "";        /* CM-claim latch */
static char  s_dataLine[96] = "";       /* BOOT data-check latch */
static int   s_bspDone = 0;
static long  s_entN = -1, s_entTotal = -1;
static float s_zoneMB = -1.0f;
static int   s_witLive = 0;
static int   s_dirty = 1;               /* surface needs recomposition */
static int   s_transferDirty = 1;       /* surface newer than transfer */
static int   s_forceTransfer = 1;       /* state entry bypasses coalesce */
static unsigned long long s_lastTransferMs = 0;
static int   s_pulsePhase = 0;
static int   s_prevState = JKBTM_MENU;  /* M5B14 int.: KEYS exit target */
static int   s_touchWasDown = 0;        /* M5B14 int.: touch edge detect */
static int   s_draws = 0, s_transfers = 0;
/* JK M5B30 T3: the panel's own TexSub drop / full-re-upload
 * counts (the surface-side half of the panel-corruption
 * witness pair — see JKBtm_DrawIntoFrame). */
static int   s_panelDrops = 0, s_panelFullUps = 0;
/* JK M5B31 LANE8: panel texture rebuild at LOADING entry. The
 * boot-time panel texture (tex 1, data=0x144a9c00 in the M5B29
 * and M5B30 hardware logs) is allocated before any engine
 * texture exists, and the map load's linear allocator sweep
 * treats its 512 KB block as free: in both logs a contiguous
 * run of load textures is allocated straight through it
 * (storage rows 0-256, no gap) and uploads over it — the
 * panel body noise. Load-epoch allocations never overlap
 * each other, so deleting and re-creating the panel texture
 * at load entry moves its storage into the allocator's own
 * bookkeeping. Set by JKBtm_SetState (no GL in setters);
 * executed by JKBtm_DrawIntoFrame before the transfer.
 * (Lane 8's fix diff did not apply cleanly — malformed hunk
 * counts — so its three parts are implemented by hand to the
 * same spec in this build; see m5-31-impl.md.) */
static int   s_texRebuild = 0;
static int   s_pumps = 0;              /* JK M5B22 load-pump presents */
static unsigned int s_tex = 0;          /* GL texture name (0 = none) */
static unsigned char *s_surface = NULL; /* TEX_W x TEX_H RGBA8 */
/* JK M5B22: first full upload done -> later transfers use TexSubImage2D,
 * which re-uploads into the SAME C3D texture. Re-issuing TexImage2D
 * every transfer re-created the texture in linear memory each time;
 * once linear filled (LINEAR free=2048 by BEGIN in M5B21) every
 * re-create failed ("texture 1: C3D_TexInit 512x256 failed") and the
 * panel presented pure white -- the F2 "emulator-only" white bottom. */
static int   s_texUploaded = 0;
/* JK M5B22 load pump: liveness while a map load presents nothing. */
static unsigned long long s_loadStartMs = 0;
static unsigned long long s_lastPumpMs = 0;
static long  s_loadFiles = 0;
static char  s_loadFile[48] = "";

static const char *StateName(int st) {
	switch (st) {
	case JKBTM_BOOT: return "BOOT";
	case JKBTM_MENU: return "MENU";
	case JKBTM_CREATION: return "CREATION";
	case JKBTM_LOADING: return "LOADING";
	case JKBTM_INGAME: return "INGAME";
	case JKBTM_PAUSED: return "PAUSED";
	case JKBTM_KEYS: return "KEYS";
	default: return "BOOT";
	}
}
static int StateHasPill(int st) { return st != JKBTM_LOADING; } /* A2 */

static void CopyBuf(char *dst, size_t cap, const char *src) {
	if (!src) src = "";
	size_t i = 0;
	for (; src[i] && i + 1 < cap; i++) dst[i] = src[i];
	dst[i] = 0;
}
/* Change-compared fixed-buffer write; returns 1 on a real change. */
static int SetBuf(char *dst, size_t cap, const char *src) {
	char tmp[160];
	CopyBuf(tmp, sizeof(tmp) < cap ? sizeof(tmp) : cap, src);
	if (strcmp(dst, tmp) == 0) return 0;
	CopyBuf(dst, cap, tmp);
	return 1;
}
static void MarkDirty(void) { s_dirty = 1; s_transferDirty = 1; }

/* ------------------------------------------------------------------ */
/* CPU composition into the cached surface                             */
/* ------------------------------------------------------------------ */
static void PutPx(int x, int y, RGB c) {
	if (x < 0 || y < 0 || x >= PANEL_W || y >= PANEL_H) return;
	unsigned char *p = s_surface + ((size_t)y * TEX_W + (size_t)x) * 4;
	p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = 0xFF;
}
static RGB Lerp(RGB a, RGB b, float t) {
	RGB o;
	o.r = (unsigned char)(a.r + (b.r - a.r) * t);
	o.g = (unsigned char)(a.g + (b.g - a.g) * t);
	o.b = (unsigned char)(a.b + (b.b - a.b) * t);
	return o;
}
static int s_btmSlowFill = 0;
static void FillRect(int x0, int y0, int x1, int y1, RGB c) {
	/* M5B66 BTMFAST: clipped once, then whole 32-bit pixels a row at a
	 * time (was a bounds-checked byte-by-byte PutPx per pixel); the same
	 * bytes land in the surface. */
	if (s_btmSlowFill) {	/* test-only (jk_btmBench 2): the old per-pixel fill, to time against */
		for (int y = y0; y < y1; y++)
			for (int x = x0; x < x1; x++) PutPx(x, y, c);
		return;
	}
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > PANEL_W) x1 = PANEL_W;
	if (y1 > PANEL_H) y1 = PANEL_H;
	if (x0 >= x1 || y0 >= y1) return;
	unsigned char px[4] = { c.r, c.g, c.b, 0xFF };
	uint32_t v;
	memcpy(&v, px, 4);
	for (int y = y0; y < y1; y++) {
		uint32_t *row = (uint32_t *)(s_surface + ((size_t)y * TEX_W + (size_t)x0) * 4);
		for (int n = x1 - x0; n > 0; n--) *row++ = v;
	}
}
static void StrokeRoundRect(int x0, int y0, int x1, int y1, int rad, RGB c) {
	/* 1px outline: straight runs + quarter arcs (generated shape). */
	for (int x = x0 + rad; x < x1 - rad; x++) { PutPx(x, y0, c); PutPx(x, y1 - 1, c); }
	for (int y = y0 + rad; y < y1 - rad; y++) { PutPx(x0, y, c); PutPx(x1 - 1, y, c); }
	for (int i = 0; i < rad; i++) {
		int dx = rad - 1 - i;
		int dy = (int)(rad - sqrtf((float)(rad * rad - dx * dx)) + 0.5f);
		PutPx(x0 + i, y0 + dy, c); PutPx(x1 - 1 - i, y0 + dy, c);
		PutPx(x0 + i, y1 - 1 - dy, c); PutPx(x1 - 1 - i, y1 - 1 - dy, c);
		PutPx(x0 + dy, y0 + i, c); PutPx(x1 - 1 - dy, y0 + i, c);
		PutPx(x0 + dy, y1 - 1 - i, c); PutPx(x1 - 1 - dy, y1 - 1 - i, c);
	}
}
static void FillCircle(int cx, int cy, int r, RGB c) {
	for (int y = -r; y <= r; y++)
		for (int x = -r; x <= r; x++)
			if (x * x + y * y <= r * r) PutPx(cx + x, cy + y, c);
}
static void StrokeCircle(int cx, int cy, int r, RGB c) {
	for (int y = -r; y <= r; y++)
		for (int x = -r; x <= r; x++) {
			int d = x * x + y * y;
			if (d <= r * r && d > (r - 1) * (r - 1)) PutPx(cx + x, cy + y, c);
		}
}
static void DrawText(int x, int y, const char *s, int scale, int tracking, RGB c) {
	int cx = x;
	for (; *s; s++) {
		const Glyph *g = GlyphFor(*s);
		for (int row = 0; row < 7; row++)
			for (int col = 0; col < 5; col++)
				if (g->row[row] & (0x10 >> col))
					FillRect(cx + col * scale, y + row * scale,
						 cx + (col + 1) * scale, y + (row + 1) * scale, c);
		cx += (6 + tracking) * scale;
	}
}
static void DrawTextGrad(int x, int y, const char *s, int scale, RGB top, RGB bot) {
	/* wordmark gradient: colour lerps per glyph row band */
	int cx = x;
	for (; *s; s++) {
		const Glyph *g = GlyphFor(*s);
		for (int row = 0; row < 7; row++) {
			RGB c = Lerp(top, bot, row / 6.0f);
			for (int col = 0; col < 5; col++)
				if (g->row[row] & (0x10 >> col))
					FillRect(cx + col * scale, y + row * scale,
						 cx + (col + 1) * scale, y + (row + 1) * scale, c);
		}
		cx += 6 * scale;
	}
}

/* The strip line for the current state (impl spec §5/§7). */
static void StripText(char *out, size_t cap) {
	if (s_state == JKBTM_LOADING && s_mapName[0]) {
		snprintf(out, cap, "Loading %s", s_mapName);
		return;
	}
	if (s_state == JKBTM_INGAME && s_mapName[0]) {
		CopyBuf(out, cap, s_mapName);
		return;
	}
	if (s_statusFresh && s_status[0]) {
		CopyBuf(out, cap, s_status);
		return;
	}
	switch (s_state) {
	case JKBTM_BOOT: CopyBuf(out, cap, "Starting..."); break;
	case JKBTM_MENU: CopyBuf(out, cap, "Main menu"); break;
	case JKBTM_CREATION: CopyBuf(out, cap, "Character creation"); break;
	case JKBTM_LOADING: CopyBuf(out, cap, "Loading..."); break;
	case JKBTM_INGAME: CopyBuf(out, cap, "In game"); break;
	case JKBTM_PAUSED: CopyBuf(out, cap, "Paused"); break;
	case JKBTM_KEYS: CopyBuf(out, cap, "Text entry"); break;
	default: CopyBuf(out, cap, ""); break;
	}
}

static int BarCountable(void) { return s_entTotal > 0; }

/* M5B14 integration — cell drawing for the INGAME selection grid
 * (input-completion-design §4: geometry EXACTLY the input seam's
 * IN_GRID_* hit-test constants) and the KEYS keyboard. */
static void DrawCell(int x0, int y0, int x1, int y1, const char *label) {
	StrokeRoundRect(x0, y0, x1, y1, 4, kDim);
	DrawText(x0 + (x1 - x0 - TextWidth(label, 1, 0)) / 2,
			 y0 + (y1 - y0 - 7) / 2, label, 1, 0, kInk);
}
static void DrawGrid(void) {
	static const char *kWpn[11] = { "1","2","3","4","5","6","7","8","9","0","-" };
	static const char *kFrc[6]  = { "<","F1","F2","F3","F4",">" };
	static const char *kUtl[5]  = { "WALK","CAM","CENTRE","SAVE","LOAD" };
	int i;
	for (i = 0; i < 11; i++) DrawCell(i * 29, 40, i * 29 + 29, 88, kWpn[i]);
	for (i = 0; i < 6; i++)  DrawCell(i * 53, 104, i * 53 + 53, 152, kFrc[i]);
	for (i = 0; i < 5; i++)  DrawCell(i * 64, 168, i * 64 + 64, 216, kUtl[i]);
}
#define KB_ROW_Y(r) (64 + (r) * 32)
#define KB_ROW_H 26
#define KB_UTIL_Y 190
#define KB_UTIL_H 24
static void DrawKeyboard(void) {
	static const char *kRows[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
	DrawText(MARGIN, 50, "TEXT ENTRY", 1, 1, kDim);
	for (int r = 0; r < 4; r++) {
		int y0 = KB_ROW_Y(r);
		if (r == 3) {
			for (int c = 0; c < 7; c++) {
				char lbl[2] = { kRows[r][c], 0 };
				DrawCell(c * 32, y0, c * 32 + 32, y0 + KB_ROW_H, lbl);
			}
			DrawCell(224, y0, 320, y0 + KB_ROW_H, "DEL");
		} else {
			for (int c = 0; c < 10; c++) {
				char lbl[2] = { kRows[r][c], 0 };
				DrawCell(c * 32, y0, c * 32 + 32, y0 + KB_ROW_H, lbl);
			}
		}
	}
	DrawCell(0, KB_UTIL_Y, 64, KB_UTIL_Y + KB_UTIL_H, "ESC");
	DrawCell(64, KB_UTIL_Y, 192, KB_UTIL_Y + KB_UTIL_H, "SPACE");
	DrawCell(192, KB_UTIL_Y, 256, KB_UTIL_Y + KB_UTIL_H, "CON");
	DrawCell(256, KB_UTIL_Y, 320, KB_UTIL_Y + KB_UTIL_H, "ENTER");
}

/* ------------------------------------------------------------------ */
/* JK M5B61 BOTTOM: the in-game panel                                  */
/* ------------------------------------------------------------------ */
#define BI_ICON 28
typedef struct { int state; unsigned char px[BI_ICON * BI_ICON * 4]; } BtmIcon;	/* state 0 not tried, 1 ok, -1 none */
static BtmIcon s_wIcon[JKBI_MAXWEAP], s_fIcon[JKBI_MAXFORCE];
static unsigned s_iconLoads = 0, s_iconFails = 0;
static unsigned long long s_iconTicks = 0;
static JkBtmInfo s_bi;			/* what the panel last drew */
static unsigned s_biSig = 0, s_biDrawnSig = 0;
static unsigned long long s_biLastCompose = 0;
typedef struct { short x0, y0, x1, y1; char cmd[40]; unsigned char hold; } BtmHit;
static BtmHit s_hits[48];
static int s_nHits = 0;
static int s_holdHit = -1, s_holdFired = 0;	/* a hold button being pressed */
static unsigned long long s_holdStart = 0;
static int s_flashHit = -1;			/* last tapped cell, lit briefly */
static unsigned long long s_flashUntil = 0;
static unsigned long long s_btmTicks = 0;
static unsigned long long s_btmComposeTicks = 0;	/* M5B66 BTMFAST */
static unsigned long long s_btmStateTicks = 0, s_btmUpTicks = 0, s_btmQuadTicks = 0;
extern "C" unsigned long long jkaTexSubWaitTicks, jkaTexSubTicks;
extern "C" unsigned jkaTexSubTilesDirty;	/* compose + upload, in game */
static unsigned s_btmRedraws = 0;
#define BI_HOLD_MS 700

/* the game's own icon art, read from its files once, shrunk to 28x28 */
static void IconLoad(BtmIcon *ic, const char *name) {
	if (ic->state) return;
	ic->state = -1;
	if (!name || !name[0]) return;
	const unsigned long long t0 = svcGetSystemTick();
	unsigned char *pic = NULL; int w = 0, h = 0;
	R_LoadImage(name, &pic, &w, &h);
	s_iconLoads++;
	if (pic && w > 0 && h > 0) {
		for (int y = 0; y < BI_ICON; y++)
			for (int x = 0; x < BI_ICON; x++) {
				const int sx0 = x * w / BI_ICON, sx1 = (x + 1) * w / BI_ICON > sx0 ? (x + 1) * w / BI_ICON : sx0 + 1;
				const int sy0 = y * h / BI_ICON, sy1 = (y + 1) * h / BI_ICON > sy0 ? (y + 1) * h / BI_ICON : sy0 + 1;
				unsigned r = 0, g = 0, b = 0, a = 0, n = 0;
				for (int yy = sy0; yy < sy1 && yy < h; yy++)
					for (int xx = sx0; xx < sx1 && xx < w; xx++) {
						const unsigned char *q = pic + ((size_t)yy * w + xx) * 4;
						r += q[0] * q[3]; g += q[1] * q[3]; b += q[2] * q[3]; a += q[3]; n++;
					}
				unsigned char *d = ic->px + (y * BI_ICON + x) * 4;
				d[0] = a ? (unsigned char)(r / a) : 0; d[1] = a ? (unsigned char)(g / a) : 0;
				d[2] = a ? (unsigned char)(b / a) : 0; d[3] = n ? (unsigned char)(a / n) : 0;
			}
		ic->state = 1;
	} else {
		s_iconFails++;
	}
	if (pic) R_Free(pic);
	s_iconTicks += svcGetSystemTick() - t0;
}
static void BlitIcon(const BtmIcon *ic, int x0, int y0, int dim) {
	for (int y = 0; y < BI_ICON; y++)
		for (int x = 0; x < BI_ICON; x++) {
			const int px = x0 + x, py = y0 + y;
			if (px < 0 || py < 0 || px >= PANEL_W || py >= PANEL_H) continue;
			const unsigned char *q = ic->px + (y * BI_ICON + x) * 4;
			unsigned a = q[3];
			if (dim) a = a * 2 / 5;
			if (!a) continue;
			unsigned char *p = s_surface + ((size_t)py * TEX_W + (size_t)px) * 4;
			p[0] = (unsigned char)((q[0] * a + p[0] * (255 - a)) / 255);
			p[1] = (unsigned char)((q[1] * a + p[1] * (255 - a)) / 255);
			p[2] = (unsigned char)((q[2] * a + p[2] * (255 - a)) / 255);
		}
}
static void AddHit(int x0, int y0, int x1, int y1, const char *cmd, int hold) {
	if (s_nHits >= (int)(sizeof(s_hits) / sizeof(s_hits[0]))) return;
	BtmHit *h = &s_hits[s_nHits++];
	h->x0 = (short)x0; h->y0 = (short)y0; h->x1 = (short)x1; h->y1 = (short)y1;
	snprintf(h->cmd, sizeof(h->cmd), "%s", cmd);
	h->hold = (unsigned char)hold;
}
static void DrawBar(int x0, int y, int w, const char *label, int v, int vmax, RGB c) {
	char num[16];
	snprintf(num, sizeof(num), "%d", v < 0 ? 0 : v);
	DrawText(x0, y, label, 1, 1, kDim);
	DrawText(x0 + w - TextWidth(num, 1, 0), y, num, 1, 0, kInk);
	FillRect(x0, y + 10, x0 + w, y + 18, kTrack);
	if (vmax > 0 && v > 0) {
		int f = (int)((long)w * (v > vmax ? vmax : v) / vmax);
		FillRect(x0, y + 10, x0 + f, y + 18, c);
	}
}
static const RGB kHealthC = { 0xE2, 0x4B, 0x4B };
static const RGB kShieldC = { 0xE8, 0xB4, 0x3A };
static const RGB kCellOn  = { 0x1C, 0x3A, 0x66 };
static void DrawInGame(void) {
	const JkBtmInfo *bi = &s_bi;
	const unsigned long long now = osGetTime();
	s_nHits = 0;
	char buf[48];
	if (!bi->valid) {
		DrawText(MARGIN, 56, "IN GAME", 1, 1, kDim);
		return;
	}
	/* health, shield, Force */
	/* (everything sits between rows 16 and 216: the emulator shows this
	 * panel 16 rows higher than the console does, and the console layout
	 * is the one the M5B27 photo settled) */
	DrawBar(8, 18, 96, "HEALTH", bi->health, bi->maxHealth, kHealthC);
	DrawBar(112, 18, 96, "SHIELD", bi->armor, bi->maxHealth, kShieldC);
	DrawBar(216, 18, 96, "FORCE", bi->force, bi->forceMax, kAccent);
	/* weapons the player owns: tap = the game's own "weapon N" */
	int n = 0;
	for (int w = 1; w < JKBI_MAXWEAP && n < 20; w++) {
		if (!(bi->weapons & (1u << w))) continue;
		if (!bi->weaponIcon[w] || !bi->weaponIcon[w][0]) continue;	/* vehicle and NPC-only weapons */
		const int cx = (n % 10) * 32, cy = 42 + (n / 10) * 37;
		const int lit = (w == bi->curWeapon);
		if (lit) FillRect(cx + 1, cy, cx + 31, cy + 36, kCellOn);
		StrokeRoundRect(cx + 1, cy, cx + 31, cy + 36, 4, lit ? kAccent : kTrack);
		IconLoad(&s_wIcon[w], bi->weaponIcon[w]);
		if (s_wIcon[w].state == 1) BlitIcon(&s_wIcon[w], cx + 2, cy + 1, bi->ammo[w] == 0);
		else { snprintf(buf, sizeof(buf), "%d", w); DrawText(cx + 16 - TextWidth(buf, 1, 0) / 2, cy + 10, buf, 1, 0, kInk); }
		if (bi->ammo[w] >= 0) {
			snprintf(buf, sizeof(buf), "%d", bi->ammo[w]);
			DrawText(cx + 16 - TextWidth(buf, 1, 0) / 2, cy + 28, buf, 1, 0, bi->ammo[w] ? kInk : kHealthC);
		}
		snprintf(buf, sizeof(buf), "weapon %d", w);
		AddHit(cx, cy, cx + 32, cy + 37, buf, 0);
		n++;
	}
	/* Force powers the player has: tap = pick it (ZR uses it) */
	n = 0;
	for (int i = 0; i < JKBI_MAXFORCE; i++) {
		if (!(bi->forceOwned & (1u << i))) continue;
		const int cx = (n % 10) * 32, cy = 118 + (n / 10) * 31;
		const int lit = (i == bi->forceSel);
		if (lit) FillRect(cx + 1, cy, cx + 31, cy + 30, kCellOn);
		StrokeRoundRect(cx + 1, cy, cx + 31, cy + 30, 4, lit ? kAccent : kTrack);
		IconLoad(&s_fIcon[i], bi->forceIcon[i]);
		if (s_fIcon[i].state == 1) BlitIcon(&s_fIcon[i], cx + 2, cy + 1, 0);
		snprintf(buf, sizeof(buf), "jk_forcesel %d", i);
		AddHit(cx, cy, cx + 32, cy + 31, buf, 0);
		n++;
	}
	if (!n) DrawText(8, 128, "NO FORCE POWERS YET", 1, 1, kDim);
	/* quicksave, camera, quickload (held, so it can't happen by accident) */
	static const struct { int x0, x1; const char *label; const char *cmd; int hold; } kBtn[3] = {
		{ 2, 104, "QUICKSAVE", "save quick", 0 },
		{ 109, 211, "CAMERA", "cg_thirdperson !", 0 },
		{ 216, 318, "QUICKLOAD", "load quick", 1 },
	};
	for (int b = 0; b < 3; b++) {
		const int y0 = 182, y1 = 212;
		const int idx = s_nHits;
		AddHit(kBtn[b].x0, y0, kBtn[b].x1, y1, kBtn[b].cmd, kBtn[b].hold);
		const int pressed = (s_flashHit == idx && now < s_flashUntil) || s_holdHit == idx;
		if (pressed) FillRect(kBtn[b].x0 + 1, y0 + 1, kBtn[b].x1 - 1, y1 - 1, kCellOn);
		if (s_holdHit == idx && !s_holdFired) {	/* hold progress */
			int f = (int)((now - s_holdStart) * (unsigned long long)(kBtn[b].x1 - kBtn[b].x0 - 2) / BI_HOLD_MS);
			if (f > kBtn[b].x1 - kBtn[b].x0 - 2) f = kBtn[b].x1 - kBtn[b].x0 - 2;
			FillRect(kBtn[b].x0 + 1, y1 - 5, kBtn[b].x0 + 1 + f, y1 - 1, kAccent);
		}
		StrokeRoundRect(kBtn[b].x0, y0, kBtn[b].x1, y1, 5, kAccent2);
		const char *lbl = kBtn[b].label;
		DrawText((kBtn[b].x0 + kBtn[b].x1 - TextWidth(lbl, 1, 1)) / 2, y0 + 5, lbl, 1, 1, kInk);
		if (kBtn[b].hold)
			DrawText((kBtn[b].x0 + kBtn[b].x1 - TextWidth("HOLD", 1, 0)) / 2, y0 + 15, "HOLD", 1, 0, kDim);
	}
	s_biDrawnSig = s_biSig;
}

/* the info's fingerprint: the panel redraws only when it changes */
static unsigned BtmInfoSig(const JkBtmInfo *b) {
	unsigned h = 2166136261u;
	const int vals[] = { b->valid, b->health, b->armor, b->maxHealth, b->force, b->forceMax,
						 b->curWeapon, (int)b->weapons, (int)b->forceOwned, b->forceSel };
	for (size_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) { h ^= (unsigned)vals[i]; h *= 16777619u; }
	for (int w = 0; w < JKBI_MAXWEAP; w++) if (b->weapons & (1u << w)) { h ^= (unsigned)b->ammo[w]; h *= 16777619u; }
	return h;
}
/* once a frame in game (the layer's dirty query): read the game's state;
 * redraw at most 5 times a second, and only when something shown changed
 * or a button's press or hold is showing. */
static void BtmInGamePoll(void) {
	if (M4_CLSState() != 7 /* CA_ACTIVE */) return;
	{	/* M5B66 BTMFAST test-only: jk_btmBench 1 redraws the panel every frame, so BTMCOST times it */
		extern int Cvar_VariableIntegerValue(const char *var_name);
		const int jkBench = Cvar_VariableIntegerValue("jk_btmBench");
		s_btmSlowFill = (jkBench == 2);
		if (jkBench) { s_biLastCompose = 0; JK_CgBtmInfo(&s_bi); s_biSig = BtmInfoSig(&s_bi); MarkDirty(); return; }
	}
	JkBtmInfo bi;
	JK_CgBtmInfo(&bi);
	const unsigned sig = BtmInfoSig(&bi);
	const unsigned long long now = osGetTime();
	const int busy = s_holdHit >= 0 || (s_flashHit >= 0 && now < s_flashUntil + 250);
	if ((sig != s_biDrawnSig || busy) && now - s_biLastCompose >= (busy ? 50ULL : 200ULL)) {
		s_bi = bi;
		s_biSig = sig;
		s_biLastCompose = now;
		if (s_flashHit >= 0 && now >= s_flashUntil + 250) s_flashHit = -1;
		MarkDirty();
	}
}
static void BtmFire(int i) {
	char line[64];
	snprintf(line, sizeof(line), "%s\n", s_hits[i].cmd);
	Cbuf_AddText(line);
	HLog("M5B61 BOTTOM tap -> \"%s\"", s_hits[i].cmd);
	s_flashHit = i;
	s_flashUntil = osGetTime() + 150;
	MarkDirty();
}
/* sys_3ds_input.cpp, every frame in game: the finger on the bottom screen */
extern "C" void JKBtm_GameTouch(int px, int py, int touching) {
	static int s_was = 0;
	if (!s_inited || s_failed || s_state != JKBTM_INGAME) { s_was = touching; return; }
	const unsigned long long now = osGetTime();
	if (touching && !s_was) {
		for (int i = 0; i < s_nHits; i++) {
			const BtmHit *h = &s_hits[i];
			if (px < h->x0 || px >= h->x1 || py < h->y0 || py >= h->y1) continue;
			if (h->hold) { s_holdHit = i; s_holdFired = 0; s_holdStart = now; MarkDirty(); }
			else BtmFire(i);
			break;
		}
	} else if (touching && s_holdHit >= 0) {
		const BtmHit *h = &s_hits[s_holdHit];
		const int inside = px >= h->x0 && px < h->x1 && py >= h->y0 && py < h->y1;
		if (!inside) { s_holdHit = -1; MarkDirty(); }
		else if (!s_holdFired && now - s_holdStart >= BI_HOLD_MS) { s_holdFired = 1; BtmFire(s_holdHit); }
	} else if (!touching && s_holdHit >= 0) {
		s_holdHit = -1;
		MarkDirty();
	}
	s_was = touching;
}

static void Compose(void) {
	/* background: vertical gradient, full panel */
	for (int y = 0; y < PANEL_H; y++) {
		RGB c = Lerp(kBgTop, kBgBottom, y / (float)(PANEL_H - 1));
		FillRect(0, y, PANEL_W, y + 1, c);
	}
	const int headerState = (s_state != JKBTM_INGAME);
	if (headerState) {
		DrawTextGrad(MARGIN, 12, "JEDI KNIGHT", 2, kWhite, kAccent2);
		/* build tag: right-aligned, from g_m4BuildTag (single source) */
		const char *tag = g_m4BuildTag ? g_m4BuildTag : "";
		/* M5B61: full size and bright, so the build that is running can be
		 * read off the bottom screen at a glance (M5B58-60 shared a title
		 * version, and a run meant for M5B60 turned out to be M5B58) */
		DrawText(PANEL_W - MARGIN - TextWidth(tag, 2, 0), 12, tag, 2, 0, kInk);
		FillRect(MARGIN, RULE_Y, PANEL_W - MARGIN, RULE_Y + 2, kAccent);
	}
	/* state block */
	char buf[160];
	switch (s_state) {
	case JKBTM_BOOT:
		DrawText(MARGIN, 56, "STARTING", 1, 1, kDim);
		DrawText(MARGIN, 72, "Jedi Knight Academy", 2, 0, kInk);
		if (s_dataLine[0]) DrawText(MARGIN, 100, s_dataLine, 1, 0, kDim);
		break;
	case JKBTM_LOADING: {
		DrawText(MARGIN, 56, "LOADING", 1, 1, kDim);
		DrawText(MARGIN, 72, s_stage[0] ? s_stage : "Loading map", 2, 0, kInk);
		if (s_mapName[0]) DrawText(MARGIN, 100, s_mapName, 1, 0, kDim);
		/* JK M5B22: live proof the load is moving (files read + seconds) */
		if (s_loadStartMs) {
			unsigned long long secs = (osGetTime() - s_loadStartMs) / 1000ULL;
			snprintf(buf, sizeof(buf), "FILES %ld   TIME %um%02us", s_loadFiles,
					 (unsigned)(secs / 60ULL), (unsigned)(secs % 60ULL));
			DrawText(MARGIN, 112, buf, 1, 0, kInk);
			if (s_loadFile[0]) DrawText(MARGIN, 144, s_loadFile, 1, 0, kDim);
		}
		/* bar: track always; fill + percentage ONLY on a truthful
		 * n/total (§5.5) — else the dot pulse is the signal */
		StrokeRoundRect(BAR_X0, BAR_Y, BAR_X1, BAR_Y + BAR_H, 5, kTrack);
		FillRect(BAR_X0 + 1, BAR_Y + 1, BAR_X1 - 1, BAR_Y + BAR_H - 1, kTrack);
		if (BarCountable()) {
			long n = s_entN < 0 ? 0 : (s_entN > s_entTotal ? s_entTotal : s_entN);
			float frac = (float)n / (float)s_entTotal;
			int fillW = (int)((BAR_X1 - BAR_X0 - 2) * frac);
			if (fillW > 0) FillRect(BAR_X0 + 1, BAR_Y + 1, BAR_X0 + 1 + fillW, BAR_Y + BAR_H - 1, kAccent);
			snprintf(buf, sizeof(buf), "%d%%", (int)(frac * 100.0f + 0.5f));
			DrawText(PANEL_W - MARGIN - TextWidth(buf, 2, 0), BAR_Y - 2, buf, 2, 0, kInk);
		}
		/* counts row: fixed slots x 16/116/216, never reflowed */
		static const int kSlotX[3] = { 16, 116, 216 };
		static const char *kSlotLabel[3] = { "BSP", "ENTITIES", "ZONE" };
		char val[3][48];
		snprintf(val[0], sizeof(val[0]), "%s", s_bspDone ? "DONE" : "-");
		if (s_entTotal > 0) snprintf(val[1], sizeof(val[1]), "%ld / %ld", s_entN < 0 ? 0L : s_entN, s_entTotal);
		else CopyBuf(val[1], sizeof(val[1]), "-");
		if (s_zoneMB >= 0.0f) snprintf(val[2], sizeof(val[2]), "%.1f MB", (double)s_zoneMB);
		else CopyBuf(val[2], sizeof(val[2]), "-");
		for (int i = 0; i < 3; i++) {
			DrawText(kSlotX[i], 156, kSlotLabel[i], 1, 1, kDim);
			DrawText(kSlotX[i], 172, val[i], 2, 0, kInk);
		}
		break;
	}
	case JKBTM_PAUSED:
		DrawText(MARGIN, 56, "PAUSED", 1, 1, kDim);
		if (s_mapName[0]) DrawText(MARGIN, 72, s_mapName, 2, 0, kInk);
		/* subline empty: no LEVELCLK source wired (kit §8.5) */
		break;
	case JKBTM_INGAME:
		/* M5B61 BOTTOM: the player's own weapons, Force powers, health,
		 * shield and Force, and quicksave / quickload (was a fixed grid of
		 * labels, M5B14). */
		DrawInGame();
		break;
	case JKBTM_KEYS:
		/* M5B14 integration: the KEYS text-entry surface (G9). */
		DrawKeyboard();
		break;
	default: /* MENU / CREATION: state block EMPTY */
		break;
	}
	/* status strip: the ONLY always-on element (full bleed black) */
	FillRect(0, STRIP_Y, PANEL_W, PANEL_H, kStrip);
	/* dot: fill = witness liveness (A1); motion = load pulse */
	{
		const int cx = 22, cy = STRIP_Y + 12, r = 5;
		int pulseOn = 1;
		if (s_state == JKBTM_LOADING && !BarCountable())
			pulseOn = s_pulsePhase;
		if (s_witLive) {
			if (pulseOn) FillCircle(cx, cy, r, kAccent);
			else StrokeCircle(cx, cy, r, kAccent);
		} else {
			StrokeCircle(cx, cy, r, kDim);
			if (s_state == JKBTM_LOADING && !BarCountable() && pulseOn)
				FillCircle(cx, cy, 2, kDim);
		}
	}
	StripText(buf, sizeof(buf));
	DrawText(34, STRIP_Y + 8, buf, 1, 0, kInk);
	/* toggle pill (A3): exact slot, dim outline only.
	 * M5B15 F3: a pure indicator (KEYS / DONE by state) — it
	 * owns no touch hitbox outside the KEYS surface; SELECT
	 * toggles KEYS (JKBtm_RequestKeysToggle). EXEMPT in
	 * LOADING (A2) — the slot is simply empty there. */
	if (StateHasPill(s_state)) {
		StrokeRoundRect(PILL_X0, PILL_Y0, PILL_X1, PILL_Y1, 7, kDim);
		const char *lbl = (s_state == JKBTM_KEYS) ? "DONE" : "KEYS";
		DrawText(PILL_X0 + (64 - TextWidth(lbl, 1, 0)) / 2, PILL_Y0 + 5, lbl, 1, 0, kDim);
	}
	s_dirty = 0;
}

/* ------------------------------------------------------------------ */
/* Setters (fixed-buffer, change-compared, no allocation, no GL)       */
/* ------------------------------------------------------------------ */
extern "C" void JKBtm_Init(void) {
	if (s_inited) return;
	s_inited = 1;
	if (!jkaGL_BottomTargetReady()) {
		s_failed = 1;
		HLog("jkaGL: bottom target create failed - bottom UI disabled");
		return;
	}
	s_surface = (unsigned char *)malloc((size_t)TEX_W * TEX_H * 4);
	if (!s_surface) {
		s_failed = 1;
		HLog("jkaGL: bottom target create failed - bottom UI disabled");
		return;
	}
	memset(s_surface, 0, (size_t)TEX_W * TEX_H * 4);
	jkaGLGenTextures(1, &s_tex);
	jkaGLBindTexture(GL_TEXTURE_2D, s_tex);
	jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	/* JK M5B30 T3: register the panel texture with the GL
	 * layer so TEXSUBCHK witnesses its transfers across the
	 * load and cinematic windows, not only through creation
	 * (hardware-verdict-m5b29.md section 6). */
	jkaGLDebugSetPanelTex(s_tex); jkaGLTexSetLiveRect(s_tex, PANEL_W, PANEL_H);	/* M5B66 SWIZFAST */
	s_state = JKBTM_BOOT;
	s_statusFresh = 0;
	MarkDirty();
	s_forceTransfer = 1;
	HLog("JKBTM init ok surface=320x240 atlas=builtin5x7");
	HLog("JKBTM state=BOOT pill=%d", StateHasPill(JKBTM_BOOT));
	IN_SetBottomState(JKBTM_BOOT); /* M5B14 integration: seam routing */
}

extern "C" void JKBtm_SetState(int state) {
	if (state < JKBTM_BOOT || state > JKBTM_KEYS) return;
	if (state == s_state && s_inited) return;
	s_state = state;
	s_statusFresh = 0;
	if (state == JKBTM_LOADING) {
		s_loadStartMs = osGetTime();
		s_loadFiles = 0;
		s_loadFile[0] = '\0';
		/* JK M5B31 LANE8: re-create the panel texture in the
		 * load allocator epoch at the next transfer (see
		 * s_texRebuild). */
		s_texRebuild = 1;
	}
	MarkDirty();
	s_forceTransfer = 1;
	if (s_inited && !s_failed)
		HLog("JKBTM state=%s pill=%d", StateName(state), StateHasPill(state));
	/* M5B14 integration: the input seam routes touch by this
	 * state (Lane E's contract) — notify on every real change. */
	IN_SetBottomState(state);
}

extern "C" void JKBtm_SetStatus(const char *line) {
	/* §7 disposition: the legacy boot/menu strings die here — their
	 * activity survives as strip text, their tag lives in the header. */
	char norm[128];
	if (line && strstr(line, " - starting")) CopyBuf(norm, sizeof(norm), "Starting...");
	else if (line && strstr(line, " - menu")) CopyBuf(norm, sizeof(norm), "Main menu");
	else CopyBuf(norm, sizeof(norm), line ? line : "");
	if (SetBuf(s_status, sizeof(s_status), norm)) {
		s_statusFresh = 1;
		MarkDirty();
	}
}

extern "C" void JKBtm_SetStage(const char *stage) {
	if (SetBuf(s_stage, sizeof(s_stage), stage ? stage : "")) MarkDirty();
}

extern "C" void JKBtm_SetMapName(const char *name) {
	if (SetBuf(s_mapName, sizeof(s_mapName), name ? name : "")) MarkDirty();
}

extern "C" void JKBtm_SetDataLine(const char *line) {
	if (SetBuf(s_dataLine, sizeof(s_dataLine), line ? line : "")) MarkDirty();
}

extern "C" void JKBtm_SetCounts(int bspDone, long entN, long entTotal, float zoneMB) {
	int changed = 0;
	if (!!bspDone != s_bspDone) { s_bspDone = !!bspDone; changed = 1; }
	if (entN != s_entN) { s_entN = entN; changed = 1; }
	if (entTotal != s_entTotal) { s_entTotal = entTotal; changed = 1; }
	if ((zoneMB != zoneMB) != (s_zoneMB != s_zoneMB) ||
		(zoneMB == zoneMB && s_zoneMB == s_zoneMB && fabsf(zoneMB - s_zoneMB) > 0.05f)) {
		s_zoneMB = zoneMB; changed = 1;
	}
	if (changed) MarkDirty();
}

extern "C" void JKBtm_SetWitnessLive(int live) {
	live = !!live;
	if (live == s_witLive) return;
	s_witLive = live;
	MarkDirty(); /* fill change only — never a periodic transfer */
}

/* M5B14 integration — touch polling for the KEYS surface.
 * Runs inside the layer's per-frame dirty query (present
 * path, client thread): a plain HID state read, edge-detected
 * here. In INGAME the input seam owns touch (the grid); in
 * KEYS this module hit-tests its own keyboard (the seam does
 * not consume touch in KEYS/LOADING, by Lane E's routing).
 * M5B15 F3: the pill toggle branch that used to live here is
 * DELETED — in non-KEYS states this module hit-tests NOTHING,
 * so no bottom-screen tap can be taken from the game's menu
 * pointer. KEYS is entered/left via SELECT (the seam calls
 * JKBtm_RequestKeysToggle) or the KEYS surface's own cells. */
static int InPill(int x, int y) {
	return x >= PILL_X0 && x < PILL_X1 && y >= PILL_Y0 && y < PILL_Y1;
}
static void KeysTap(int px, int py) {
	static const char *kRows[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
	if (InPill(px, py)) { JKBtm_SetState(s_prevState); return; }
	for (int r = 0; r < 4; r++) {
		int y0 = KB_ROW_Y(r);
		if (py >= y0 && py < y0 + KB_ROW_H) {
			int col = px / 32;
			if (r == 3 && col >= 7) {
				IN_QueueKeyEvent(A_BACKSPACE, 1);
				IN_QueueKeyEvent(A_BACKSPACE, 0);
				return;
			}
			if (col < 10) {
				char c = kRows[r][col];
				if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
				IN_QueueCharEvent(c);
			}
			return;
		}
	}
	if (py >= KB_UTIL_Y && py < KB_UTIL_Y + KB_UTIL_H) {
		if (px < 64) {
			IN_QueueKeyEvent(A_ESCAPE, 1);
			IN_QueueKeyEvent(A_ESCAPE, 0);
		} else if (px < 192) {
			IN_QueueCharEvent(' ');
		} else if (px < 256) {
			IN_QueueConsoleToggle();
			JKBtm_SetState(s_prevState);
		} else {
			IN_QueueKeyEvent(A_ENTER, 1);
			IN_QueueKeyEvent(A_ENTER, 0);
			JKBtm_SetState(s_prevState);
		}
	}
}
static void PollTouch(void) {
	touchPosition tp;
	hidTouchRead(&tp);
	int down = (hidKeysHeld() & KEY_TOUCH) != 0;
	if (down && !s_touchWasDown) {
		if (s_state == JKBTM_KEYS) KeysTap((int)tp.px, (int)tp.py);
		/* M5B15 F3: no non-KEYS hit-testing here any more. */
	}
	s_touchWasDown = down;
}

/* M5B15 F3: the KEYS toggle (SELECT, via the input seam). */
extern "C" void JKBtm_RequestKeysToggle(void) {
	if (!s_inited || s_failed) return;
	if (s_state == JKBTM_KEYS) {
		JKBtm_SetState(s_prevState);
		return;
	}
	if (StateHasPill(s_state)) {
		s_prevState = s_state;
		JKBtm_SetState(JKBTM_KEYS);
	}
}

/* M5B15 F2 gate experiment (diagnostic twins only, never the
 * ship build): JK_GATE_BTM_EVERYFRAME makes the dirty query
 * always fire, so the gate can separate "the hook rarely
 * draws" from "the bottom target's display transfer never
 * presents" for the Azahar pure-white bottom screen. */
#ifdef JK_GATE_BTM_EVERYFRAME
static int BtmGateEveryFrame(void) { return 1; }
#else
static int BtmGateEveryFrame(void) { return 0; }
#endif

extern "C" int JKBtm_TransferDirty(void) {
	if (!s_inited || s_failed) return 0;
	PollTouch();
	if (BtmGateEveryFrame()) return 1;
	if (s_state == JKBTM_INGAME) BtmInGamePoll();	/* M5B61 BOTTOM */
	/* the 2 Hz pulse is the one sanctioned periodic redraw, and it
	 * is evaluated here (a query) rather than by any timer/thread */
	if (s_state == JKBTM_LOADING && !BarCountable()) {
		int phase = (int)((osGetTime() / 250ULL) & 1ULL);
		if (phase != s_pulsePhase) return 1;
	}
	return s_transferDirty ? 1 : 0;
}

extern "C" void JKBtm_DrawIntoFrame(void) {
	if (!s_inited || s_failed || !s_surface || !s_tex) return;
	/* pulse phase maintenance (2 Hz, LOADING + uncountable only) */
	if (s_state == JKBTM_LOADING && !BarCountable()) {
		int phase = (int)((osGetTime() / 250ULL) & 1ULL);
		if (phase != s_pulsePhase) { s_pulsePhase = phase; MarkDirty(); }
	}
	if (!s_transferDirty && !BtmGateEveryFrame()) return;
	/* coalescing: <=10 Hz during loads; state entries force through */
	unsigned long long now = osGetTime();
	if (s_state == JKBTM_LOADING && !s_forceTransfer && !BtmGateEveryFrame() &&
		s_lastTransferMs && now - s_lastTransferMs < 100ULL)
		return;
	const unsigned long long jkBtmT0 = svcGetSystemTick();	/* M5B61 BTMCOST */
	if (s_dirty) Compose();
	const unsigned long long jkBtmT1 = svcGetSystemTick();	/* M5B66 BTMFAST: compose vs upload */
	unsigned long long jkBtmT2 = 0, jkBtmT3 = 0;
	/* transfer: upload the cached surface, draw ONE textured quad.
	 * The layer has already selected the bottom target; we restore
	 * the GL state we borrowed, loadscreen-style. */
	jkaGLViewport(0, 0, PANEL_W, PANEL_H);
	jkaGLDisable(GL_DEPTH_TEST);
	jkaGLDisable(GL_BLEND);
	jkaGLDisable(GL_ALPHA_TEST);
	jkaGLDisable(GL_STENCIL_TEST);
	jkaGLDisable(GL_FOG);
	jkaGLDisable(GL_CULL_FACE);
	jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
	jkaGLEnable(GL_TEXTURE_2D);
	jkaGLBindTexture(GL_TEXTURE_2D, s_tex);
	jkBtmT2 = svcGetSystemTick();
	/* JK M5B31 LANE8: LOADING-entry texture rebuild (see
	 * s_texRebuild). Delete first — the freed 512 KB funds the
	 * re-creation — then re-gen, re-apply the panel's params
	 * and re-register the (new) name with the TEXSUBCHK panel
	 * witness. s_texUploaded=0 routes this same transfer
	 * through the full-upload branch below, which re-uploads
	 * the surface into the new texture. */
	if (s_texRebuild) {
		unsigned int oldTex = s_tex;
		s_texRebuild = 0;
		if (s_tex) {
			jkaGLDeleteTextures(1, &s_tex);
			s_tex = 0;
		}
		jkaGLGenTextures(1, &s_tex);
		jkaGLBindTexture(GL_TEXTURE_2D, s_tex);
		jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		jkaGLDebugSetPanelTex(s_tex); jkaGLTexSetLiveRect(s_tex, PANEL_W, PANEL_H);	/* M5B66 SWIZFAST */
		s_texUploaded = 0;
		HLog("JKBTM panel tex rebuilt at LOADING (old=%u new=%u) - storage re-allocated in the load allocator epoch (M5B31 LANE8)",
			 oldTex, s_tex);
	}
	if (!s_texUploaded) {
		jkaGLTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TEX_W, TEX_H, 0,
						GL_RGBA, GL_UNSIGNED_BYTE, s_surface);
		s_texUploaded = 1;
		/* JK M5B30 T3: a full upload after the first is a
		 * re-upload — the recovery half of a dropped TexSub
		 * (see the drop branch below). Through M5B29 neither
		 * event was logged for the panel, so the load /
		 * cinematic window — the window in which B29's
		 * photo shows the panel body corrupted — had no
		 * receipts at all. First event and every 32nd are
		 * printed; the counts ride JKBtm_LogExitStats. */
		if (s_transfers > 0) {
			s_panelFullUps++;
			if (s_panelFullUps == 1 || (s_panelFullUps % 32) == 0)
				HLog("JKBTM panel full re-upload #%d (transfer=%d) - recovering a dropped TexSub",
					 s_panelFullUps, s_transfers + 1);
		}
	} else {
		/* in-place re-upload; if the layer drops it (no texture or no
		 * retained copy), fall back to a full upload next transfer */
		unsigned int droppedBefore = jkaGlTexSubDroppedCount();
		/* JK M5B31 LANE8: a FROZEN panel sub is a failed transfer
		 * too. Through M5B30 the drop check watched only the
		 * dropped counter, and the M4-4 freeze arm's early return
		 * moves only the frozen counter — so a frozen panel
		 * transfer was indistinguishable from success and the
		 * full-re-upload fallback never fired. (The layer now
		 * exempts the panel from the freeze; this is the
		 * belt-and-braces half, so no future early-return class
		 * can fail silently under an unwatched counter.) */
		unsigned int frozenBefore = jkaGLDebugTexSubFrozen();
		jkaGLTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, TEX_W, TEX_H,
						   GL_RGBA, GL_UNSIGNED_BYTE, s_surface);
		if (jkaGlTexSubDroppedCount() != droppedBefore ||
			jkaGLDebugTexSubFrozen() != frozenBefore) {
			s_texUploaded = 0;
			/* JK M5B30 T3: the drop event itself, logged
			 * (cadence as the re-upload line above). The
			 * dropped counter is layer-global, but the
			 * delta is measured around this call alone, so
			 * the count is the panel's own. */
			s_panelDrops++;
			if (s_panelDrops == 1 || (s_panelDrops % 32) == 0)
				HLog("JKBTM panel texsub dropped #%d (transfer=%d) - full re-upload this transfer (M5B36)",
					 s_panelDrops, s_transfers + 1);
			/* JK M5B36: recover in the SAME transfer. Through
			 * M5B35 the full upload waited for the next
			 * transfer, so the quad below drew once over a
			 * texture whose sub had just been dropped. M5B35
			 * on hardware: panelDrops=11 during the load, and
			 * Nathan saw "a few" white flashes on the bottom
			 * screen in that window. Re-uploading here means
			 * the frame that drew the drop draws real pixels. */
			jkaGLTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TEX_W, TEX_H, 0,
							GL_RGBA, GL_UNSIGNED_BYTE, s_surface);
			s_texUploaded = 1;
			s_panelFullUps++;
		}
	}
	jkBtmT3 = svcGetSystemTick();
	jkaGLMatrixMode(GL_PROJECTION);
	jkaGLPushMatrix();
	jkaGLLoadIdentity();
	jkaGLOrtho(0.0, PANEL_W, PANEL_H, 0.0, -1.0, 1.0);
	jkaGLMatrixMode(GL_MODELVIEW);
	jkaGLPushMatrix();
	jkaGLLoadIdentity();
	/* upload rows are flipped by the layer (JKA_GL_FLIP_UPLOAD_ROWS):
	 * v runs 240/256 at the panel's top edge to 0 at its bottom */
	const float vTop = (float)PANEL_H / (float)TEX_H;
	jkaGLBegin(GL_QUADS);
	jkaGLColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	/* JK M5B26 BOTTOMFLIP: M5B25's hardware photo shows the panel upright
	 * left-to-right but flipped top-to-bottom (header at the bottom, status
	 * strip at the top). The v pair below was the M5B14 design's
	 * Azahar-unverified assumption (Azahar never presented this panel);
	 * hardware says the opposite, so v is swapped: the panel's top edge
	 * samples v=0. */
	/* JK M5B27 BOTTOMCROP: M5B26 sampled v in [0,vTop], but the layer's
	 * row flip puts surface row r at v=(255-r)/256, so the content lives in
	 * v in [1-vTop, 1], and [0,vTop] showed 16 rows of padding and cut the
	 * 16-row header (hardware: status strip gone). Orientation from the
	 * M5B25 photo: vertex y=0 lands at the screen bottom, header (high v)
	 * must be at the top, so y=0 -> 1-vTop and y=H -> 1. */
	const float vLo = 1.0f - vTop;
	jkaGLTexCoord2f(0.0f, vLo); jkaGLVertex2f(0.0f, 0.0f);
	jkaGLTexCoord2f((float)PANEL_W / (float)TEX_W, vLo); jkaGLVertex2f((float)PANEL_W, 0.0f);
	jkaGLTexCoord2f((float)PANEL_W / (float)TEX_W, 1.0f); jkaGLVertex2f((float)PANEL_W, (float)PANEL_H);
	jkaGLTexCoord2f(0.0f, 1.0f); jkaGLVertex2f(0.0f, (float)PANEL_H);
	jkaGLEnd();
	jkaGLMatrixMode(GL_MODELVIEW);
	jkaGLPopMatrix();
	jkaGLMatrixMode(GL_PROJECTION);
	jkaGLPopMatrix();
	jkaGLMatrixMode(GL_MODELVIEW);
	s_transferDirty = 0;
	s_forceTransfer = 0;
	s_lastTransferMs = now;
	s_draws++;
	s_transfers++;
	if (s_state == JKBTM_INGAME) {	/* M5B61 BTMCOST: what the panel costs in play */
		s_btmTicks += svcGetSystemTick() - jkBtmT0;
		s_btmComposeTicks += jkBtmT1 - jkBtmT0;
		s_btmStateTicks += jkBtmT2 - jkBtmT1; s_btmUpTicks += jkBtmT3 - jkBtmT2; s_btmQuadTicks += svcGetSystemTick() - jkBtmT3;
		if (++s_btmRedraws % 20 == 0)
		{
			HLog("M5B61 BTMCOST %u in-game redraws, %.2f ms each (draw + upload; M5B66: drawing %.2f, state %.2f, texture %.2f, quad %.2f; tiles changed %.1f); icons loaded=%u missing=%u in %.0f ms",
				 s_btmRedraws, (double)s_btmTicks / 268111.856 / s_btmRedraws, (double)s_btmComposeTicks / 268111.856 / s_btmRedraws,
				 (double)s_btmStateTicks / 268111.856 / s_btmRedraws, (double)s_btmUpTicks / 268111.856 / s_btmRedraws, (double)s_btmQuadTicks / 268111.856 / s_btmRedraws, (double)jkaTexSubTilesDirty / s_btmRedraws,
				 s_iconLoads, s_iconFails, (double)s_iconTicks / 268111.856); }
	}
}

extern "C" void JKBtm_Stats(int *draws, int *transfers) {
	if (draws) *draws = s_draws;
	if (transfers) *transfers = s_transfers;
}

extern "C" void JKBtm_LogExitStats(void) {
	HLog("JKBTM draws=%d transfers=%d lastState=%s witlive=%d loadpumps=%d panelDrops=%d panelFullUps=%d",
		 s_draws, s_transfers, StateName(s_state), s_witLive, s_pumps,
		 s_panelDrops, s_panelFullUps);
}


/* JK M5B22 — LOAD PUMP. Called on every FS_ReadFile (z_memman_pc.cpp
 * JK_FS_ReadNameBegin). While LOADING, at most every 250 ms, it
 * recomposes the panel (files read, elapsed time, current file, the
 * pulse dot) and presents the bottom screen on its own through
 * jkaGL_PumpBottomOnly -- a no-op whenever an engine frame is open.
 * Outside LOADING it is one compare. */
extern "C" void JKBtm_LoadPump(const char *psName) {
	if (!s_inited || s_failed || s_state != JKBTM_LOADING) return;
	s_loadFiles++;
	if (psName) {
		const char *b = strrchr(psName, '/');
		b = b ? b + 1 : psName;
		CopyBuf(s_loadFile, sizeof(s_loadFile), b);
	}
	unsigned long long now = osGetTime();
	if (s_lastPumpMs && now - s_lastPumpMs < 500ULL) return; /* M5B37: 250 -> 500 ms */
	s_lastPumpMs = now;
	MarkDirty();
	s_forceTransfer = 1;
	{
		unsigned long long t0 = jkProfNow(); /* M5B37 LOADPROF */
		if (jkaGL_PumpBottomOnly()) s_pumps++;
		jkProfTicks[JKP_BTMPUMP] += jkProfNow() - t0;
		jkProfCount[JKP_BTMPUMP]++;
	}
}
