# M5B49 (54.0.0) — from Nate's M5B48 hardware log (Dec 21)

M5B48 reached yavin1b (BSPSPLIT, SNDFLUSH, BSPDROP all worked), played ~12 s
in state 7 at ~4 fps, then went to the HOME menu: no Luma dump, no Sys_Error,
log tail lost in the 2 s buffer. Nate also reports cutscene models flashing,
"only faces sometimes".

## Findings
- Main memory ran dry in play: from yavin1b entry every libc miss spilled into
  the hunk (M5B36 SPILL serves down to 32 KB, hunk largest 3 MB). Sound data
  was 19 MB of it (TAG_SND_RAWDATA rides libc; SNDSLOT never carves).
- C++ new (Ghoul2/ICARUS containers) does not go through the zone recovery
  chain: a failed new throws bad_alloc -> terminate -> abort -> _exit -> HOME.
  724 engine assert() checks were also live (no NDEBUG); a failed one exits
  the same silent way.
- Flashing: ringFlush() did C3D_FrameEnd + FrameBegin(SYNCDRAW). citro3d's
  FrameEnd transfers every target marked used to its screen and swaps, so each
  mid-frame ring wrap (m5b48: ~1.4 a frame, more in cutscenes) displayed the
  half-drawn frame (world, no late models). SYNCDRAW also waited a VBlank.

## Changes
- gl_core.c NOPRESENT: clear target->used before the flush FrameEnd (pure GPU
  submit, no transfer/swap); FrameBegin(0) still fences via the queue wait.
  Index ring 65536 -> 196608 (+256 KB linear). Test-only overrides
  JKA_TEST_IBUF_INDICES / JKA_TEST_VBUF_VERTS.
- snd_dma.cpp SNDCAP: s_soundpoolmegs forced to -10 on 3DS (engine LRU cap,
  never evicts a playing sound, reloads on demand).
- jk_lastwords.cpp: global new/delete with zone (soft) then linear fallback,
  marker word before fallback blocks; SIGABRT/terminate/atexit write a final
  "M5B49 EXIT" line and flush; "M5B49 MEM" census every 10 s.
- Makefile: -DNDEBUG.

## Verified here
- Builds clean; emulator boot, ctf1 BSPSPLIT load, exit line written.
- Test build with 48-vert/600-index rings on a test map: flushes fire
  mid-frame, frames continue, no hang.
- Not verifiable here (no SP data): yavin1b play, cutscene look.
