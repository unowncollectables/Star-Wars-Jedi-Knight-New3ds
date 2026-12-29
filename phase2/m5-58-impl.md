# M5B58 (63.0.0) implementation record

Branch claude/project-thread-4pqpfq. Built on M5B57 (62.0.0). This is the one
finished build after M5B54 (M5B55, M5B56 and M5B57 were never run on the
console): it carries every change from M5B55 to M5B58.

## Changes in M5B58
- **QUICKEXISTS** (qcommon/files.cpp, ui/ui_main.cpp): the character-creation
  scan at boot checked hundreds of icon files by opening each one "unique",
  which reopens the whole pk3 on the SD card each time (UI_playermodels took
  40.5 s in Nathan's M5B52 console log). The icon check now looks the name up
  in the pk3 hash tables in search order, then in loose folders, the same way
  the normal file open finds a file, without opening it. PlayerChoice.txt is
  read through the shared pk3 handle. A test-only cvar (jk_iconcheckverify 1)
  runs the old check beside the new one and logs any difference.
- **PMSPLIT / SPECIES** (log only): the scan's time by part, and the number of
  species and skin parts found.
- **Census fix** (rd-vanilla tr_shade.cpp, tr_shader.cpp; log only): the
  shader census table is emptied when shaders are rebuilt at a map change, so a
  census print never reads a shader of the previous map.

## Carried from M5B55 to M5B57 (see their records)
- STATICMERGE and SPRITEMERGE: still scenery and effect particles draw in
  merged batches (yavin1b GL draws ~545 -> ~175 a frame).
- TEXUNIT: texture units bound only when they change; unused units off.
- STATICLEAN: merged scenery skips normal and colour work nobody reads.
- DENSEFETCH and BYTECOLOR: cheaper vertex copy; 32-byte vertices.
- CINLOG: each video request, open and stop in the SD log; video errors on
  screen as on PC.
- Timers (log only): CLSPLIT, CGSPLIT, GAMESPLIT, GL-layer fetch/emit/draw and
  frame-begin wait.

## Bug review (M5B55 to M5B58)
Every change was read again against the code it touches:
- Batch merging: every value the stage code reads from the current entity was
  listed (colour, alpha, skin number, entity texture scroll, light direction,
  disintegration, view-model flags). Each is either excluded by the merge's
  flag list or covered by its colour/alpha generator list. Depth range and
  shader time must match. Merged static models never get stencil-shadow
  surfaces (those need RF_SHADOW_PLANE, which the merge refuses).
- Byte colours: every colour writer converts (Color3f, Color4f, Color4ub,
  float arrays, byte arrays); no float colour write is left; vertex layout
  stays 4-byte aligned.
- Dense vertex copy: index range checked before use (negative or >= 65536
  takes the old path); space is taken the same way as the remap path.
- Texture units: unit control checks citro3d's layout at start and falls back
  to binding every unit if it differs; every place that invalidates emitted
  state also clears the unit cache.
- Quick file check: matched the old check on every icon tested (0 differences
  over 192+ checks, with and without icons).
- Found and fixed: the census table issue above. No other fault found.

## Emulator results (Azahar, Nathan's game files; emulator times, not console)
- Boot character scan (UI_playermodels): 16.6 s (M5B57) -> 4.6 s. What is
  left (~4.3 s) is the game's own model precache (ui_PrecacheModels 1), kept.
- Player path by buttons: main menu -> New -> Jedi -> character creation
  (Twi'lek) -> saber -> Begin Game -> yavin1 intro -> yavin1b. Objectives
  shown; 0 memory failures.
- yavin1 -> yavin1b by the level's own change (rebuilt M5B58): passes, census
  names correct after the change, linear memory lowest 5.3 MB during the
  yavin1b load, 10.0 MB in game, 0 failures. yavin1b start view 62.1 ms a
  frame.
- Fight (test only: devmap yavin1b, god, 3 stormtroopers and 2 reborn
  spawned): no crash, 57 ms a frame, enemy AI 3.6 ms for 11 characters,
  blaster fire drawn, linear free 9.7 MB, 0 failures.

## Not done, and why
- Mipmaps: the yavin1b textures that could take them (ETC1, 64x64 or larger)
  are 14.1 MB; mipmaps add about a third, 4.7 MB. The yavin1b load leaves
  5.3-6.9 MB of linear memory at its lowest, so mipmaps would leave under
  2 MB there (and add encode time to every load). Left off.
- GPU time, sound mixing and real load times can only be measured on the
  console.
