# M5B44 implementation record (49.0.0)

Base: M5B43 (c48975c). Build script: phase2/build-m5-44.sh.

## Why M5B43 looked like a hard crash
- The M5B43 hardware log stops during the menu texture upload (LOADSTAGE 72%), on texture 2116's checksum line, with no Sys_Error.
- Menu textures, checksums and linear addresses are identical to M5B41 up to that point, so the texture data path did not change.
- The difference is time: the menu phase took about 1 minute in M5B41 and more than 4 minutes in M5B43. Each 512x512 texture took about 12 s, and LOADSTEP renderer ms=29504.
- Cause: the new texture cache (sdmc:/jka/cache) wrote through stdio. libctru's sdmc device reports no st_blksize, so newlib uses a 1 KiB buffer and every cache file goes to the SD card 1 KiB at a time (about 45 KB/s measured from the log).
- The boot screen does not animate outside the LOADING state, so the screen sat frozen at 72% for minutes. The log's last flush matches a run that was ended by hand, not a code fault. No crash was found in the capture, NOSUBCOPY or write paths.

## Changes
- SDFILE: new m4/source/jk_sdfile.cpp writes and reads cache files through FSUSER directly (one FSFILE_Write per part, no 1 KiB buffering). tr_image.cpp's cache code uses it in place of stdio.
- Sealed files: a cache file is written with magic=0 first and the real magic last, so a file cut short by a power-off or HOME is rejected and deleted on the next read.
- WRITEBUDGET: after 45 s of total SD write time in one session, saving stops (log line "writebudget-spent-saving-stopped"). Reading cached files keeps working.
- Write failures: a failed write is deleted; after 8 failures saving stops.
- Cache stats now log through the harness log with LOADPROF (flushed at once).
- HEAPFIX: libctru caps the main heap at 96 MiB, so M5B41's main=99 and M5B42's main=105 were silently cut to 96 and the extra linear memory was lost (M5B42 had 39 MiB linear). M5B44 asks for main=96, linear=48.

## Not done
- Sound cache, UI player-model load (44.8 s), second core on first load.
- Not run on hardware or in Azahar.
