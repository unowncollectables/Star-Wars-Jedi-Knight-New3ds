/* M4 platform3ds — input seam (scope M4): libctru HID -> Sys_QueEvent,
 * replacing shared/sdl/sdl_input.cpp. M4-1 depth (scope §3): D-pad ->
 * cursor keys, A -> Enter, B -> Escape — enough to move a menu
 * highlight and activate/back out; START -> host exit request (the
 * harness convention). Circle pad -> SE_MOUSE deltas (menu mouse +
 * in-game look share the queue); touch -> logged stub in M4-1
 * (full touch-as-mouse is M4-2 scope).
 *
 * JK M5B14 — input completion G4-G13 (phase2/input-completion-
 * design.md, the assignment authority; brief m5b14-brief.md
 * §0.5). Builds on the M5B13 seam below, in place:
 *   G4 Force: R -> 'f' (+useforce, plain HID — survives an
 *       IRRST failure); in-game D-pad <-/-> -> 'q'/'e'
 *       (forceprev/forcenext); touch GRID Force cells ->
 *       A_F1..A_F4 direct + 'q'/'e' flanks.
 *   G5 weapons: in-game D-pad up/down -> ']'/ '['
 *       (weapnext/weapprev); GRID weapon cells -> '1'..'0','-'.
 *   G6 style: L tap -> 'l' (saberAttackCycle impulse).
 *   G7 crouch/walk: L hold (>= IN_TAP_MS) -> 'c' (+movedown);
 *       GRID WALK cell latches A_SHIFT (+speed).
 *   G8 quicksave/load: SELECT tap -> command "save quick",
 *       SELECT long-press (>= IN_LONG_MS) -> "load quick",
 *       via IN_FireCommand (Cbuf_AddText); GRID SAVE/LOAD
 *       cells -> "uimenu ingamesavemenu" / "ingameloadmenu".
 *   G9 SE_CHAR/console: exported IN_QueueCharEvent /
 *       IN_QueueKeyEvent / IN_QueueConsoleToggle entry points
 *       the bottom-UI KEYS surface calls (see the interface
 *       block below); console key is A_CONSOLE — keycodes.h
 *       has no A_GRAVE (design §5 spelling-fix rule;
 *       cl_keys.cpp binds A_CONSOLE to toggleconsole).
 *   G10 touch: MENU states = pointer (absolute-position
 *       delta + A_MOUSE1 press/drag); IN-GAME = labelled
 *       selection GRID (hit-test geometry owned here, the
 *       bottom-UI lane renders cells at these coordinates);
 *       KEYS state = input seam does not consume touch.
 *   G11 START -> A_ESCAPE (host hard-exit removed; HOME is
 *       the platform exit).
 *   G12 dead budget: every physical source assigned (§6 of
 *       the design) — SELECT/L/R/touch/C-stick all live.
 *   G13 sensitivity: named cvars in_padMenuScale,
 *       in_stickLookScale, in_stickLookDz, in_stickLookCurve
 *       (0 = M5B13 linear, 1 = signed-square, default 1 per
 *       design §3.6) + named constants IN_TAP_MS/IN_LONG_MS/
 *       IN_PAD_MENU_DZ/IN_PAD_MOVE_DZ. No stock-accident
 *       values remain.
 * Census (design §7): all 59 jaconfig.cfg binds covered —
 * 44 MAPPED, 6 COMMAND, 6 CONSTRUCTION, 2 SUPERSEDED,
 * 1 VESTIGIAL. MENU-context mappings are byte-identical to
 * M5B13 everywhere; every remap below is IN-GAME only and
 * releases on context exit (the G3 rule, extended §5.1).
 *
 * JK M5B15 — the two gate-convicted input fixes
 * (phase2/m5b14-azahar-visual-gate.md F3/F4; brief
 * phase2/m5b15-brief.md):
 *   F4: the menu touch pointer is a STAGED, ANCHORED tap.
 *       M5B14 computed the touch-down delta from this seam's
 *       cursor estimate, but the engine's UI cursor also
 *       moves WITHOUT the seam (keyboard focus nav calls
 *       Menu_HandleMouseMove on the focused item's corner —
 *       ui_shared.cpp), so the estimate desynced from the
 *       engine cursor and clicks landed off the touched
 *       point — dead on large targets, not just NEXT. The
 *       staged tap re-anchors by construction: one stage
 *       per IN_Frame — the slam (a -4096 delta; the UI
 *       cursor clamps to (0,0) wherever it was and the
 *       estimate follows to a KNOWN (0,0)), the exact
 *       delta to the touched point, A_MOUSE1 down, and
 *       the up on the finger's release (or tap
 *       completion). One stage per frame is LOAD-BEARING,
 *       not pacing: Sys_QueEvent merges consecutive
 *       SE_MOUSE events, so two deltas queued in one
 *       frame fuse into their sum and the intermediate
 *       position is never visited — the first M5B15 cut
 *       queued slam+delta in one frame and the uiprobe
 *       twin caught the click hit-testing at (0,0)
 *       (m5b15-azahar-visual-gate.md). With a drain
 *       (Com_EventLoop) between stages, the hover-focus
 *       update (Display_MouseMove) is also applied before
 *       the click hit-tests. Pad/stick menu deltas stay
 *       relative (they never trusted the estimate).
 *       A marker-armed synthetic driver (sdmc:/jka/jk-
 *       clicktest, the etc= A/B marker pattern) fires the
 *       same staged taps at NEW -> NEXT -> NEXT -> NEXT so
 *       the Azahar gate can prove the chain end-to-end with
 *       per-step logs; inert without the marker.
 *   F3: the KEYS pill no longer owns ANY touch in the menu
 *       pointer states. The M5B14 seam suppressed the
 *       pointer click for taps in the pill rect and the
 *       bottom module toggled KEYS from the same rect; the
 *       pill's x2 image covers the right ~80% of NEXT's
 *       rect, and the all-menu census (m5-15-impl.md) proves
 *       NO replacement slot in the strip's mapped band is
 *       free of some menu's controls — relocation cannot
 *       satisfy "never overlap". Arbitration instead: in
 *       non-game states SELECT toggles the KEYS surface
 *       (JKBtm_RequestKeysToggle); the pill stays drawn in
 *       its A3 slot as the state indicator (KEYS/DONE) and
 *       its only remaining hitbox is the DONE cell INSIDE
 *       the KEYS surface, where the pointer is not live.
 *       Every bottom-screen tap in a menu state is now the
 *       game's.
 *
 * JK M5B13 — input gaps G1-G3 (phase2/input-menu-audit.md §4).
 * The audit convicted the M4-1 seam as a menu stub: of the 59 SP
 * binds, seven actions were reachable in-game; attack, Force,
 * weapon select, saber style, strafe, crouch and quicksave had
 * no physical source. G1-G3 are the minimum viable set, all
 * seam-local:
 *   G1: ZL/ZR join kMap as A_MOUSE2/A_MOUSE1 (alt-attack /
 *       attack — the binds' own keys). ZL/ZR and the C-stick
 *       ride the IRRST service, which nothing in the harness
 *       initialised before this build: IN_Init now attempts
 *       irrstInit and logs the result; if it fails, G1/G2
 *       stay dark and the M4-1 surface is untouched.
 *   G2: the C-stick is read every frame (hidCstickRead) and
 *       queued as SE_MOUSE deltas — the right-thumb look
 *       stick. It is live in menus too (additive with the
 *       circle-pad mouse; relative deltas simply sum).
 *   G3: the circle pad's job splits by context. In menus
 *       (anything but CA_ACTIVE with no key catcher) it is
 *       the mouse, exactly as M4-1..M5B12 shipped. In-game
 *       (CA_ACTIVE, Key_GetCatcher() == 0, via the cl_probe
 *       accessors) it becomes movement: threshold key
 *       emulation of the binds' own keys — A_CURSOR_UP /
 *       A_CURSOR_DOWN (+forward/+back, the D-pad's keys)
 *       and 'a'/'d' (+moveleft/+moveright — strafe, which
 *       had no source at all). Emulated keys are released
 *       on any context exit, so a menu opened mid-push
 *       never inherits a stuck key. The engine joystick
 *       path (SE_JOYSTICK_AXIS + in_joystick) was the
 *       audit's alternative; it was NOT taken because
 *       CL_JoystickMove spends AXIS_SIDE on turning unless
 *       +strafe is held — key emulation delivers the binds'
 *       exact semantics with no engine ambiguity, and the
 *       axis feed remains the later refinement (audit G3).
 * (G4-G13 were out of scope in M5B13; they land above.)
 *
 * JKA SP keynums are the fakeAscii_t values from client/keycodes.h
 * (A_CURSOR_UP, A_ENTER, ...), the same values sdl_input.cpp queues.
 * Events go through Sys_QueEvent so Com_EventLoop / cl_keys are
 * untouched. IN_Frame is called by Com_Frame every iteration. */
#include <math.h>
#include <3ds.h>
#include <stdio.h> /* M5B15: clicktest marker fopen */
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "sys/sys_public.h"
#include "sys/sys_local.h" /* Sys_QueEvent, IN_* decls */
#include "client/keycodes.h"

#include "../source/harness_log.h"
#include "m4_platform.h"

struct KeyMap { u32 hid; int key; const char *name; };
static const KeyMap kMap[] = {
	{ KEY_DUP,    A_CURSOR_UP,    "DPAD-UP" },
	{ KEY_DDOWN,  A_CURSOR_DOWN,  "DPAD-DOWN" },
	{ KEY_DLEFT,  A_CURSOR_LEFT,  "DPAD-LEFT" },
	{ KEY_DRIGHT, A_CURSOR_RIGHT, "DPAD-RIGHT" },
	{ KEY_A,      A_ENTER,        "A" },
	{ KEY_B,      A_ESCAPE,       "B" },
	{ KEY_X,      A_SPACE,        "X" },
	{ KEY_Y,      A_TAB,          "Y" },
	/* JK M5B13 G1: the shoulders produce the mouse-button
	 * keynums the attack binds live on (MOUSE1 = +attack,
	 * MOUSE2 = +altattack in the SP config). They ride
	 * IRRST (see IN_Init); in menus a MOUSE1 key event is
	 * the click the UI already understands. */
	{ KEY_ZR,     A_MOUSE1,       "ZR" },
	{ KEY_ZL,     A_MOUSE2,       "ZL" },
};
static u32 s_prevHeld = 0;
static bool s_irrstLive = false;	/* M5B13: our irrstInit succeeded */

/* JK M5B13 G3: circle-pad movement emulation state (the
 * four emulated keys, in A_CURSOR_UP / A_CURSOR_DOWN /
 * 'a' / 'd' order). Tracked so threshold crossings queue
 * exactly one down and one up per push, and so a context
 * exit can release whatever is still held. */
static bool s_padKey[4] = { false, false, false, false };
static const int s_padKeynum[4] = { A_CURSOR_UP, A_CURSOR_DOWN, 'a', 'd' };

static void IN_SetPadKey(int i, bool bDown) {
	if (s_padKey[i] == bDown) return;
	s_padKey[i] = bDown;
	Sys_QueEvent(0, SE_KEY, s_padKeynum[i], bDown ? qtrue : qfalse, 0, NULL);
}

static void IN_ReleasePadKeys(void) {
	for (int i = 0; i < 4; i++) IN_SetPadKey(i, false);
}

/* =================================================================
 * JK M5B14 (G4-G13) — constants, cvars, state, shared helpers.
 * =============================================================== */

/* Tap/hold thresholds (design §5.2) and pad deadzones (G13):
 * named, beside the sensitivity cvars, never literals inline. */
#define IN_TAP_MS		250	/* L: tap < this, hold >= this */
#define IN_LONG_MS		600	/* SELECT: long-press threshold */
#define IN_PAD_MENU_DZ		24	/* circle-pad menu-mouse deadzone (M5B13 value, now named) */
#define IN_PAD_MOVE_DZ		48	/* circle-pad movement threshold (M5B13 value, now named) */
#define IN_TOUCH_SCALE		2	/* bottom 320x240 -> UI virtual 640x480 */

/* Sensitivity cvars (design §3.6, G13). Defaults reproduce the
 * M5B13 magnitudes: scale 0.125 == the shipped /8; stick
 * deadzone 24 == the shipped constant. Curve default 1 =
 * signed-square (the design's named default to evaluate);
 * 0 = the M5B13 linear shape, cvar-selectable. */
static cvar_t *in_padMenuScale = NULL;
static cvar_t *in_stickLookScale = NULL;
static cvar_t *in_stickLookDz = NULL;
static cvar_t *in_stickLookCurve = NULL;
/* JK M5B60 STICKTURN: in game the C-stick turns at a set speed in degrees
 * a second, so turning no longer slows down when the frame rate drops
 * (M5B13-B59 added a fixed step per frame: about 67 deg/s at 17 fps).
 * in_stickTurnRate is the full-push rate at the game's own Mouse
 * Sensitivity of 5 (Options > Controls > Mouse/Joystick, cvar
 * "sensitivity", 2-30); that slider scales it, since the stick's
 * motion goes through the same mouse path as before. */
static cvar_t *in_stickTurnRate = NULL;
#define IN_CSTICK_FULL	136	/* C-stick reading taken as a full push (nub tops out ~146-156) */

/* Bottom-UI state as reported by the bottom-UI lane through
 * IN_SetBottomState (design §5.1). Values mirror the bottom
 * module's states; KEYS is the overlay state of design §4.3.
 * -1 = lane has not reported (touch routing falls back to the
 * engine context test alone). */
enum {
	JKIN_BS_UNKNOWN = -1,
	JKIN_BS_BOOT = 0, JKIN_BS_MENU = 1, JKIN_BS_CREATION = 2,
	JKIN_BS_LOADING = 3, JKIN_BS_INGAME = 4, JKIN_BS_PAUSED = 5,
	JKIN_BS_KEYS = 6
};
static int s_bottomState = JKIN_BS_UNKNOWN;

/* First-fire proof slots (design §5.5): every new source logs
 * its first fire once per run; the card reads them by name. */
enum {
	FF_R = 0, FF_L_TAP, FF_L_HOLD, FF_DPAD_UP, FF_DPAD_DOWN,
	FF_DPAD_LEFT, FF_DPAD_RIGHT, FF_SELECT_TAP, FF_SELECT_LONG,
	FF_START, FF_TOUCH_PTR, FF_GRID_WEAPON, FF_GRID_FORCE,
	FF_GRID_FORCECYCLE, FF_GRID_WALK, FF_GRID_CAM, FF_GRID_CENTRE,
	FF_GRID_SAVE, FF_GRID_LOAD, FF_KEYS_CHAR, FF_KEYS_KEY,
	FF_KEYS_CONSOLE, FF_SELECT_KEYS, FF_COUNT
};
static bool s_firstFire[FF_COUNT] = { false };
static void IN_FirstFire(int slot, const char *line) {
	if (s_firstFire[slot]) return;
	s_firstFire[slot] = true;
	HLog("%s", line);
}

/* Command injection (design §5.3): one helper, main-thread
 * (IN_Frame) context, executes next frame via the command
 * pump. Every fire is logged with its physical source. */
static void IN_FireCommand(const char *cmd, const char *source) {
	char buf[64];
	snprintf(buf, sizeof(buf), "%s\n", cmd);
	Cbuf_AddText(buf);
	HLog("IN: cmd \"%s\" (%s)", cmd, source);
}

/* Dual-use button state (design §5.2). */
static bool		s_lActive = false;	/* L currently held */
static bool		s_lHoldFired = false;	/* L hold ('c' down) emitted */
static unsigned long	s_lDownMs = 0;
static bool		s_selActive = false;	/* SELECT currently held (in-game) */
static bool		s_selLongFired = false;	/* SELECT long-press already fired */
static unsigned long	s_selDownMs = 0;

/* WALK latch (design §4.2): GRID WALK toggles A_SHIFT. */
static bool s_walkLatch = false;

/* JK M5B61 LAYOUT: the buttons. menuKey 0 = the button does nothing in
 * menus. D-pad, START, the sticks and touch are handled on their own. */
struct InBtn { u32 hid; int gameKey; int menuKey; const char *name; const char *gameWhat; };
static const InBtn s_btn[] = {
	{ KEY_A,      A_SPACE,  A_ENTER,  "A",      "jump (+moveup)" },
	{ KEY_B,      'l',      A_ESCAPE, "B",      "saber style (saberAttackCycle)" },
	{ KEY_X,      A_ENTER,  A_SPACE,  "X",      "use (+use)" },
	{ KEY_Y,      ']',      0,        "Y",      "next weapon (weapnext)" },
	{ KEY_R,      A_MOUSE1, 0,        "R",      "attack (+attack)" },
	{ KEY_L,      'c',      0,        "L",      "crouch (+movedown)" },
	{ KEY_ZR,     'f',      A_MOUSE1, "ZR",     "Force power (+useforce)" },
	{ KEY_ZL,     A_MOUSE2, A_MOUSE2, "ZL",     "second attack (+altattack)" },
	{ KEY_SELECT, A_TAB,    0,        "SELECT", "datapad" },
};
#define IN_BTN_COUNT ((int)(sizeof(s_btn) / sizeof(s_btn[0])))
static int s_btnKey[IN_BTN_COUNT] = { 0 };	/* key each held button sent at its press */

/* JK M5B61 MOVE / AIM: what the sticks ask for, taken by cl_input.cpp
 * when it builds the move command (IN_JkPadTake). */
static float s_moveFwd = 0.0f, s_moveSide = 0.0f;	/* -1..1, circle pad */
static float s_aimYaw = 0.0f, s_aimPitch = 0.0f;	/* degrees owed at sensitivity 5 */
static float s_aimBoostMs = 0.0f;			/* time at a full sideways push */
static cvar_t *in_aimRate = NULL, *in_aimDz = NULL, *in_aimCurve = NULL;
static cvar_t *in_aimPitch = NULL, *in_aimBoost = NULL, *in_moveDz = NULL;
#define IN_CSTICK_RIM	136.0f	/* C-stick reading taken as a full push */

/* JK M5B61 AIM: the C-stick, in game. One round deadzone and one curve
 * on how far the stick is pushed (M5B60 shaped each axis on its own,
 * which bent diagonals and made a small push start slow), up/down a bit
 * slower than left/right, and when the stick is held fully sideways the
 * turn speeds up after a moment, so turning round is quick while aiming
 * stays fine. Degrees a second at the game's Mouse Sensitivity 5; that
 * slider (2-30) scales all of it and Invert Mouse flips up/down. */
static void IN_AimFrame(int rawX, int rawY, unsigned long gapMs) {
	const float gap = (float)(gapMs > 100 ? 100 : gapMs) * 0.001f;
	const float fx = (float)rawX, fy = (float)rawY;
	const float r = sqrtf(fx * fx + fy * fy);
	const float dz = in_aimDz ? in_aimDz->value : 14.0f;
	if (r <= dz || gap <= 0.0f) { s_aimBoostMs = 0.0f; return; }
	float t = (r - dz) / (IN_CSTICK_RIM - dz);
	if (t > 1.0f) t = 1.0f;
	const float curve = in_aimCurve ? in_aimCurve->value : 1.6f;
	const float resp = powf(t, curve < 1.0f ? 1.0f : curve);
	const float ux = fx / r, uy = fy / r;
	float rate = in_aimRate ? in_aimRate->value : 200.0f;
	if (t >= 0.97f && (ux > 0.85f || ux < -0.85f)) {
		s_aimBoostMs += gap * 1000.0f;
		/* after 0.2 s at the rim, ramp up over 0.35 s */
		float k = (s_aimBoostMs - 200.0f) / 350.0f;
		if (k > 1.0f) k = 1.0f;
		if (k > 0.0f) rate *= 1.0f + k * (in_aimBoost ? in_aimBoost->value : 0.75f);
	} else {
		s_aimBoostMs = 0.0f;
	}
	s_aimYaw += ux * resp * rate * gap;
	s_aimPitch += uy * resp * rate * gap * (in_aimPitch ? in_aimPitch->value : 0.7f);
}

/* M5B61 test only: in_jkTestSticks "padX padY cX cY" stands in for the
 * two sticks, so the emulator can check movement and aim without a
 * person. Empty (the default) = the real sticks. */
static cvar_t *in_jkTestSticks = NULL;
static void IN_TestStick(circlePosition *p, int first) {
	if (!in_jkTestSticks || !in_jkTestSticks->string[0]) return;
	int v[4] = { 0, 0, 0, 0 };
	if (sscanf(in_jkTestSticks->string, "%d %d %d %d", &v[0], &v[1], &v[2], &v[3]) == 4) {
		p->dx = (s16)v[first]; p->dy = (s16)v[first + 1];
	}
}

/* cl_input.cpp, once per move command: the circle pad's push and the
 * aim owed since the last command (then cleared). */
extern "C" void IN_JkPadTake(float *fwd, float *side, float *yawDeg, float *pitchDeg) {
	*fwd = s_moveFwd; *side = s_moveSide;
	*yawDeg = s_aimYaw; *pitchDeg = s_aimPitch;
	s_aimYaw = s_aimPitch = 0.0f;
}

/* D-pad: menu cursor emission tracked per direction so a
 * context exit can release a cursor key held across it. */
static bool s_dpadMenu[4] = { false, false, false, false };
static const u32 s_dpadHid[4] = { KEY_DUP, KEY_DDOWN, KEY_DLEFT, KEY_DRIGHT };
static const int s_dpadMenuKey[4] = { A_CURSOR_UP, A_CURSOR_DOWN, A_CURSOR_LEFT, A_CURSOR_RIGHT };
/* In-game selection cross (design §3.2), same order:
 * UP=']' weapnext, DOWN='[' weapprev, LEFT='q' forceprev,
 * RIGHT='e' forcenext — the binds' own keynums. */
static const int s_dpadCrossKey[4] = { ']', '[', 'q', 'e' };
static const int s_dpadCrossFF[4] = { FF_DPAD_UP, FF_DPAD_DOWN, FF_DPAD_LEFT, FF_DPAD_RIGHT };

/* Touch state. s_mouseEst tracks the UI cursor position this
 * seam believes in (every SE_MOUSE delta it emits in menu
 * contexts updates it). M5B14 made touch absolute by emitting
 * the delta from this estimate to the touched point — F4's
 * gate evidence killed that: the engine cursor also moves
 * without the seam (keyboard focus nav), so the estimate
 * desyncs. M5B15 trusts the estimate only inside a staged
 * tap, immediately after the anchor slam re-zeros it (the
 * tap block below). */
static int s_mouseEstX = 320, s_mouseEstY = 240;
static bool s_touchBtn = false;		/* menu pointer: A_MOUSE1 held by touch */
static bool s_touchActive = false;	/* any touch contact this frame sequence */
static int s_touchLastX = 0, s_touchLastY = 0;

/* JK M5B15 F4: the staged anchored tap (see the header note).
 * Stage 0 idle; 1 = anchor slam queued, next frame the target
 * delta; 2 = target delta queued, next frame the click down;
 * 3 = click down, the up follows the finger's release (a real
 * tap) or the next frame (a synthetic tap / an already-lifted
 * finger). The estimate is only trusted INSIDE a tap, where
 * the slam has just re-anchored it — never across taps. */
static int s_tapStage = 0;
static int s_tapTargetX = 0, s_tapTargetY = 0;
static bool s_tapReleased = false;	/* finger lifted (or synthetic) */
static bool s_tapSynthetic = false;

static void IN_MouseDelta(int dx, int dy, bool bTrackEst) {
	if (!dx && !dy) return;
	Sys_QueEvent(0, SE_MOUSE, dx, dy, 0, NULL);
	if (bTrackEst) {
		s_mouseEstX += dx; if (s_mouseEstX < 0) s_mouseEstX = 0; if (s_mouseEstX > 639) s_mouseEstX = 639;
		s_mouseEstY += dy; if (s_mouseEstY < 0) s_mouseEstY = 0; if (s_mouseEstY > 479) s_mouseEstY = 479;
	}
}

static void IN_TapBegin(int uiX, int uiY, bool synthetic) {
	s_tapTargetX = uiX; s_tapTargetY = uiY;
	s_tapSynthetic = synthetic;
	s_tapReleased = synthetic;	/* synthetic taps auto-complete */
	/* Records only — NOTHING is queued here. Every stage's
	 * event is queued by IN_TapService, exactly one per
	 * IN_Frame, so a Com_EventLoop drain always separates
	 * two stages. The first M5B15 cut queued the slam here
	 * and the target delta in the same frame's service
	 * call; Sys_QueEvent MERGES consecutive SE_MOUSE
	 * events (sys_event.cpp: an undrained previous mouse
	 * event absorbs the next delta), the two fused into
	 * one (-3576,-3640) event, and the click hit-tested
	 * at (0,0) — the uiprobe twin's prints convicted it
	 * (m5b15-azahar-visual-gate.md). */
	s_tapStage = 1;
}

static void IN_TapService(void) {
	if (s_tapStage == 1) {
		/* The anchor slam: a delta so large the engine UI
		 * cursor clamps to (0,0) wherever it actually was
		 * — including positions the seam never saw
		 * (keyboard focus nav moves it). The estimate
		 * follows to the same known (0,0). */
		IN_MouseDelta(-4096, -4096, true);
		s_tapStage = 2;
		HLog("M5B19 IN TAP anchor slam (cursor+est -> 0,0) target=(%d,%d)%s",
			s_tapTargetX, s_tapTargetY, s_tapSynthetic ? " [clicktest]" : "");
	} else if (s_tapStage == 2) {
		IN_MouseDelta(s_tapTargetX - s_mouseEstX, s_tapTargetY - s_mouseEstY, true);
		s_tapStage = 3;
		HLog("M5B19 IN TAP target delta -> est (%d,%d)", s_mouseEstX, s_mouseEstY);
	} else if (s_tapStage == 3) {
		Sys_QueEvent(0, SE_KEY, A_MOUSE1, qtrue, 0, NULL);
		s_touchBtn = true;
		s_tapStage = 4;
		HLog("M5B19 IN TAP click down at (%d,%d)", s_tapTargetX, s_tapTargetY);
	} else if (s_tapStage == 4 && s_tapReleased) {
		Sys_QueEvent(0, SE_KEY, A_MOUSE1, qfalse, 0, NULL);
		s_touchBtn = false;
		s_tapStage = 0;
		s_tapReleased = false;
		s_tapSynthetic = false;
		HLog("M5B19 IN TAP click up");
	}
}

/* JK M5B15 F4 proof driver: marker-armed (sdmc:/jka/jk-
 * clicktest, the etc= A/B pattern in gl_texture.c), the seam
 * fires staged taps at the real user path's buttons — main
 * menu NEW (36,212,130,24), then NEXT (455,444,130,24) on the
 * difficulty, character and saber menus in turn — so the
 * Azahar gate can prove the SE_MOUSE -> UI cursor -> click
 * chain end-to-end from logs + frames. Inert without the
 * marker; disarms when the load starts (its job is done). */
static bool s_clicktestArmed = false;
static int s_clicktestStep = 0;
static unsigned s_clicktestFrames = 0;
static void IN_ClicktestService(void) {
	static const struct { unsigned at; int x, y; } kSteps[4] = {
		{ 600, 101, 224 },	/* main menu NEW centre */
		{ 1200, 520, 456 },	/* difficulty NEXT centre */
		{ 1800, 520, 456 },	/* character NEXT centre */
		{ 2400, 520, 456 }	/* saber NEXT centre -> BEGIN */
	};
	if (!s_clicktestArmed) return;
	if (s_bottomState == JKIN_BS_LOADING || s_bottomState == JKIN_BS_INGAME) {
		s_clicktestArmed = false;
		HLog("M5B19 CLICKTEST disarmed (load/game state reached, steps fired=%d)", s_clicktestStep);
		return;
	}
	if (s_clicktestStep >= 4) return;
	if (s_bottomState != JKIN_BS_MENU && s_bottomState != JKIN_BS_CREATION) return;
	s_clicktestFrames++;
	if (s_clicktestFrames >= kSteps[s_clicktestStep].at && s_tapStage == 0) {
		HLog("M5B19 CLICKTEST step %d tap (%d,%d)", s_clicktestStep + 1,
			kSteps[s_clicktestStep].x, kSteps[s_clicktestStep].y);
		IN_TapBegin(kSteps[s_clicktestStep].x, kSteps[s_clicktestStep].y, true);
		s_clicktestStep++;
	}
}

/* Release every held/latched emission of the M5B14 scheme —
 * the design §5.1 release-all pass, run on any context exit
 * and from IN_Shutdown / IN_Restart. */
static void IN_ReleaseM5B14State(void) {
	for (int i = 0; i < IN_BTN_COUNT; i++)
		if (s_btnKey[i]) { Sys_QueEvent(0, SE_KEY, s_btnKey[i], qfalse, 0, NULL); s_btnKey[i] = 0; }
	s_moveFwd = s_moveSide = 0.0f;
	s_aimYaw = s_aimPitch = 0.0f; s_aimBoostMs = 0.0f;
	if (s_lHoldFired) Sys_QueEvent(0, SE_KEY, 'c', qfalse, 0, NULL);
	s_lActive = false; s_lHoldFired = false;
	s_selActive = false; s_selLongFired = false;
	if (s_walkLatch) {
		Sys_QueEvent(0, SE_KEY, A_SHIFT, qfalse, 0, NULL);
		s_walkLatch = false;
	}
	if (s_touchBtn) {
		Sys_QueEvent(0, SE_KEY, A_MOUSE1, qfalse, 0, NULL);
		s_touchBtn = false;
	}
	/* M5B15: a context exit abandons any staged tap mid-flight
	 * (the A_MOUSE1 up above covers a landed click). */
	s_tapStage = 0; s_tapReleased = false; s_tapSynthetic = false;
	s_touchActive = false;
	for (int i = 0; i < 4; i++) {
		if (s_dpadMenu[i]) {
			Sys_QueEvent(0, SE_KEY, s_dpadMenuKey[i], qfalse, 0, NULL);
			s_dpadMenu[i] = false;
		}
	}
}

/* =================================================================
 * INTERFACE EXPECTED FROM / OFFERED TO THE BOTTOM-UI LANE
 * (design §4.2/§4.3/§5.1). This seam owns hidTouchRead and all
 * event queueing; the bottom-UI lane owns rendering only.
 *
 * 1) STATE: the lane calls IN_SetBottomState() on every state
 *    change with the JKIN_BS_* values above (its BOOT/MENU/
 *    CREATION/LOADING/INGAME/PAUSED, plus KEYS while its KEYS
 *    surface is up). Touch routing: LOADING and KEYS = this
 *    seam does not consume touch; INGAME = grid; anything else
 *    = menu pointer. Until the lane first calls it, routing
 *    falls back to the engine context test.
 * 2) GRID GEOMETRY: the lane renders the INGAME grid at
 *    EXACTLY the IN_GRID_* coordinates below (bottom screen
 *    320x240) — hit-testing here uses the same numbers.
 * 3) KEYS SURFACE: the lane renders the keyboard and, for
 *    each tap it hit-tests on its own surface, calls
 *    IN_QueueCharEvent(ch) for characters,
 *    IN_QueueKeyEvent(keynum, down) for its function row
 *    (any keycodes.h keynum), and IN_QueueConsoleToggle()
 *    for its '~' key. This seam queues SE_CHAR / SE_KEY /
 *    A_CONSOLE and logs the first fires. The lane may read
 *    touch itself while KEYS is the reported state (this
 *    seam will not touch-read for routing then).
 * =============================================================== */
/* JK M5B15 F3: the bottom module's KEYS-toggle entry point
 * (jk_btm.cpp). The seam calls it on SELECT in non-game
 * states; the bottom module owns the state machine. */
extern "C" void JKBtm_RequestKeysToggle(void);
extern "C" void JKBtm_GameTouch(int px, int py, int touching);	/* M5B61 BOTTOM */

void IN_SetBottomState(int state) {
	if (state == s_bottomState) return;
	s_bottomState = state;
	HLog("M5B19 IN bottom state -> %d (touch routing)", state);
	if (state != JKIN_BS_INGAME && state != JKIN_BS_KEYS)
		IN_ReleaseM5B14State();
}

void IN_QueueCharEvent(int ch) {
	char line[64];
	snprintf(line, sizeof(line), "IN: KEYS char source live -> SE_CHAR %d ('%c')",
		ch, (ch >= 32 && ch < 127) ? ch : '?');
	IN_FirstFire(FF_KEYS_CHAR, line);
	Sys_QueEvent(0, SE_CHAR, ch, 0, 0, NULL);
}

void IN_QueueKeyEvent(int keynum, int down) {
	char line[64];
	snprintf(line, sizeof(line), "IN: KEYS key source live -> key %d", keynum);
	IN_FirstFire(FF_KEYS_KEY, line);
	Sys_QueEvent(0, SE_KEY, keynum, down ? qtrue : qfalse, 0, NULL);
}

void IN_QueueConsoleToggle(void) {
	char line[64];
	snprintf(line, sizeof(line), "IN: KEYS console -> key %d (A_CONSOLE toggleconsole)", (int)A_CONSOLE);
	IN_FirstFire(FF_KEYS_CONSOLE, line);
	Sys_QueEvent(0, SE_KEY, A_CONSOLE, qtrue, 0, NULL);
	Sys_QueEvent(0, SE_KEY, A_CONSOLE, qfalse, 0, NULL);
}

/* In-game selection GRID geometry (design §4.2) — bottom
 * screen pixels, [x0,x1) x [y0,y1) per row band:
 *   weapon row: 11 cells (digits '1'..'0' + '-'), cell w 29
 *   force row:  6 cells ('q', A_F1..A_F4, 'e'),  cell w 53
 *   utility row: 5 cells (WALK, CAM, CENTRE, SAVE, LOAD), w 64 */
#define IN_GRID_WEP_Y0	40
#define IN_GRID_WEP_Y1	88
#define IN_GRID_WEP_W	29
#define IN_GRID_FORCE_Y0	104
#define IN_GRID_FORCE_Y1	152
#define IN_GRID_FORCE_W		53
#define IN_GRID_UTIL_Y0		168
#define IN_GRID_UTIL_Y1		216
#define IN_GRID_UTIL_W		64

static void IN_GridTap(int px, int py) {
	static const int wepKey[11] = { '1','2','3','4','5','6','7','8','9','0','-' };
	if (py >= IN_GRID_WEP_Y0 && py < IN_GRID_WEP_Y1) {
		int idx = px / IN_GRID_WEP_W; if (idx > 10) idx = 10;
		char line[64];
		snprintf(line, sizeof(line), "IN: GRID weapon %c", (char)wepKey[idx]);
		IN_FirstFire(FF_GRID_WEAPON, line);
		Sys_QueEvent(0, SE_KEY, wepKey[idx], qtrue, 0, NULL);
		Sys_QueEvent(0, SE_KEY, wepKey[idx], qfalse, 0, NULL);
		return;
	}
	if (py >= IN_GRID_FORCE_Y0 && py < IN_GRID_FORCE_Y1) {
		int idx = px / IN_GRID_FORCE_W; if (idx > 5) idx = 5;
		if (idx == 0 || idx == 5) {
			int k = (idx == 0) ? 'q' : 'e';
			char line[64];
			snprintf(line, sizeof(line), "IN: GRID forcecycle -> key %d ('%c')", k, (char)k);
			IN_FirstFire(FF_GRID_FORCECYCLE, line);
			Sys_QueEvent(0, SE_KEY, k, qtrue, 0, NULL);
			Sys_QueEvent(0, SE_KEY, k, qfalse, 0, NULL);
		} else {
			int k = A_F1 + (idx - 1);
			char line[64];
			snprintf(line, sizeof(line), "IN: GRID force direct -> key %d (A_F%d)", k, idx);
			IN_FirstFire(FF_GRID_FORCE, line);
			Sys_QueEvent(0, SE_KEY, k, qtrue, 0, NULL);
			Sys_QueEvent(0, SE_KEY, k, qfalse, 0, NULL);
		}
		return;
	}
	if (py >= IN_GRID_UTIL_Y0 && py < IN_GRID_UTIL_Y1) {
		int idx = px / IN_GRID_UTIL_W; if (idx > 4) idx = 4;
		switch (idx) {
		case 0:	/* WALK latch (A_SHIFT = +speed) */
			IN_FirstFire(FF_GRID_WALK, "IN: GRID WALK latch -> key A_SHIFT (+speed)");
			s_walkLatch = !s_walkLatch;
			Sys_QueEvent(0, SE_KEY, A_SHIFT, s_walkLatch ? qtrue : qfalse, 0, NULL);
			HLog("IN: GRID WALK %s", s_walkLatch ? "latched on" : "latched off");
			break;
		case 1:
			IN_FirstFire(FF_GRID_CAM, "IN: GRID CAM -> cmd \"cg_thirdperson !\"");
			IN_FireCommand("cg_thirdperson !", "GRID CAM");
			break;
		case 2:
			IN_FirstFire(FF_GRID_CENTRE, "IN: GRID CENTRE -> cmd \"centerview\"");
			IN_FireCommand("centerview", "GRID CENTRE");
			break;
		case 3:
			IN_FirstFire(FF_GRID_SAVE, "IN: GRID SAVE -> cmd \"uimenu ingamesavemenu\"");
			IN_FireCommand("uimenu ingamesavemenu", "GRID SAVE");
			break;
		default:
			IN_FirstFire(FF_GRID_LOAD, "IN: GRID LOAD -> cmd \"uimenu ingameloadmenu\"");
			IN_FireCommand("uimenu ingameloadmenu", "GRID LOAD");
			break;
		}
		return;
	}
}

/* Upstream these live in sdl_input.cpp; cl_input.cpp reads
 * in_joystick->integer when building usercmds. No joystick exists
 * on target — the cvar exists and stays 0. */
cvar_t *in_joystick = NULL;

void IN_Init(void *windowData) {
	(void)windowData;
	in_joystick = Cvar_Get("in_joystick", "0", CVAR_ARCHIVE);
	/* JK M5B14 G13: named sensitivity cvars (design §3.6). */
	in_padMenuScale = Cvar_Get("in_padMenuScale", "0.125", CVAR_ARCHIVE);
	in_stickLookScale = Cvar_Get("in_stickLookScale", "0.125", CVAR_ARCHIVE);
	in_stickLookDz = Cvar_Get("in_stickLookDz", "24", CVAR_ARCHIVE);
	in_stickLookCurve = Cvar_Get("in_stickLookCurve", "1", CVAR_ARCHIVE);
	in_stickTurnRate = Cvar_Get("in_stickTurnRate", "180", CVAR_ARCHIVE);
	/* M5B61 AIM / MOVE (not archived, so a later build's tuning reaches
	 * him; the game's own Mouse Sensitivity slider is his setting) */
	in_aimRate = Cvar_Get("in_aimRate", "200", 0);
	in_aimDz = Cvar_Get("in_aimDz", "14", 0);
	in_aimCurve = Cvar_Get("in_aimCurve", "1.6", 0);
	in_aimPitch = Cvar_Get("in_aimPitch", "0.7", 0);
	in_aimBoost = Cvar_Get("in_aimBoost", "0.75", 0);
	in_moveDz = Cvar_Get("in_moveDz", "20", 0);
	in_jkTestSticks = Cvar_Get("in_jkTestSticks", "", 0);
	HLog("M5B19 IN sensitivity: in_padMenuScale=%s in_stickLookScale=%s in_stickLookDz=%s in_stickLookCurve=%s (IN_TAP_MS=%d IN_LONG_MS=%d)",
		in_padMenuScale->string, in_stickLookScale->string,
		in_stickLookDz->string, in_stickLookCurve->string,
		IN_TAP_MS, IN_LONG_MS);
	/* JK M5B13 G1/G2: ZL/ZR and the C-stick ride IRRST,
	 * which nothing initialised before this build. Attempt
	 * it here, log the outcome either way, and carry on
	 * regardless — a failed init darkens G1/G2 only, the
	 * M4-1 surface is untouched. irrstExit is owed only if
	 * this init is the one that succeeded. */
	const Result rc = irrstInit();
	s_irrstLive = (rc == 0);
	HLog("M5B19 IN irrstInit rc=0x%08lx (%s) - ZL/ZR + C-stick %s",
		(unsigned long)rc, s_irrstLive ? "ok" : "failed",
		s_irrstLive ? "live (G1/G2)" : "dark this run");
	HLog("IN_Init: HID input live M5B19 scheme (G1-G13 + F3 SELECT=KEYS toggle + F4 anchored touch taps)");
	/* M5B15 F4 proof driver arm check (marker file, the etc=
	 * A/B pattern): presence only, read once at init. */
	{
		FILE *mf = fopen("sdmc:/jka/jk-clicktest", "rb");
		if (mf) {
			fclose(mf);
			s_clicktestArmed = true;
			HLog("M5B19 CLICKTEST armed (marker sdmc:/jka/jk-clicktest present)");
		}
	}
}

/* Declared in sys_public.h; upstream implementation is in
 * sdl_input.cpp (charset conversion for console paste). Target
 * charset is the engine's latin-1-ish expected set: pass through
 * codepoints < 256, '?' otherwise. */
uint8_t ConvertUTF32ToExpectedCharset(uint32_t utf32) {
	return utf32 < 256 ? (uint8_t)utf32 : (uint8_t)'?';
}

void IN_Shutdown(void) {
	IN_ReleasePadKeys();
	IN_ReleaseM5B14State();
	if (s_irrstLive) {
		irrstExit();
		s_irrstLive = false;
	}
	HLog("IN_Shutdown");
}

void IN_Frame(void) {
	hidScanInput();
	u32 held = hidKeysHeld();
	u32 down = held & ~s_prevHeld;
	u32 up = s_prevHeld & ~held;
	if (held != s_prevHeld) HLog("IN held change: 0x%08x -> 0x%08x", (unsigned)s_prevHeld, (unsigned)held);
	s_prevHeld = held;

	const unsigned long nowMs = (unsigned long)osGetTime();
	const bool bInGame = (M4_CLSState() == CA_ACTIVE) && (M4_KeyCatchers() == 0);

	/* Context exit: the design §5.1 release-all pass — no
	 * M5B14 emission (pad keys below, L hold, SELECT pending,
	 * touch button, WALK latch) survives leaving in-game. */
	static bool s_wasInGame = false;
	if (s_wasInGame && !bInGame) IN_ReleaseM5B14State();
	s_wasInGame = bInGame;

	/* JK M5B14 G11: START -> A_ESCAPE (design §3.4). The M4-1
	 * harness hard-exit (and its armed-after-first-release
	 * guard) is removed; app exit is HOME, platform-handled. */
	if (down & KEY_START) {
		IN_FirstFire(FF_START, "IN: START down -> key A_ESCAPE (G11, no host exit)");
		Sys_QueEvent(0, SE_KEY, A_ESCAPE, qtrue, 0, NULL);
	}
	if (up & KEY_START) {
		Sys_QueEvent(0, SE_KEY, A_ESCAPE, qfalse, 0, NULL);
	}
	/* JK M5B61 LAYOUT: one table, two meanings. In game each button sends
	 * the key the game's own default binds give that action; in menus the
	 * keys the menus understand (A accept, B back, ZR click). The key a
	 * press started with is the one its release sends, so a menu opening
	 * mid-press never leaves a key held. Change a button here and nowhere
	 * else (the in-game key is the bind it uses: SPACE +moveup, ENTER
	 * +use, ']' weapnext, 'l' saberAttackCycle, MOUSE1 +attack, 'c'
	 * +movedown, 'f' +useforce, MOUSE2 +altattack, TAB datapad). */
	for (int i = 0; i < IN_BTN_COUNT; i++) {
		const InBtn &bt = s_btn[i];
		if ((down & bt.hid) && (bInGame || bt.menuKey)) {
			if (s_btnKey[i]) Sys_QueEvent(0, SE_KEY, s_btnKey[i], qfalse, 0, NULL);
			s_btnKey[i] = bInGame ? bt.gameKey : bt.menuKey;
			HLog("IN: %s down -> key %d (%s)", bt.name, s_btnKey[i], bInGame ? bt.gameWhat : "menu");
			Sys_QueEvent(0, SE_KEY, s_btnKey[i], qtrue, 0, NULL);
		}
		if ((up & bt.hid) && s_btnKey[i]) {
			Sys_QueEvent(0, SE_KEY, s_btnKey[i], qfalse, 0, NULL);
			s_btnKey[i] = 0;
		}
	}

	/* D-pad (design §3.2): MENU = A_CURSOR_* exactly as
	 * M5B13 (tracked per direction, released on context
	 * exit); IN-GAME = the selection cross — impulse
	 * down+up of the cycle binds' own keynums on the
	 * down-edge only. */
	for (int i = 0; i < 4; i++) {
		const bool h = (held & s_dpadHid[i]) != 0;
		if (bInGame) {
			if (s_dpadMenu[i]) {
				Sys_QueEvent(0, SE_KEY, s_dpadMenuKey[i], qfalse, 0, NULL);
				s_dpadMenu[i] = false;
			}
			if (h && (down & s_dpadHid[i])) {
				char line[64];
				snprintf(line, sizeof(line), "IN: DPAD cross -> key %d ('%c')",
					s_dpadCrossKey[i], (char)s_dpadCrossKey[i]);
				IN_FirstFire(s_dpadCrossFF[i], line);
				Sys_QueEvent(0, SE_KEY, s_dpadCrossKey[i], qtrue, 0, NULL);
				Sys_QueEvent(0, SE_KEY, s_dpadCrossKey[i], qfalse, 0, NULL);
			}
		} else if (h != s_dpadMenu[i]) {
			s_dpadMenu[i] = h;
			if (h) HLog("IN: DPAD down -> key %d", s_dpadMenuKey[i]);
			Sys_QueEvent(0, SE_KEY, s_dpadMenuKey[i], h ? qtrue : qfalse, 0, NULL);
		}
	}

	/* M5B61 LAYOUT: R, L and SELECT are in the table above now (attack,
	 * crouch at once, datapad); quicksave and quickload are on the bottom
	 * screen. */
	if (bInGame) {
		s_selActive = false; s_selLongFired = false;
	} else {
		s_selActive = false; s_selLongFired = false;
		/* JK M5B15 F3: in non-game states SELECT toggles the
		 * bottom UI's KEYS surface (JKBtm_RequestKeysToggle —
		 * declared below IN_SetBottomState's interface block).
		 * This replaces the pill's touch hitbox: the pill is
		 * now a pure indicator, and no bottom-screen tap in a
		 * menu state is ever taken from the game's pointer. */
		if (down & KEY_SELECT) {
			IN_FirstFire(FF_SELECT_KEYS, "M5B19 IN: SELECT down -> KEYS surface toggle (F3, pill is indicator-only)");
			JKBtm_RequestKeysToggle();
		}
	}

	/* JK M5B13 G2: C-stick -> relative mouse motion (the
	 * look stick), same deadzone/scale shape as the circle
	 * pad's mouse. Live in every context; in menus its
	 * deltas add to the pad mouse's, in game it is the
	 * only look source the pad doesn't have to be. */
	if (s_irrstLive) {
		circlePosition cs;
		hidCstickRead(&cs);
		IN_TestStick(&cs, 2);
		/* G13: deadzone/scale/curve are the named cvars.
		 * Curve 0 reproduces M5B13 exactly (v * scale,
		 * scale default 0.125 == /8). Curve 1 (default,
		 * design §3.6): signed-square over the post-
		 * deadzone travel, normalised so full deflection
		 * at default scale is a 36-unit step. */
		const int cdz = in_stickLookDz ? in_stickLookDz->integer : IN_PAD_MENU_DZ;
		const float csc = in_stickLookScale ? in_stickLookScale->value : 0.125f;
		const int curve = in_stickLookCurve ? in_stickLookCurve->integer : 1;
		int cdx = 0, cdy = 0;
		const int raw[2] = { cs.dx, cs.dy };
		/* M5B60 STICKTURN (in game, curve 1): rate x time since the last
		 * read, fractions carried to the next frame so slow aim is not
		 * lost to rounding. The gap is capped at 100 ms so a long frame
		 * cannot fling the view. */
		static unsigned long s_stickLastMs = 0;
		static float s_stickAcc[2] = { 0.0f, 0.0f };
		const unsigned long stickGap = s_stickLastMs ? (nowMs - s_stickLastMs) : 0;
		s_stickLastMs = nowMs;
		const bool timeBased = false;	/* M5B61 AIM: in game the stick aims below, not here */
		if (bInGame) {
			IN_AimFrame(cs.dx, cs.dy, stickGap);
		} else {
			s_aimYaw = s_aimPitch = 0.0f; s_aimBoostMs = 0.0f;
		}
		int out[2] = { 0, 0 };
		for (int a = 0; a < 2; a++) {
			const int v = raw[a];
			const int av = v < 0 ? -v : v;
			if (av <= cdz) { s_stickAcc[a] = 0.0f; continue; }
			if (timeBased) {
				float t = (float)(av - cdz) / (float)(IN_CSTICK_FULL - cdz);
				if (t > 1.0f) t = 1.0f;
				/* mouse units a second: deg/s / (m_yaw 0.022 x sensitivity 5) */
				const float rate = (in_stickTurnRate ? in_stickTurnRate->value : 180.0f) / (0.022f * 5.0f);
				const float gap = (float)(stickGap > 100 ? 100 : stickGap) * 0.001f;
				float step = t * t * rate * (csc / 0.125f) * gap;
				s_stickAcc[a] += (v < 0) ? -step : step;
				const int whole = (int)s_stickAcc[a];
				s_stickAcc[a] -= (float)whole;
				out[a] = whole;
				continue;
			}
			if (curve == 0) {
				out[a] = (int)(v * csc);
			} else {
				float t = (float)(av - cdz) / (float)(160 - cdz);
				if (t > 1.0f) t = 1.0f;
				float mag = t * t * 36.0f * (csc / 0.125f);
				out[a] = (int)(v < 0 ? -mag : mag);
			}
		}
		cdx = out[0]; cdy = -out[1];
		if (!bInGame && (cdx || cdy)) IN_MouseDelta(cdx, cdy, true);
	}

	/* Circle pad: its job splits by context (M5B13 G3).
	 * In-game (CA_ACTIVE and no key catcher — the cl_probe
	 * accessors keep client.h out of this TU) it is
	 * MOVEMENT: threshold key emulation of +forward/+back
	 * (the cursor keys) and +moveleft/+moveright ('a'/'d',
	 * the strafe binds). Everywhere else it is the mouse,
	 * byte-for-byte the M4-1 behaviour. Leaving the game
	 * context releases any emulated key still held. */
	circlePosition cp;
	hidCircleRead(&cp);
	IN_TestStick(&cp, 0);
	if (bInGame) {
		/* M5B61 MOVE: analog. The push goes straight into the move command
		 * (cl_input.cpp takes it with IN_JkPadTake), so a light push walks
		 * slowly in any direction and a full push runs. The game reads the
		 * command's numbers, not the keys, for saber moves, rolls, wall
		 * runs, ladders and vehicles, so those see the same signs as
		 * before. Round deadzone; the pad's rim (~150) is a full push. */
		IN_ReleasePadKeys();
		float fx = (float)cp.dx, fy = (float)cp.dy;
		const float r = sqrtf(fx * fx + fy * fy);
		const float dz = in_moveDz ? in_moveDz->value : 20.0f;
		const float full = 140.0f;
		if (r <= dz) { s_moveFwd = s_moveSide = 0.0f; }
		else {
			float t = (r - dz) / (full - dz);
			if (t > 1.0f) t = 1.0f;
			s_moveFwd = fy / r * t;
			s_moveSide = fx / r * t;
		}
	} else {
		s_moveFwd = s_moveSide = 0.0f;
		IN_ReleasePadKeys();
		/* Circle pad -> relative mouse motion. G13: the
		 * scale is in_padMenuScale (default 0.125 ==
		 * M5B13's /8); deadzone is IN_PAD_MENU_DZ. */
		const float psc = in_padMenuScale ? in_padMenuScale->value : 0.125f;
		int dx = 0, dy = 0;
		if (cp.dx > IN_PAD_MENU_DZ || cp.dx < -IN_PAD_MENU_DZ) dx = (int)(cp.dx * psc);
		if (cp.dy > IN_PAD_MENU_DZ || cp.dy < -IN_PAD_MENU_DZ) dy = (int)(-cp.dy * psc);
		if (dx || dy) IN_MouseDelta(dx, dy, true);
	}

	/* Touch (design §4, G10): one consumer per state.
	 * KEYS / LOADING (as reported by the bottom-UI lane):
	 * this seam does not consume touch — the KEYS lane
	 * hit-tests its own surface and calls the IN_Queue*
	 * entry points. IN-GAME: the selection GRID (tap =
	 * discrete cell, no repeat while held). Otherwise:
	 * the menu pointer — M5B15: a touch-down runs the
	 * staged anchored tap (slam -> exact delta -> click);
	 * motion after the click lands drags; release lifts
	 * the button (see IN_TapBegin / the header note). */
	IN_ClicktestService();
	{
		touchPosition tp;
		hidTouchRead(&tp);
		const bool touching = (held & KEY_TOUCH) != 0;
		const bool keysOrLoading = (s_bottomState == JKIN_BS_KEYS) ||
			(s_bottomState == JKIN_BS_LOADING);
		if (keysOrLoading) {
			if (s_touchBtn) {
				Sys_QueEvent(0, SE_KEY, A_MOUSE1, qfalse, 0, NULL);
				s_touchBtn = false;
			}
			s_touchActive = touching;
		} else if (bInGame && s_bottomState != JKIN_BS_MENU &&
				s_bottomState != JKIN_BS_CREATION && s_bottomState != JKIN_BS_PAUSED) {
			JKBtm_GameTouch(tp.px, tp.py, touching ? 1 : 0);	/* M5B61 BOTTOM: the panel hit-tests its own cells */
			s_touchActive = touching;
		} else {
			/* JK M5B15 F3/F4: the menu pointer owns EVERY tap
			 * in these states — the KEYS pill has no touch
			 * hitbox here any more (F3; SELECT toggles KEYS).
			 * A touch-down begins the staged anchored tap
			 * (F4): slam, target delta, click down, up on
			 * release — see IN_TapBegin. Drag after the
			 * click has landed is relative, as before. */
			if (touching && !s_touchActive && s_tapStage == 0) {
				IN_FirstFire(FF_TOUCH_PTR, "M5B19 IN: TOUCH pointer down -> staged anchored tap");
				IN_TapBegin(tp.px * IN_TOUCH_SCALE, tp.py * IN_TOUCH_SCALE, false);
			} else if (touching && s_touchActive && s_tapStage == 4) {
				IN_MouseDelta((tp.px - s_touchLastX) * IN_TOUCH_SCALE,
					(tp.py - s_touchLastY) * IN_TOUCH_SCALE, true);
			}
			if (!touching && s_tapStage != 0 && !s_tapSynthetic)
				s_tapReleased = true;
			IN_TapService();
			s_touchActive = touching;
		}
		s_touchLastX = tp.px; s_touchLastY = tp.py;
	}
}

void IN_Activate(qboolean active) { (void)active; }
void IN_Restart(void) { HLog("IN_Restart: HID state reset"); s_prevHeld = 0; IN_ReleasePadKeys(); IN_ReleaseM5B14State(); }
