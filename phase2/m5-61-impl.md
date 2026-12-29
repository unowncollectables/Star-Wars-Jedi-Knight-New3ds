# M5B61 record (Dec 27, 2026)

Build: jka3ds-M5B61.cia, title version 63.0.1 (64513), HOME menu title
"Jedi Academy 3DS M5B61", build number large on the bottom screen outside play.
Built on M5B60 (work branch 9c86279). Every change is listed at the top of
build-m5-61.sh.

## The M5B60 freeze
m5b60.log stops right after MAP REACHED and MEM in game on yavin1b (from the
auto_yavin1b save), no EXIT, PARKEXIT or LASTWORDS line. Nathan: "It froze".
The same path plays on in the emulator (with test music), so the cause is not
reproduced. Two parts ran on a console in a level for the first time at that
moment: EARLYKICK (GPU start mid-frame) and MUSICAHEAD (music decode on core
2). Both are off by default (r_jkEarlyKick 0, s_jkMusicAhead 0, not archived).
HANGWATCH names the stage the game thread is stuck in if it ever stalls again
(log + <tag>-watch.txt), checked with jk_teststall.

## Emulator checks (Azahar; numbers are emulator-only)
- Save, quick save/load, kill and reload from auto, yavin1 <-> yavin1b: clean,
  fails=0. Graphics memory free in play 4.5-9.8 MB, back up on each load (the
  low readings are the hunk's LINSPILL overflow, not a leak).
- Texture pack first load: 10 MB per save point (558 ms emulator), the rest at
  the next load; 512 KB writes.
- SURFBOX: 95% of Ghoul2 surfaces skipped in saber point traces, verifyhits=0
  over ~79k skipped; saber hit check 0.45 -> 0.22 ms.
- PATCHBOX: verifydiffs=0; small gain (patches cost little in yavin1b).
- Per-brush clock reads (first PATCHBOX build) made traces ~20x slower; removed.
- 4 saber cultists fight: game logic 41-57 ms a frame, traces 22-33 ms.
- Controls with in_jkTestSticks: a light push walks ~1/3 as far as a full push;
  small C-stick push ~17 deg/s, full push ~200 deg/s, more when held.
- Bottom screen: icons draw from the game's files, weapon and Force taps
  select, short tap on QUICKLOAD does nothing, a 0.7 s hold loads.
- The emulator shows the bottom panel 16 rows higher than the console
  (M5B27 photo); the in-game panel keeps its content between rows 16 and 216.

# M5B62 record (Dec 27, 2026)
Build jka3ds-M5B62.cia, title 63.0.2 (64514), HOME menu "Jedi Academy 3DS M5B62". M5B61 + VRAMTEX:
- After each level load the GL layer counts, over 90 frames, which textures are drawn in at least half
  of them; then, between two frames, those never sub-updated and holding no CPU copy are copied into
  VRAM, biggest first, while VRAM lasts (256 KB kept). Textures from an earlier level drawn in under a
  quarter of the frames are copied back to linear first (GPU copy engine; CPU never reads VRAM).
  The texture pack skips VRAM textures; a sub-update to one is refused. r_jkVramTex 0 = off.
- Bottom render target has no depth buffer now (+300 KB VRAM).
- Emulator: yavin1b moved 54 textures, 4.6 MB, in 8 ms; linear free in play 9.9 -> 14.6 MB; yavin1
  then yavin1b swapped 25/15 out and 68/24 in. Same picture before/after. Fight: clean exit.
  The emulator can't time the GPU: the console log's FRAMET gpudraw before vs after the
  "VRAMTEX moved" line is the measure.
- Watch: libc in-use grew 0.6-2 MB over three 90 s fights with VRAMTEX on (flat in two runs without);
  zone grew 0.27 MB in the measured stretch, no failures. Unproven either way; console MEM lines will show.

## M5B63 (63.0.3, title version 64515), Dec 27-28

Base: M5B62. Early GPU start (r_jkEarlyKick) and second-core music (s_jkMusicAhead) stay OFF: M5B62 ran on the console with no freeze (new game through yavin1, yavin1b, academy1, yavin2), but loading a save from the menu (M5B60's freeze path) is still untested there, and this build changes the GPU side a lot; music decode is only ~0.6 ms/frame (M5B62 SNDSPLIT).

- MIPS (gl_texture.c, etc1_codec.c): after each load the textures the level binds get mip chains made from level 0 (ETC1 decode, 2x2 box, quick ETC1 encode: one flip, differential when it fits, 2 tables), <= 6 ms/frame, never below 5 MB linear free, VRAM set first so they move to VRAM with chains (promote waits <= 450 frames; promote/demote move chains whole). Nearest-mip sampling (JKA_MIP_FILTER). r_jkMips 0 = off. MIPAB: FRAMET windows 3-8 of each level alternate sampling off/on; "M5B63 MIPAB window N ... distance copies ON/off" names the window just ended (r_jkMipAB 0 = always on). Emulator: yavin1b 86-95 textures +1.9-2.0 MB, yavin1 ~110 +1.2-1.6 MB, RMSE ~6, 0 fails.
- WORLDCACHE (tr_surface.cpp, tr_shade.cpp, gl_draw.c, gl_core.c, m4 tr_bsp.cpp): world faces and STATICMERGE md3 surfaces with one-pass frame-invariant shaders are drawn alone once with a capture armed; the GL layer copies the fetched JkaVertex span into a 2 MB linear block (65536 verts); later frames add only indices offset to the block (R_DrawElements arms jkaGLWcDrawNext). Models keyed on surface/frame/origin/axis/light (table calloc'd: in bss it broke the startup heap carve). Fog, dlights, deforms, tcMods, sprites, glow, styles, vertex lightmaps keep the normal path. Reset in RE_LoadWorldMap_Actual(index 0). r_jkWorldCache 0 = off. Emulator yavin1b: world 16.2 -> 11.1 ms, frame 59.2 -> 53.2; cache on/off pictures identical (234/96000 px, animated edges); save, map change, load back: picture right.
- OPTFLAGS: -fno-math-errno everywhere; tr_*/G2_* and the GL layer at -O3. Emulator frame 62.1 -> 59.5 ms; text +3%.
- Logging for the console: G2TEX (one line per character shader with its texture's GPU state, for the missing enemy skins), FRONTSPLIT (front end per view), SAVEPARTS (each part of a full save; g_savegame.cpp vendored). Emulator full save at yavin1b start: 0.25 s (client+level locals 147 ms, entity fields 74 ms); console later saves 1.5-1.6 s, part unknown.
- Emulator checks: yavin1b, yavin1, save, map change, load the save, two saber cultists, clean exit, no failed allocations.

## M5B64 (63.0.4, title version 64516), Dec 28

Built by build-m5-64.sh. CIA sha1 c0f493b1b82fb5712c04bfcc1e8ccc1058b295ce,
.3dsx sha1 ab780d876cca05ced95ebb6cb2a11235fa94c477.

What changed, each with how to turn it back:
- SAVEWRITE (ojk_saved_game.cpp, files.cpp): a save is built in memory and
  written by a background thread (core 1, one step below the game's
  priority): delete the tmp file, write it, rename it over the save. A
  later save, a load, a delete, an open of a save file or a listing of
  saves/ waits for the write first; a failed write prints a red console
  line and logs "M5B64 SAVEWRITE ... FAILED". Console M5B62: a save
  hitched ~1.5 s, of which ~0.25 s is building it (SAVEPARTS) and the rest
  the SD write at ~320 KB/s. Revert = the M5B63 ojk_saved_game.cpp.
- SNDALIGN (snd_mem.cpp, jk_sdfile.cpp): sound cache entries start on
  512-byte boundaries (zero gaps; every entry has its own offset, so old
  packs stay valid) and the SD writer's batch is 64-byte aligned, with any
  big part whose memory or file offset is not 4-byte aligned copied
  through it. Console M5B62: the sound cache saved at 46-95 KB/s (yavin1:
  7.4 MB in 100 s of a 155 s first load) while the texture cache, whose
  entries are 4-byte aligned, saved 2 MB/s through the same writer; the
  emulator writes the same sounds in 0.54 s, so the time is the card's.
  Unaligned writes being the cause is a reasoned guess; the console log's
  SNDPACK line will show it. Revert = the M5B63 snd_mem.cpp/jk_sdfile.cpp.
- DEFIMG (tr_shade.cpp): the first draw of each shader with the
  placeholder image logs shader, stages, model and lightmap.

Decided against, with reasons:
- Character lighting on the GPU: console M5B62 puts it at ~1-1.5 ms a
  frame; it needs a second vertex program and format. Not done.
- Second-core music (r_jkMusicAhead): decoding costs ~0.6 ms a frame on
  the main core. Stays off.
- Early GPU start (r_jkEarlyKick): the layer's queue count misses some
  entries (citro3d copies inside a frame, the bottom-screen work), and a
  full GX queue panics in libctru, which fits a freeze at map entry, but
  nothing proves it was the M5B60 freeze. Stays off; only a console run
  could show it safe.

Emulator checks (Azahar, emulator numbers only):
- No sound cache, map yavin1: 202 sounds (9.5 MB) saved in 539 ms, load
  33.7 s, no failed allocations.
- yavin1b: saves jk4 and jk5 back to back (written in 77-81 ms in the
  background, 234-237 ms of building each), load jk4 read 434 sounds from
  the aligned pack with 0 bad, clean exit.
- From the main menu, load jk2: level reached, clean exit (M5B63).
- Not settled without the console: enemy skins (M5B62's console log shows
  every enemy texture built; its placeholder draws are 3-vertex sprites).

## M5B65 (63.0.5, title version 64517), Dec 28

Built by build-m5-65.sh on M5B64. CIA sha1 8d8e0232f9ddaa23b2213d5e5df1f5c15bca0a42, .3dsx sha1 e0453a4c7e171396263aff9012645caab17f7fc8. Asked for: fights (enemy thinking and
movement), startup and in-game menu reload time, the save's last ~0.24 s.

- SEGBOX + LEAFBOX (cm_trace.cpp): world traces. Console M5B62: enemy
  movement 4.2 of 5.8 ms for 17 enemies, world trace part up to 8 ms a
  frame, two crosshair traces 1.7-2.2 ms each. The cost was the brush loop:
  25,000-48,000 brushes looked at a frame in a yavin1b fight (~300 per leaf;
  box traces step through every leaf within 2048 units of a slanted plane,
  the original "offset = 2048"). Each leaf's list is cut, in its own order,
  into runs of 8 with a box per run (81 KB on yavin1b); a trace whose box
  misses a run's box passes it over. A brush whose swept segment misses its
  box grown by the trace size + 1 unit skips the plane loop. Both only skip
  work that returns with nothing changed; verified with cm_jkSegBoxVerify 1
  over a full emulator fight: 0 differences. Emulator yavin1b fight: brushes
  looked at 2,000-8,000 a frame (88-92% fewer), world trace part 5-11 ms ->
  1.3-1.8 ms, enemy movement 2.1-5.0 -> 1.5-2.1 ms. Revert: cm_jkLeafBox 0,
  cm_jkSegBox 0.
- UITEXT (files.cpp, ui_main.cpp): menu files read from a pk3 are kept in
  sdmc:/jka/cache/ui.jtd (~730 KB) and read from there when name, size and
  the zip's CRC match and the text's own CRC checks. Console M5B62: file
  reads were 734-1032 ms of each in-game menu reload. Emulator: 466 KB read
  from the cache in 130 ms; its SD card does not show a gain overall, the
  console's log will (UITEXT line). Revert: fs_jkUiCache 0.
- SAVEBUILD (ojk_saved_game.cpp): the save line gives checksum and packing
  time (emulator full save: 1009 KB before packing, checksums 52 ms, packing
  61 ms). A pointer rewrite of the packer (byte-identical on 20,000 test
  buffers) saved under 3 ms, so it was taken out; no safe cut found.
- HEAPROOM (main.cpp): the image (code + data + ~31 MB static arenas) plus
  both heaps fill the 178 MB mode to within a few KB; the first M5B65 build
  (6.5 KB more code than M5B64) stopped in libctru's heap carve before its
  first log line. Linear heap is 512 KB smaller (47.5 MB); in game it has
  8-12 MB free and the distance textures keep 5 MB free.

Emulator checks: yavin1b fight with 4 saber cultists, save jk8, load jk8,
clean exit; an M5B64 save (jk6) loads and a new one (jk7) loads back; menus
from the cache look right; 0 failed allocations.

## M5B66 (63.0.6, title version 64518), Dec 29

Built by build-m5-66.sh on M5B65. CIA sha1 37a0bad53423717098774d4543af2db0c6ccb7ee, .3dsx sha1 305bc55eac1da6517ce0bff5de00de35301ff600.
Asked for: smoother audio, fewer gameplay stutters, more fps. Read from
Nathan's M5B65 console log (yavin2 from a menu-loaded save).

- BTMFAST + SWIZFAST (jk_btm.cpp, gl_texture.c): each in-game bottom
  panel redraw cost 25-31 ms on the console (BTMCOST), up to 5 a second
  while health/Force/ammo change. Panel rectangles fill whole pixels a row
  at a time (same bytes); the texture update re-tiles only the 8x8 tiles
  that changed, converting each texel as convertPixels/pack16 would while
  comparing, inside the panel's 320x240 (jkaGLTexSetLiveRect); the general
  upload path folds the row flip into a table-driven tiling (byte-identical
  on all sizes and texel widths, host-checked) and hashes levels only for
  TEXLIVE's mipmapped textures. Emulator redraw: 45 -> 9.2 ms (drawing
  1.8, texture 7.4). Console expected ~5 ms (emulator ran ~1.8x slower than
  the console's 25 ms). jk_btmBench 1 (test-only) redraws every frame.
- SNDKEEP (snd_mem.cpp, snd_dma.cpp): while a level loads, a sound the
  10 MB cap drops that is not yet packed is appended to snd.jtd first.
  Console M5B65: 350 sounds "notpacked", each a 20-156 ms pk3 reload when
  first heard in play (35 of 45 SLOWFRAMEs). Emulator yavin1 first load:
  111 sounds (4.9 MB) kept this way, notpacked 127 -> 16.
- SNDROOM (snd_dma.cpp): in play, a load past the cap drops nothing while
  libc has > 8 MB free, up to 14 MB of sound. Emulator fight: 6 kept.
- SNDRING (sys_3ds_sound.cpp, snd_dma.cpp): ring 4096 -> 16384 frames
  (186 -> 743 ms); the mixer paints 200 ms ahead and silences the rest, so
  a frame longer than that plays a gap of silence, not stale sound. Count
  of such gaps in the SNDROOM line.
- ZIPREWIND (minizip/unzip.c, files.cpp): FS_Seek to 0 inside a pk3
  rewinds the open file without re-reading zip headers; looping music keeps
  its first read (128 KB) in memory. Console MUSICLOOP restart 28-47 ms;
  emulator 28.7 -> 1.5 ms, music bytes identical (MUSICFNV e0b0bafc).
- SAVELIST (sv_savegame.cpp, ojk_saved_game.cpp): save descriptions kept
  for the session, cleared by any save create/rename/remove. Console
  M5B65: 829 ms and 1437 ms frames opening/after the save menu with ~40
  saves.
- Left as is: early GPU start and second-core music stay off (M5B60
  freeze unproven; music decode 1.0-2.0 ms/frame in M5B65's SNDSPLIT).

Emulator checks: yavin1b fight with 4 saber cultists, save jk9 / load jk9
twice (background writes 120-135 ms), yavin1 first load with an empty
sound cache, music loops, bottom panel picture unchanged, clean exits, 0
failed allocations.
