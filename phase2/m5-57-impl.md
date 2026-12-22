# M5B57 (62.0.0) implementation record

Branch claude/project-thread-4pqpfq. Built on M5B56 (61.0.0), which is
M5B55 plus STATICLEAN. QUIETVIDEO from M5B56 is taken back out.

## Changes
- **DENSEFETCH** (gl-layer/src/gl_draw.c): the renderer's batches use every
  vertex between their lowest and highest index, so they are copied into GPU
  memory in order with shifted u16 indices, without the per-draw remap table.
  The lowest and highest index come from one pass. Sparse index arrays keep the
  remap path; an index past INT_MAX takes the generic path.
- **BYTECOLOR** (gl-layer): vertex colours go to the GPU as 4 bytes; a vertex is
  32 bytes (was 44). The vertex shader scales colours by 1/255, nudged up by
  1e-4 so each byte converts back to itself. Float colours are clamped to
  [0,1] and rounded. The vertex ring needs 0.8 MB less GPU (linear) memory.
- **CINLOG** (client/cl_cin.cpp, now vendored; client/cl_main.cpp): the SD log
  records each video the game asks for and whether the file exists, each open
  with its size, each stop with frames shown and time, and each in-engine
  cutscene skip (the Use button: A on the 3DS, Enter on PC). The red "failed
  to open" line shows on screen again, as on PC.
- **Timers, log only**: CGSPLIT (cgame frame by part; cgame/cg_view.cpp
  vendored), GAMESPLIT (game frame by entity class; game/g_main.cpp vendored),
  and GL-layer fetch/emit/draw ms plus the frame-begin wait on the RE line.

## Emulator results (Azahar, Nathan's game files; emulator times, not console)
- yavin1b start view: wall 57.5 (M5B56) -> 54.4 ms a frame; vertex copy
  12.6 -> 9.9 ms. Static scenery differs from M5B56 by at most 1/255 in some
  pixels (rounding of the colour conversion).
- yavin1 -> yavin1b level change: passes; in yavin1b, wall 67.1 (M5B55) ->
  62.1 ms at the same view; linear free ~10.0 MB, lowest 5.5 MB during the
  yavin1b load; 0 allocation failures.
- Main menu: same picture apart from its animated parts.
- Busier scene (test only: devmap yavin1b, god, 5 spawned enemies): 62 ms a
  frame; game logic 6.4 ms, of which enemy and creature AI 3.4 ms for 11
  characters.
- Emulator split at the yavin1b start: cgame 9.7 ms (scene drawing incl. the
  renderer front end 4.3, entities 1.8, effects 1.2), server and game 4.0.

## Not done, and why
- GPU-side cost (the console's biggest wait in M5B52: ~67 ms GPU time for ~574
  draws) can't be measured in the emulator. M5B55 cut draws ~3x; the m5b55
  log decides the next GPU step. Mipmaps would help texture reads but need
  about 6 MB more GPU memory than yavin1b's load leaves.
- Enemy AI was not changed: it is the game's own behaviour.
- Sound mixing only runs on the console (no DSP in the emulator).
