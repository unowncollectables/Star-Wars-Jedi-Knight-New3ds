/* jk_btm.h — M5B14 Lane D: the bottom-screen spec UI module
 * (phase2/bottom-ui-impl-spec.md §6.1, reconciled by
 * phase2/bottom-ui-build-order.md §6 — the 8-step build order).
 *
 * Host-side module beside client_boot.cpp / jk_witness.cpp. It owns
 * the UI state machine, all composition, the glyph atlas and the
 * draw entry point. It contains NO engine calls and is called only
 * through the setters below. It NEVER opens or closes a citro3d
 * frame and never waits on the GX command queue (registry class 80
 * stays ABSENT-by-structure): drawing happens only inside
 * JKBtm_DrawIntoFrame, which the GL layer invokes from its present
 * path, inside the renderer's already-open frame, only when this
 * module reports transfer-dirty (jkaGL_SetBottomDirtyFn).
 *
 * All setters: fixed-buffer writes, change-compared, no allocation,
 * no GL calls, callable from any thread the HStatus feed already
 * runs on. Setters called before JKBtm_Init() write the pre-init
 * latch only (§6.3); init composes BOOT from the latch.
 *
 * Amendments built as written (bottom-ui-build-order.md §5):
 *   A1 — JKBtm_SetWitnessLive: the status dot's FILL is witness
 *        liveness (solid accent = stream flowing, dim/hollow = not);
 *        its MOTION is the load pulse. Two channels, one element.
 *        The setter's ONLY sanctioned caller is the client frame
 *        loop's existing per-frame poll — never the witness sampler
 *        thread (see the integration note in jk_btm.cpp).
 *   A2 — the KEYS pill is EXEMPT in the LOADING composition (the
 *        status strip is NOT exempt).
 *   A3 — toggle slot exact geometry: x 240..304, y 219..237
 *        (64x18), dim token, 1px outline only, label KEYS, inert.
 *
 * M5B15 F3 amendment (gate-convicted, m5b14-azahar-visual-
 * gate.md F3): the pill is a pure INDICATOR. Its A3 geometry
 * is unchanged and it still reads KEYS / DONE by state, but
 * it owns no touch hitbox outside the KEYS surface: in the
 * M5B14 integration the pill's tap zone (x2-mapped onto the
 * top-screen UI) covered the right ~80% of the menus' NEXT
 * rect and ate its clicks, and the all-menu census in
 * m5-15-impl.md proves no in-strip slot is free of some
 * menu's controls. The KEYS surface is now toggled by
 * SELECT in non-game states (the input seam calls
 * JKBtm_RequestKeysToggle). Inside KEYS, the pill cell is
 * the DONE key of the port's own keyboard — the one place
 * its hitbox == its visual bounds with no game control
 * beneath it (the menu pointer is not live in KEYS).
 */
#ifndef JK_BTM_H
#define JK_BTM_H

#ifdef __cplusplus
extern "C" {
#endif

/* States (impl spec §4). */
enum {
	JKBTM_BOOT = 0,
	JKBTM_MENU = 1,
	JKBTM_CREATION = 2,
	JKBTM_LOADING = 3,
	JKBTM_INGAME = 4,
	JKBTM_PAUSED = 5,
	JKBTM_KEYS = 6	/* M5B14 integration: the KEYS text-entry surface
					 * (input-completion-design §5, G9) — entered by
					 * tapping the pill in any pill state, left via
					 * the pill / ENTER / CONSOLE cells. Values mirror
					 * the input seam's JKIN_BS_* exactly. */
};

/* After GL init (the host registers JKBtm_DrawIntoFrame +
 * JKBtm_TransferDirty with the GL layer beside this call). Creates
 * the cached surface + texture; on any failure the module stays
 * inert and logs the §3.2 failure line — never a boot blocker. */
void JKBtm_Init(void);

/* State machine drive. Change-only: a repeat costs nothing. Emits
 * the D1 receipt on a real change: JKBTM state=<NAME> pill=<0|1>
 * (pill=0 only for LOADING — amendment A2). */
void JKBtm_SetState(int state);

/* M5B15 F3: the KEYS-surface toggle, called by the input seam
 * on SELECT in non-game states. In a pill state: enter KEYS
 * (remembering the state to return to). In KEYS: return to
 * the remembered state. A no-op before init / on failure and
 * in states without a pill (LOADING, INGAME). */
void JKBtm_RequestKeysToggle(void);

/* Status-strip text feed — the HStatus sink (impl spec §7). The
 * legacy boot/menu strings are normalised here per the §7
 * disposition table ("... - starting" -> "Starting...", "... -
 * menu" -> "Main menu"); "Loading..." / "In game" pass through. */
void JKBtm_SetStatus(const char *line);

/* Boot-stage headline source (the loadscreen feed, impl spec
 * §6.2 #4). Stage NAMES only — the loadscreen's percentages are
 * never forwarded (honesty rule, impl spec §5.5). */
void JKBtm_SetStage(const char *stage);

/* Map name latched at the CM claim (filename-derived, path and
 * extension stripped by the caller — no invented display names). */
void JKBtm_SetMapName(const char *name);

/* BOOT subline: the data-check result, latched from the boot's own
 * FS probe ("Data found: Jedi Academy base" / "No data found - see
 * top screen"). The UI latches the result; it does not probe. */
void JKBtm_SetDataLine(const char *line);

/* LOADING counts row (impl spec §5.4). Real counters only:
 * bspDone 0/1 (the CM claim serve); entN/entTotal the entity-spawn
 * pair (-1 = no truthful source, slot renders "-"); zoneMB the zone
 * layer's live figure (<0 or NaN = "-"). The bar fills ONLY while
 * entTotal > 0; otherwise the status dot pulses (2 Hz). */
void JKBtm_SetCounts(int bspDone, long entN, long entTotal, float zoneMB);

/* A1: witness liveness for the status dot's fill channel.
 * Change-only (a fill change is a change-only event — no periodic
 * transfers from this channel). Exactly one caller is sanctioned:
 * the client frame loop's per-frame poll. */
void JKBtm_SetWitnessLive(int live);

/* The GL present hook. No-op unless transfer-dirty; draws the
 * composed cached surface as ONE textured quad onto the bottom
 * target the layer has already selected. Never opens a frame. */
void JKBtm_DrawIntoFrame(void);

/* Dirty query registered with the GL layer: 1 when DrawIntoFrame
 * would draw. The layer skips the hook (and the target switch)
 * entirely while this reads 0 — steady state costs zero. */
int JKBtm_TransferDirty(void);

/* Gate/exit receipts (impl spec §6.1). */
void JKBtm_Stats(int *draws, int *transfers);

/* Step 8: emit the exit stats line beside the M4 EXIT receipts:
 * "JKBTM draws=<n> transfers=<n> lastState=<NAME> witlive=<0|1>".
 * A log read of plain counters only — safe on the parked-exit path
 * (it is the one UI call that path sanctions, impl spec §4). */
void JKBtm_LogExitStats(void);

/* JK M5B22 load pump: call per file read; while LOADING it presents
 * the bottom panel alone (<=4 Hz) so a long load visibly moves. */
void JKBtm_LoadPump(const char *psName);

#ifdef __cplusplus
}
#endif

#endif /* JK_BTM_H */
