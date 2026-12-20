# M5B48 implementation record (53.0.0)

Base: M5B47 (1db5545, never run). Build script: phase2/build-m5-48.sh. Replaces M5B47.

## The level-change problem, at its cause
Stock JKA reads each map file into one allocation the size of the whole file, once in CM and again in the renderer. yavin1b's file is 10,959,860 bytes. By the yavin1 -> yavin1b change, the 96 MB main heap had no hole that large: 16.9 MB free in 8,860 pieces at the M5B45 death. Every fix through M5B47 tried to find that one hole somewhere.

## BSPSPLIT (new source/jk_bspsplit.cpp)
- The file is streamed once in 64 KB chunks. Each of the 18 lumps is copied into its own buffer, largest first, so the largest lump takes the retained BSP slot.
- The returned header's fileofs fields are distances from the header to each lump buffer, so the stock "base + fileofs" code in CM (cm_load.cpp, vendored) and in the renderer (tr_bsp.cpp) works unchanged.
- The map checksum is computed while streaming. It gives the same value as Com_BlockChecksum.
- The largest single need becomes the largest lump, not the whole file. On the MP maps measured, the largest lump is 2.7 to 4.6 MB of 7.5 to 9.5 MB files.
- CM frees the cached image through the splitter at all five places it used to Z_Free it. The renderer's no-cache path also uses the splitter.

## Glow images not created (tr_image.cpp)
- The three GL_TEXTURE_RECTANGLE glow images were never usable on this GL: dynamic glow is unsupported.
- Creating them left GL_INVALID_ENUM pending. When a map loads before anything reads the error, the next texture upload's GL_CheckErrors makes it fatal. The emulator test hit this.
- The texture numbers are still reserved. The GL layer's BindTexture on the rectangle target no longer sets the error.

## Kept from M5B47 / M5B46 / M5B45
SNDFLUSH, BSPDROP, linear BSP backing returned at release, BSPGROW, HUNKRETRY, LINSPILL, no retry sleeps, signed char, FX guards, no cfg rewrites, texture cache off, SD probe.

## Checked
- Host test (phase2/tests/bspsplit-host): 4 real maps, every lump and checksum identical.
- 3DS build in Azahar, with assets3.pk3 and stub cfg/shader/menu files: `map mp/ctf1` loads the map through CM in 18 pieces (largest in the BSP slot), checksum 674a675f, then stops at game init for lack of SP game data (ext_data items). The renderer world load and the yavin1 -> yavin1b change are not reachable without assets0/assets1.
- Texture coverage: the engine prints "Couldn't find image for shader" for every missing image; m5b44.log and m5b45.log have none.
