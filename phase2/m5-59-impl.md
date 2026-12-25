# M5B59 implementation record

Branch claude/project-thread-4pqpfq. Built on M5B58. Title version stays
63.0.0: the version's major field stops at 63 and this makerom keeps the
minor field at 0 (tested), so tell builds apart by the tag and the log name
(sdmc:/jka/m5b59.log). FBI installs it over M5B58.

## What M5B58's console log showed (Nate's run, Dec 24)
- yavin1 and yavin1b loaded and played, HOME close, 0 memory failures.
- yavin1b ~17 fps average (10 s windows 34.7 to 147 ms a frame).
- Busy windows: the frame's first draw waited up to 26 ms for the GPU to
  finish the previous frame (beginwait), while the GPU only started a
  frame's drawing once the CPU had issued all of it.
- First yavin1b autosave held the game ~5 s; another autosave sits inside
  the slowest 104 ms window.
- yavin1 load 110 s: textures ~70-80 s of it (decode 42.6 s, upload incl.
  ETC1 37.4 s), sound loading 15.9 s. Boot character scan 40.5 s (M5B52)
  -> 3.0 s (M5B58 QUICKEXISTS, proven on the console).

## Changes
- **EARLYKICK** (gl-layer/src/gl_core.c): citro3d stops its GX queue at
  C3D_FrameBegin and runs it only at C3D_FrameEnd. The command list is now
  handed to the GPU in pieces as the frame is built (first after 6 submits,
  then every 40; C3D_FrameSplit + gxCmdQueueRun), so the GPU draws the start
  of a frame while the CPU builds the rest. Once the queue runs, every queue
  add starts at once, so the whole linear heap is written back from the CPU
  cache BEFORE each add (the same flush C3D_FrameEnd(0) does, moved ahead
  of the add): pieces, the frame end (C3D_FrameEnd(GX_CMDLIST_FLUSH) after
  the flush), ring flushes, and the split a mid-frame clear makes. Texture
  writes into memory a queued draw may read (TexSubImage, TexImage over a
  texture, delete) first wait for the queued work, when a 4096-bit filter of
  textures bound this frame says the texture may be in use. gxQueue is the
  first field of citro3d's context; the layout is checked at start (32
  entries) and kicks stay off otherwise. Pieces keep the queue under 18
  entries a frame. `r_jkEarlyKick 0` turns it off. Log: `M5B59 EARLYKICK
  600f: pieces= frames= texwaits= cost= ms/frame`.
- **TEXPACK** (rd-vanilla tr_image.cpp, gl_texture.c, jk_sdfile.cpp):
  finished GPU-ready textures (ETC1 / 16-bit, already tiled) are appended
  to sdmc:/jka/cache/tex.jtd in ONE write at level end (before the level's
  image purge), with an index, tex.jti (written to .tmp, then renamed).
  M5B43's per-texture files cost ~150 ms each to create on the SD card;
  one file avoids that. Later loads read each texture straight into its GPU
  memory and check an FNV hash saved with it; a missing, unreadable or
  changed entry loads from the pk3 as before. Key: name + load flags + a
  hash of everything the upload reads (picmip, texture bits, size limit,
  compression, gamma and intensity tables). Only built textures are saved
  (a texture builds at its first draw); unbuilt ones wait for the next
  level end. `r_texpack 0` turns it off; deleting sdmc:/jka/cache rebuilds.
- **SNDPACK** (client/snd_mem.cpp, cl_cgame.cpp, cl_main.cpp): the same for
  finished 16-bit sounds (sdmc:/jka/cache/snd.jtd + snd.jti), saved at level
  end and at the next map load (sounds first played in game, before the
  M5B47 level-change flush drops them). Sounds kept as MP3 (voices, music)
  are not packed. Key: name + mixing rate + sound language. `s_sndpack 0`
  turns it off.
- **WRITEBUF** (qcommon/files.cpp): game files opened for writing (save
  games, config) get a 64 KB stdio buffer; the SD device gave them 1 KiB.
- Build script `build-m5-59.sh` checks every piece.

## Bug review
Every change was read again: the queue rules in libctru's gxqueue.c (adds
start at once while the queue is active; Stop during a run would lose
completions, so it is never used), every C3D_FrameEnd / FrameSplit / clear
site, ring flushes, the bottom-screen frame, texture writes and deletes,
pack offsets and sizes on both the write and read side, index checks,
cut-short saves (the index is written last and never points past its own
data), hash collisions, sounds freed and reloaded. Found and fixed: the
in-flight texture filter was 1024 bits, which would have made ~14% of
bottom-panel updates wait for the GPU needlessly; now 4096.

## Emulator results (Azahar, Nate's game files; emulator times)
- yavin1 then yavin1b, first run (packs empty): plays, same picture, 0
  failures; 756 textures (30 MB) saved, 1.2 s in the emulator.
- yavin1b straight from the menu, packs full: load 135.5 s (M5B56) -> 22.9 s
  with sound off; with sound on 39.6 s (sound pack empty) -> 31.7 s (sound
  loading 17.5 -> 9.7 s). Textures 633 hits, 0 bad; sounds 190 hits, 0 bad.
- Sound now runs in the emulator through a test-only stand-in for the DSP
  file on the emulator's SD (never shipped).
- EARLYKICK: ~5 pieces a frame, 0 texture waits, CPU cost 0.8 ms a frame in
  the emulator; same picture. The emulator runs GPU work as it is queued,
  so the gain itself only shows on the console.

## Not done, and why
- Music decoding (most of the 4-10 ms a frame of sound work on the console)
  was not moved to the second core: the emulator copy of the game files has
  no music, so the change could not be checked.
- Mipmaps stay off (yavin1b's load leaves 5.3 MB of linear memory at its
  lowest; mipmaps need ~4.7 MB more).
