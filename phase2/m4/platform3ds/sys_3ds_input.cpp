/* M4 platform3ds — input seam (scope M4): libctru HID -> Sys_QueEvent,
 * replacing shared/sdl/sdl_input.cpp. M4-1 depth (scope §3): D-pad ->
 * cursor keys, A -> Enter, B -> Escape — enough to move a menu
 * highlight and activate/back out; START -> host exit request (the
 * harness convention). Circle pad -> SE_MOUSE deltas (menu mouse +
 * in-game look share the queue); touch -> logged stub in M4-1
 * (full touch-as-mouse is M4-2 scope).
 *
 * JKA SP keynums are the fakeAscii_t values from client/keycodes.h
 * (A_CURSOR_UP, A_ENTER, ...), the same values sdl_input.cpp queues.
 * Events go through Sys_QueEvent so Com_EventLoop / cl_keys are
 * untouched. IN_Frame is called by Com_Frame every iteration. */
#include <3ds.h>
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
};
static u32 s_prevHeld = 0;
static bool s_touchLogged = false;

/* Upstream these live in sdl_input.cpp; cl_input.cpp reads
 * in_joystick->integer when building usercmds. No joystick exists
 * on target — the cvar exists and stays 0. */
cvar_t *in_joystick = NULL;

void IN_Init(void *windowData) {
	(void)windowData;
	in_joystick = Cvar_Get("in_joystick", "0", CVAR_ARCHIVE);
	HLog("IN_Init: HID input live (dpad=cursor, A=enter, B=esc, START=exit; touch stubbed M4-1)");
}

/* Declared in sys_public.h; upstream implementation is in
 * sdl_input.cpp (charset conversion for console paste). Target
 * charset is the engine's latin-1-ish expected set: pass through
 * codepoints < 256, '?' otherwise. */
uint8_t ConvertUTF32ToExpectedCharset(uint32_t utf32) {
	return utf32 < 256 ? (uint8_t)utf32 : (uint8_t)'?';
}

void IN_Shutdown(void) {
	HLog("IN_Shutdown");
}

void IN_Frame(void) {
	hidScanInput();
	u32 held = hidKeysHeld();
	u32 down = held & ~s_prevHeld;
	u32 up = s_prevHeld & ~held;
	if (held != s_prevHeld) HLog("IN held change: 0x%08x -> 0x%08x", (unsigned)s_prevHeld, (unsigned)held);
	s_prevHeld = held;

	/* START-to-exit is armed only after START has been seen RELEASED
	 * at least once: Azahar's HID state at boot reported START held
	 * with no key ever sent (run 1 exited at frame 1). A held-from-
	 * boot bit is not a press. */
	static bool s_startArmed = false;
	if (!(held & KEY_START)) s_startArmed = true;
	if ((down & KEY_START) && s_startArmed) {
		HLog("IN: START pressed -> exit requested");
		g_m4ExitRequested = true;
	}
	for (size_t i = 0; i < sizeof(kMap) / sizeof(kMap[0]); i++) {
		if (down & kMap[i].hid) {
			HLog("IN: %s down -> key %d", kMap[i].name, kMap[i].key);
			Sys_QueEvent(0, SE_KEY, kMap[i].key, qtrue, 0, NULL);
		}
		if (up & kMap[i].hid) {
			Sys_QueEvent(0, SE_KEY, kMap[i].key, qfalse, 0, NULL);
		}
	}

	/* Circle pad -> relative mouse motion (deadzone 24/156). */
	circlePosition cp;
	hidCircleRead(&cp);
	const int dz = 24;
	int dx = 0, dy = 0;
	if (cp.dx > dz || cp.dx < -dz) dx = cp.dx / 8;
	if (cp.dy > dz || cp.dy < -dz) dy = -cp.dy / 8;
	if (dx || dy) Sys_QueEvent(0, SE_MOUSE, dx, dy, 0, NULL);

	/* Touch: M4-1 logged stub (tap-to-click lands in M4-2). */
	if (held & KEY_TOUCH) {
		if (!s_touchLogged) {
			s_touchLogged = true;
			HLog("STUB IN touch: held (touch-as-mouse is M4-2 scope)");
		}
	} else {
		s_touchLogged = false;
	}
}

void IN_Activate(qboolean active) { (void)active; }
void IN_Restart(void) { HLog("IN_Restart: HID state reset"); s_prevHeld = 0; }
