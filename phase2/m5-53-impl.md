# M5B53 (58.0.0) implementation record

Base: M5B52 (57.0.0). Source: Nate's M5B52 hardware run and two videos,
Dec 21 (~8.5 min in yavin1 at ~10 fps, no crash).

## CLEARORDER (gl_core.c): pale humps over the world
citro3d's clear is a GX memory fill on the GX queue; the frame's draws
stay in the command list until FrameEnd, so every clear in a frame ran
before every draw. yavin1 draws a sky-portal scene (distant mountains)
first, then clears depth for the real view; that clear was lost and the
world depth-tested against the portal's mountains, which then showed as
pale humps over trees and ground. A clear after draws now calls
C3D_FrameSplit first. The GX queue holds 32 entries a frame: at 24 added
by the layer, the clear runs the queue instead (NOPRESENT ringFlush).
Emulator test build (13 depth clears after every draw, JKA_TEST_MIDCLEAR):
splits and queue-guard flushes fired, frames kept presenting.

## QUIETDIAG (common.cpp)
Lines starting "M<digit>" skip CL_ConsolePrint: SD log only. M5B52 showed
"M5B14 SKINFRAME ..." as notify text over the game.

## PARKEXIT (main.cpp)
After aptMainLoop() false, the main thread logs once; if the client is
still inside its loop 2 s later (stuck in a GPU wait the system no longer
serves after a HOME close) it logs and calls svcExitProcess. M5B52 logged
the request every 10 ms for 43 s.

## B-CROUCH (sys_3ds_input.cpp) and BINDS log
In game B held = 'c' (+movedown); menus keep B = ESCAPE (emulator: B in a
menu logged key 27). Boot logs each button's bind from the player's config.

## Open
Player Twi'lek looks flat yellow in the videos: face/hips textures loaded
at creation; likely the skin tint chosen, not confirmed.
