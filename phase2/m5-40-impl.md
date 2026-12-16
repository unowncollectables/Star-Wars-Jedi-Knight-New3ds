# M5B40 (45.0.0) - fixes from the M5B38 hardware log

Built Dec 16 on top of M5B39 (which was never run). Not run on hardware yet.

## What Nathan's M5B38 run showed (Dec 15, log + witness)
- The game quit by itself ~236 s into the first level load (yavin1) with
  `Z_Malloc(): Failed to alloc 4194304 bytes (TAG_TEMP_PNG)` while decoding
  `textures/yavin/tree1.png` (1024x1024). The PNG arena (5 MB) held 2.25 MB of
  live TEMP_PNG in 307 blocks of ~7.3 KB, so its largest hole was 2.5 MB.
- Cause: upstream `PNGFileReader::~PNGFileReader` called
  `png_destroy_info_struct`, which frees only the info struct. Every PNG decode
  leaked its png_struct and zlib inflate state. Before M5B38 that leaked into
  libc (and helped run libc dry in M5B37); M5B38 moved it into the PNG arena.
- LOADSTEP timers: `CL_InitUI` took 72.9 s at boot and 68.6 s again at level
  load (uiinit 141.6 s of a 236 s run). At boot ~46 s of it is the precache of
  the six jedi player models and the humanoid GLA (kept by M5B39's MODELKEEP)
  and 18 s is menu parsing. At level load 35 s pass with no log line before
  the in-game menus parse (35 s more). The silent part is before String_Init:
  the player-model list build is the main suspect.
- Other totals: fsread 106 s / 2336 calls, imgdecode 79 s, imgupload 61 s,
  etc1 45 s, sndreg 27 s.

## Changes
- **PNGLEAK** (`rd-common/tr_image_png.cpp`): destructor calls
  `png_destroy_read_struct(&png_ptr, &info_ptr, NULL)`.
- **PNGSOFT** (`code/qcommon/z_memman_pc.cpp`): when a TAG_TEMP_PNG request
  finds no memory anywhere, Z_Malloc returns NULL (logs `M5B40 PNGSOFT miss`)
  and that one texture is skipped instead of a fatal error.
- **SPECIESKEEP** (`code/ui/ui_main.cpp`): the UI player-model species list
  is kept across UI restarts (UI_Shutdown no longer frees it); the rebuild at
  each level load is skipped (`M5B40 SPECIESKEEP reuse`).
- **UI step timers**: `M5B38 LOADSTEP UI_languages / UI_setup /
  UI_playermodels / UI_menus / UI_assets` inside `_UI_Init`.
- **READAHEAD** (`minizip/ioapi.c`): read-ahead window 4 KB after a jump,
  doubling on sequential reads up to 32 KB.
- **SPEEDUP** (`source/main.cpp`): `osSetSpeedupEnable(true)` so the .3dsx
  also runs at 804 MHz (the CIA already did via its RSF).

## Next, from the next log
Read the UI_* LOADSTEP lines to confirm where the level-load UI time goes;
then look at etc1 (45 s of CPU texture compression) and imgupload.
