# M5B41 (46.0.0) — survive running out of main memory during level load

Source: Nathan's M5B40 hardware run (Dec 16, m5b40.log + m5b40-witness.log).

## What the M5B40 log showed
- Load reached ~101 s before death (M5B38: ~236 s). MODELKEEP kept 7 models
  (19.8 MB), CL_InitUI at level load 13 s (was 69 s).
- The libc heap reached its 96 MiB cap (arena=100630528, fordblks 15 MB spread
  over 9132 blocks). Zone claims kept succeeding through SPILL and cache
  eviction, but zlib's own raw mallocs (inflate state + window) failed.
- unzOpenCurrentFile then failed (and leaked its 16 KB read_buffer: MINIZIP
  804 KB in 55 blocks), files.cpp ignored the failure, reads returned nothing
  and callers used junk: 69 corrupt-JPEG lines, 38 MP3 errors, then
  "RE_RegisterModel: unknown fileid" for models/map_objects/yavin/tree09_b.md3,
  which raised ERR_DROP in CG_CreateMiscEnts.
- While dropping, the 1,973,547 B TAG_SND_DYNAMICMUSIC claim failed (music
  arena never carved, libc full, SPILL miss) and went fatal: recursive error.

## Changes
- ZONEZLIB (minizip/unzip.c, now vendored): stream.zalloc/zfree go through
  openjk_minizip_malloc/free (Z_Malloc TAG_MINIZIP), so inflate memory gets the
  zone's recovery path (SPILL, cache eviction). read_buffer leak on a failed
  inflateInit2 fixed.
- ZIPOPENFAIL (files.cpp): a failed unzOpenCurrentFile closes the handle and
  the file reads as not found. SHORTREAD: FS_ReadFile frees the buffer and
  returns -1 when the read comes back short.
- SOFTMISS (z_memman_pc.cpp): at the "recovermem" point, after every recovery
  step, TAG_MINIZIP and TAG_SND_DYNAMICMUSIC return NULL (logged, 32 lines max)
  instead of ERR_FATAL.
- MUSICSOFT/MUSICSTREAM (snd_dma.cpp): a NULL dynamic-music claim gives the
  track up; if the dynamic set is incomplete the explore track streams
  non-dynamically. s_allowDynamicMusic now defaults to 0 on 3DS, so the explore
  track streams from disk (music plays, but no combat switch); set 1 to restore.
- MISCMODEL (cgame/cg_main.cpp, now vendored): a misc_model_static that fails
  to load is skipped (and not drawn) instead of ERR_DROP.
- HEAPSHIFT: IMAGESLOT 8 MiB -> 5 MiB + 4 KB (only claims < 5 MiB route there;
  M5B40 peak 4 MiB). Main heap 96 -> 99 MiB, linear 48 -> 45 MiB via
  JK_CTRU_MAIN_HEAP_MB / JK_CTRU_LINEAR_HEAP_MB. Total still 144 MiB; linear
  free after init unchanged.
- NOWITNESS: ship variant passes JK_WITNESS=0; the sampler thread, UDP stream
  and sdmc:/jka/<tag>-witness.log are gone. The main run log stays.

## What to look for in the M5B41 log
- M5B41 SOFTMISS / ZIPOPENFAIL / SHORTREAD / MUSICSOFT / MISCMODEL lines: each
  is a place the game would have died or read junk before.
- "( Dynamic music inhibited" and the explore track streaming.
- COMMIT line: heaps declared main=99 MiB linear=45 MiB.
