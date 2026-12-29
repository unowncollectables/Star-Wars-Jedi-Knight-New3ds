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

## Review pass (Dec 21, 54.0.1) — Nathan asked for a bug check before testing
- Sound cap: a looping sound queued this frame was not counted as in use
  (could be freed before S_AddLoopSounds made it a channel); level-load-end
  cleanup freed without any in-use check, and with a negative pool it now
  runs every level. Fixed: SND_SfxInUse (channels + queued loops) guards both,
  and S_AddLoopSounds skips a sound with no data.
- Memory fallback: linear allocator and zone are not thread safe. Fallback is
  now client-thread only; fallback blocks deleted on another thread go to a
  locked hand-back list freed by the client thread.
- Exit logging: JK_LastWords used HLog (blocking mutex) and mallinfo (malloc
  lock) - could deadlock if the dying thread held either. Now HLogLastWords
  (try_lock, gives up after ~100 ms), no mallinfo.
- NOPRESENT: a wrap inside the bottom UI hook rebound the TOP target (pre-
  existing) and now also lost the bottom transfer; flush now rebinds the bound
  target and restores both "used" marks. DrawOn resets the viewport: geometry
  placement moved before the state-change test so a mid-submit flush forces a
  full re-emit; flush restores the emitted viewport for chunked draws.
- NDEBUG: only asserts and PLATFORM_STRING change; saves unaffected.
- Emulator: forced-wrap build ran 3 min with mid-frame flushes; test builds
  forcing every 5th C++ allocation through the zone, then linear, ran
  109 allocations each with no errors; final build boots and loads ctf1.
