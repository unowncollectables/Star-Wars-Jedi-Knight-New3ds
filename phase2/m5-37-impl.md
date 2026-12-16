# M5B37 implementation record

Base: M5B36 (0afae27). VER 43008 = 42.0.0. Title ID 0004000004A4C200. SD layout unchanged.
Ask (Nathan, Dec 15): dramatically improve load times before the next hardware test.

## What the M5B35 log says about load time
- Load 11:30:43 -> death 11:34:54 (4 min 11 s, not finished). About 1 texture per second in the
  model/skin phase.
- ~690 non-GL log lines in the load window, each flushed to SD on its own (every Com_Printf is two
  lines: a stamp and the text). M5B29's own note prices a flush at ~50-100 ms: 35-70 s.
- The witness thread (core 2) flushed every line too: ~1,700 lines across the load, queued in the
  same FS service the pk3 reads go through.
- Every image the pk3s don't hold under the asked extension falls through to fopen() on
  sdmc:/jka/base (R_LoadImage probes .tga/.png/.jpg). Count unknown; now measured.
- TEXSUBCHK armed on every TexSub (an unbraced if), so each bottom-panel transfer (~430) cost three
  256-512 KiB byte-wise hashes and a log line.

## Changes
1. LOGQUIET (m4/source/harness_log.cpp, m4/platform3ds/jk_witness.cpp): 64 KiB / 32 KiB stdio
   buffers; the main log writes the card at most every 2 s, the witness every 3 s. Lines with
   Failed/rror/ERROR/EXIT/FATAL/SYS-/^1/abort/LOADPROF/MAP REACHED/crash flush at once. A hard crash
   can lose up to the last 2 s of ordinary lines. HLogFlush() added.
2. LOOSEGATE (m4/code/qcommon/files.cpp): the base directory's top-level names are read once; a
   lookup whose first path part isn't there skips the SD. Any FS write/rename/copy/mkdir clears
   the list. More than 96 entries or an unreadable dir turns the gate off.
3. TEXSUBCHK braces (gl-layer/src/gl_texture.c): the witness runs at its documented cadence.
4. Bottom panel load pump 250 -> 500 ms (m4/platform3ds/jk_btm.cpp).
5. LOADPROF: ticks+calls for fsread (FS_ReadFile), loosemiss, imgdecode (R_LoadImage),
   imgupload (R_CreateImage incl. ETC1), etc1, btmpump, sndreg (S_LoadSound), plus log flush time.
   Printed as "M5B37 LOADPROF mapreached ..." at MAP REACHED and "M5B37 LOADPROF death ..." in a
   Z_Malloc death dump. Slots nest (fsread sits inside imgdecode and sndreg).

## Next device run should show
- LOOSEGATE line at the first loose lookup (expect a handful of entries: pk3s, cfgs, logs).
- A shorter load than M5B35's to the same point (stamps), and LOADPROF lines naming where the rest
  of the time goes, for the next cut.
