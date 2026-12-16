# M5B38: the M5B37 hardware crash, memory relief, load timers

## What M5B37 did on hardware (Dec 15 run)
- Boot and menus fine. Level load started 11:23:32.
- Sound registration spilled ~4.8 MB of TAG_SND_RAWDATA into the hunk (M5B36 SPILL).
  The hunk never ran out (largest 2.3 MB at the end of the world parse).
- libc itself ran dry from 11:26:52: every PNG decode after that failed with
  libpng's "Out of memory" (libpng allocated straight from libc), so textures
  went missing.
- A JPEG then failed mid-decode. OpenJK's R_JPGErrorExit printed and RETURNED
  after jpeg_destroy(), so libjpeg kept running on a destroyed object: ~20,000
  "Bogus ..." / "Unsupported marker" lines, then a data abort.
- Crash dump: ARM11 data abort, pc=0x0038b874 read_markers (jdmarker.c),
  lr=0x0033a09c R_JPGErrorExit, r3=cinfo->marker=garbage, FAR=0x8ae4a27a.
- Load timers never printed (no MAP REACHED, no Z_Malloc death dump).
- One unlogged stretch stands out: 35 s between the end of R_Init
  ("Dynamic Glow") and the first menu parse line, in M5B34/35/37 alike.

## Changes
1. JPEGFIX (m4/rd-common/tr_image_jpg.cpp, now vendored, was a symlink):
   per-decode jmp_buf; error_exit longjmps back, the decode frees its file
   buffer and output and returns no image (the shader gets the default
   texture). Warnings: one line per image, 2 lines max, and more than 256
   warnings abandon the file. Screenshot compression keeps its own handler
   (ERR_DROP).
2. PNGMEM (tr_image_png.cpp): png_create_read_struct_2 with zone allocators
   (TAG_TEMP_PNG: PNG arena first, libc fallback).
3. MAPGLACLAIM (z_memman_pc.cpp): the per-map GLA slot is carved
   claim-sized (rounded to 256 KiB) instead of 11 MiB; a larger later claim
   re-carves while the slot is free. For yavin1 this leaves ~9 MB of linear
   heap free, enough for the 12 MiB music arena to land (M5B35 died on a
   1.97 MB TAG_SND_DYNAMICMUSIC claim with music uncarved).
4. LOADSTEP (cl_main.cpp, harness_log.cpp, jk_loadprof.h): renderer init,
   S_Init, S_BeginRegistration, CL_InitUI and CL_InitCGame each timed and
   logged ("M5B38 LOADSTEP <step> ms=<n> sinceload=<n>"). LOADPROF is also
   printed after cgame init and on a Sys_Error exit.

## Not verified here
No hardware in the cloud. Whether libc still runs out later in the load
(the root cause is total memory: GLM 9 MB, GLA 14 MB, sounds 10+ MB) is the
next run's question; the JPEG path can no longer crash on it.
