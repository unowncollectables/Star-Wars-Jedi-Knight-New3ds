# M5B52 (57.0.0) implementation record

Base: M5B51 (56.0.0). Source: Nate's M5B51 hardware run, Dec 21 (m5b51.log,
crash_dump_00000052.dmp).

## Crash: GPU command list full (CMDBUF)
- Dump: ARM11 prefetch abort, IFSR 2 (debug event), PC 0x3638fc = svcBreak,
  LR 0x35ac6c = GPUCMD_Add (libctru gpu.c:54) panic when the command buffer
  has no room. Stack: jkaSubmitDrawIndexedTimed <- jkaGLDrawElements <-
  RB_StageIteratorGeneric <- RB_EndSurface <- RB_RenderDrawSurfList.
- Log: the yavin1 in-engine cutscene ran ~20,000 submits per 80-100 frames
  (~250 a frame); citro3d's default list is 256 KB for the whole frame.
- Fix (gl_core.c): list is 512 KB (JKA_CMDBUF_BYTES), and jkaSubmitInternal
  submits it early through the M5B49 NOPRESENT ringFlush when fewer than
  8192 words (32 KB) are left. Present logs each new 10% step of peak use
  from 40% ("M5B52 CMDBUF peak").
- Emulator test build (list forced to 33 KB): 437 early submits in 110 s
  through boot, menu and ctf1 load; frames kept presenting, bottom panel
  drew correctly.

## Settings lowered at boot (LOWSPEC, Nate's call Dec 21)
Command-line +set in client_boot.cpp, confirmed after Com_Init by the
"M5B52 LOWSPEC" log line: r_subdivisions 12 (was 4), r_detailtextures 0,
r_dynamiclight 0, r_surfaceSprites 0, r_flares 0, cg_marks 0. Music,
picmip 1 and model detail unchanged. Any of them can be turned back on.

## Cutscene "missing layer" (SCENECENSUS)
No texture, shader or skin failure lines in m5b51.log. tr_shade.cpp now
logs every 200 3D frames: batches, sky, sky-portal skips, model batches,
passes, multitexture, blended, alpha-tested, sprite stages, glow stages,
default shaders, default images, fog. A photo plus this line identifies
the layer.
