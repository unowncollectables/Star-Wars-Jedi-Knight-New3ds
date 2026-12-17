# M5B42 implementation record (Dec 17)

Base: M5B41 (46.0.0, main db176a7). Build: `phase2/build-m5-42.sh`, TAG M5B42, VER 48128 = 47.0.0.

## What M5B41 did on hardware (Nathan's m5b41.log)
- Reached yavin1 (INGAME hook, state 6) at ~474 s, autosaved, then quit:
  `Z_Malloc(): Failed to alloc 7158538 bytes (TAG_TEMP_WORKSPACE)`. The claim was the
  raw-PCM unpack of `music/cinematic_1.mp3` (1,050,025 B file) in `snd_mem.cpp`.
- Main (libc) heap: ~14.9 MB free but fragmented; workspace arena largest 3.16 MB.
- 32 JPEG textures failed with libjpeg "Insufficient memory" (its raw malloc), while
  the PNG arena sat idle.
- SNDSLOT (24 MiB, linear) never carved: every attempt held back 12 MiB for the music
  arena, which is never used since M5B41 streams music. Linear free never fell below
  ~10 MB during the load. So all sound data lived on the main heap.
- LOADPROF: load 134.8 s; fsread 75.6 s / 3653 calls; imgdecode 70.5 s / 687;
  imgupload 25.6 s; etc1 18.4 s; sndreg 19.1 s.

## Changes
| Tag | File | What |
|---|---|---|
| KEEPMP3 | code/client/snd_mem.cpp (vendored) | MP3s that unpack to >= 1 MB, and all of `music/`, stay compressed (MP3Stream, decode while playing). Removes the 7.16 MB claim and its ~3.5 MB resampled copy. |
| SNDSOFT / SOFTSCOPE | snd_mem.cpp, z_memman_pc.cpp | `JK_ZoneSoftBegin/End` scope: a bracketed Z_Malloc returns NULL at the fatal point instead of Sys_Error. An MP3 unpack miss skips that sound (`M5B42 SNDSOFT` line). |
| WAVNOTEMP | snd_mem.cpp | Upstream's WAV scratch buffer (4 B/sample) is never used; not allocated on 3DS. |
| JPEGZONE | z_memman_pc.cpp, m4/Makefile | `-Wl,--wrap` of libjpeg's `jpeg_get_small/large`, `jpeg_free_small/large`: working memory is `TAG_TEMP_JPG` from the PNG arena first, then libc with SPILL/eviction, soft (NULL -> libjpeg error -> texture skipped). |
| JPGOUTSOFT | rd-common/tr_image_jpg.cpp | No room for decoded JPEG pixels skips the texture. |
| TGASOFT | rd-common/tr_image_tga.cpp (newly vendored) | Same for TGA. |
| JPGHALF | tr_image.cpp, tr_image_jpg.cpp | r_picmip is 1, so picmip textures were decoded full size then halved by R_MipMap. LoadJPG now decodes them at half size (libjpeg scaled IDCT) and Upload32 skips one picmip step. Same uploaded size; ~1/4 the pixel work and output memory. First use logs `M5B42 JPGHALF`. |
| NOMUSICRESERVE | z_memman_pc.cpp | `JKLinearReserveForMusic()` returns 0 on 3DS (music streams). |
| HEAPSHIFT | build-m5-42.sh | Linear 45 -> 39 MiB, main 99 -> 105 MiB. Total unchanged. |

## What to look for in m5b42.log
- `M5B42 SNDSOFT`, `JPGOUTSOFT`, `TGASOFT`, `M5B38 JPEG fail` counts (should be few or none).
- `M5B42 JPGHALF first half-size decode` line, and LOADPROF imgdecode vs 70.5 s.
- `M5B19 LINEAR free=` at map entry (M5B41: 12.8 MB; expect ~6.8 MB) and any GL texture failures.
- Whether play continues past the intro cutscene.
