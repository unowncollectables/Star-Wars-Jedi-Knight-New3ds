# M5B47 implementation record (52.0.0)

Base: M5B46 (76bf11e). Build script: phase2/build-m5-47.sh. Replaces M5B46, which was never run.

## Why M5B46 was not enough
- M5B46 let yavin1b's 10.45 MiB map image fall back to the linear heap (20 MiB reserve).
- In M5B45, yavin1b's load had already used 15.5 MB of linear on non-world textures (menus, models, effects) before the world itself loaded. linear free was 38.3 MB at the map claim, and the GLA took 5.5 MB.
- With the map image in linear too, the world textures would likely not fit, which means white surfaces.

## Textures in m5b45.log (yavin1)
- No JPEG or PNG skips, no SOFTMISS, no failed texture builds.
- One ETC1 encode fell back to an uncompressed RGB565 build (tex 3101, correct image).
- 12 ETC "escapes" to RGB565/5551, which is a format choice, not a failure.
- Every texture is at half size (r_picmip 1). That is the memory plan; full size does not fit.

## Changes
- SNDFLUSH (cl_main.cpp CL_FlushMemory): at each map load, the previous level's sounds are freed before the new level loads, through SND_RegisterAudio_LevelLoadEnd(qtrue) after RegisterMedia_LevelLoadBegin bumped the level number. M5B45 carried 16.9 MB of yavin1 sounds in 421 pieces into the yavin1b load. Sounds the new level registers load again.
- BSPDROP (tr_bsp.cpp, vendored from m2): the map image is released right after the world load. CM and the renderer copy what they need; stock kept the image only to skip a re-read on a same-map respawn.
- BSPSLOT: a backing borrowed from the linear heap returns at release. A main-heap backing is still retained (M5B33).
- Keeps M5B46 (BSPGROW free-first, HUNKRETRY, LINSPILL, no retry sleeps) and M5B45 (signed char, FX guards, no cfg rewrites, cache off, SD probe).

## Checked / not checked
- Builds clean; boots in Azahar without data.
- Not run with game data: assets0/assets1 (~1.2 GB) exceed the Drive connector's 10 MB download limit.
