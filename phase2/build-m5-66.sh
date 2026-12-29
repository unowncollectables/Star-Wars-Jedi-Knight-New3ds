# Builds the JK M5B66 SHIP build (tag M5B66) on the base tree.
# M5B66 (63.0.6, title version 64518) = M5B65 (below) + (Dec 29):
#   - BTMFAST: bottom panel rectangles filled a row of whole pixels at a
#     time (same bytes); BTMCOST also gives the drawing part.
# M5B65 (63.0.5, title version 64517) = M5B64 (below) + (Dec 28):
#   - SEGBOX: world traces skip a brush when the swept segment misses the
#     brush's box grown by the trace size + 1 unit (exact; cm_jkSegBox 0 off,
#     cm_jkSegBoxVerify 1 test-only compare).
#   - LEAFBOX: each leaf's brush list is cut (in order) into runs of 8 with
#     a box per run; a trace whose box misses a run's box passes the run over
#     (exact; cm_jkLeafBox 0 off; verified with cm_jkSegBoxVerify 1).
#   - UITEXT: menu files read from a pk3 are kept in sdmc:/jka/cache/ui.jtd
#     and read from there when name, size and zip CRC match and the text's
#     CRC checks (fs_jkUiCache 0 off).
#   - SAVEBUILD: the save log line also gives checksum and packing time.
#   - HEAPROOM: linear heap 512 KB smaller (JK_CTRU_LINEAR_TRIM_KB) so the
#     program image plus heaps fits the 178 MB mode again.
# M5B64 (63.0.4, title version 64516) = M5B63 (below) + (Dec 28):
#   - SAVEWRITE: a save is built in memory and written to the SD card by a
#     background thread (tmp file, then renamed over the old save), so play
#     goes on during the ~1.5 s card write; a later save, a load, a delete
#     or a directory listing of saves/ waits for the write first.
#   - SNDALIGN: sound cache entries start on 512-byte boundaries and the
#     SD writer keeps its buffer and big parts 4-byte aligned (the console
#     saved the sound cache at 46-95 KB/s against 2 MB/s for the texture
#     cache: 100 of yavin1's 155 s first load).
#   - DEFIMG: the first draw of each shader with the placeholder image is
#     logged by name (enemy skin hunt).
# M5B63 (63.0.3, title version 64515) = M5B62 (below) + (Dec 27):
#   - MIPS: after each load (and after the VRAM move) the textures the
#     level binds get distance copies (a mip chain) made from level 0 with
#     the codec's quick mode, a few ms a frame, never below 5 MB linear;
#     nearest-level sampling. r_jkMips 0 = off. MIPAB: windows 3-8 of each
#     level alternate them off/on so the log measures the gain
#     (r_jkMipAB 0 = always on).
#   - OPTFLAGS: -fno-math-errno everywhere (sqrt inlines with no errno
#     call); renderer (tr_*, G2_*) and the GL layer at -O3. Emulator,
#     yavin1b standing view: frame 62.1 -> 59.5 ms, world 17.4 -> 16.5,
#     Ghoul2 16.4 -> 15.8, vertex fetch 10.0 -> 9.5; code +3%. Revert the
#     two Makefile lines to undo.
#   - WORLDCACHE: world faces and static models (misc_model_static) keep
#     the GPU vertices fetched the first time they draw, in a 2 MB linear
#     block; later frames add only indices. Frame-invariant one-pass
#     shaders only; reset with each world load. r_jkWorldCache 0 = off.
#     Emulator yavin1b world 16.2 -> 11.1 ms, frame 59.2 -> 53.2 ms.
#   - FRONTSPLIT / SAVEPARTS: log the renderer front end's parts per view
#     and each part of a full save (saves hitch ~1.5 s later in a level).
#   - G2TEX: one log line per character shader with its texture's GPU state
#     (enemy skins reported missing on the console).
# M5B62 (63.0.2, title version 64514) = M5B61 (below) + (Dec 27):
#   - VRAMTEX: after each level load the layer counts which textures are
#     drawn in at least half of 90 frames and moves them, biggest first,
#     from linear memory into VRAM (no frame open: synchronous copy); the
#     bottom target drops its unused depth buffer (300 KB more VRAM).
#     r_jkVramTex 0 keeps everything linear.
# M5B61 (63.0.1, title version 64513; "Jedi Academy 3DS M5B61" in the HOME
# menu, build number large on the bottom screen) = M5B60 (below) + (Dec 27):
#   - M5B60 froze on the console as yavin1b finished loading; the emulator
#     plays the same path. The two parts that first ran on a console at that
#     moment are off by default: r_jkEarlyKick 0, s_jkMusicAhead 0.
#   - HANGWATCH: a watchdog one step above the game thread writes the game
#     thread's last stage mark into the log and <tag>-watch.txt if no mark or
#     frame passes for 4 s in play (45 s with no log line during a load).
#     jk_teststall (test only) busies the game thread for 9 s.
#   - SDBATCH: pack saves go out in 512 KB writes (was one per texture).
#     TPSPREAD: at most 10 MB of textures join the pack per save point.
#   - SURFBOX: Ghoul2 point traces skip surfaces whose posed box the segment
#     misses (r_jkSurfBox, r_jkSurfBoxVerify test). PATCHBOX: curved-surface
#     facets are skipped when the trace box misses the patch box
#     (cm_jkPatchBox, cm_jkPatchBoxVerify test). cm_trace.cpp vendored.
#   - TRACEBY: traces per frame by caller in the log; LOGICT collide time per
#     window (it was since boot).
#   - LAYOUT: A jump, B saber style, X use, Y next weapon, R attack, L crouch
#     (held, at once), ZR Force power, ZL second attack, SELECT datapad, START
#     pause; D-pad weapons/Force as before; menus keep A accept, B back.
#   - AIM: C-stick with one round deadzone and one curve, up/down at 0.7x,
#     faster turn when held fully sideways; Mouse Sensitivity scales it and
#     Invert Mouse flips it (in_aimRate/Dz/Curve/Pitch/Boost). MOVE: the circle
#     pad goes into the move command as analog (cl_input.cpp vendored).
#     in_jkTestSticks (test only) stands in for the sticks.
#   - BOTTOM: in play the bottom screen shows health, shield and Force bars,
#     the weapons owned (game icons, ammo, tap to switch), the Force powers
#     owned (tap to pick: jk_forcesel in cg_consolecmds.cpp, vendored),
#     QUICKSAVE, CAMERA and QUICKLOAD (held 0.7 s). BTMCOST logs its cost.
# M5B60 (63.0.0, same version number as M5B58-59) = M5B59 (below) + (Dec 25):
#   - MUSICAHEAD: the music track is decoded a few frames ahead on core 2 by a
#     low-priority worker (skinning always comes first there); the main core
#     finds the samples ready. s_jkMusicAhead 0 decodes on the main core.
#   - SNDSPLIT: the sound frame by part in the log (music, mixing, MP3 voices).
#   - POSECACHE: saber hit checks reuse a posed body whose bones did not move.
#   - STICKTURN: the C-stick turns at a set speed (in_stickTurnRate 180 deg/s at
#     full push, Mouse Sensitivity 5) whatever the frame rate; the game's own
#     Mouse Sensitivity slider scales it.
#   - LOGWRITER: the SD log is written by its own thread, not the game's.
#   - UNZDUP: a pk3 file opened with its own handle copies the open pk3's
#     directory instead of reading it again; music loop checks open nothing.
#   - MUSICREWIND: a track looping onto itself rewinds its open file.
#   - MKDIRCACHE: folders already seen are not created again before each write.
#   - SLOWFRAME: each long frame in play gets a log line with its causes;
#     FRAMEHIST is in ms now. KICKAB: three 10 s windows run without EARLYKICK.
#   - Log lines: NPCSPLIT, CGDRAW, SPAWNPROF, UIMENUSPLIT, UIPARSEPROF,
#     MUSICLOOP, SAVESPLIT, SAVECREATE, SNDSLOW.
# M5B59 (63.0.0, same version number as M5B58) = M5B58 (below) + (Dec 25):
#   - EARLYKICK: the frame goes to the GPU in pieces while it is built.
#   - TEXPACK: finished textures saved to one SD file; later loads skip decoding.
# M5B58 (63.0.0) = M5B57 (below) + (Dec 22):
#   - QUICKEXISTS: the character-creation icon scan checks the pk3 tables
#     instead of reopening a pk3 per icon (40.5 s at boot in M5B52).
# M5B57 (62.0.0) = M5B56 (below) with QUIETVIDEO taken back out, plus:
#   - CINLOG: the SD log records each video the game asks for, whether the
#     file was found, and how many frames it showed (cl_cin.cpp is vendored).
#   - CGSPLIT: cgame's frame by part in the log (cg_view.cpp is vendored).
#   - GAMESPLIT: game frame by entity class in the log (g_main.cpp is vendored).
#   - DENSEFETCH: renderer batches copy their vertices in order, no remap.
#   - BYTECOLOR: vertex colours go to the GPU as bytes (32-byte vertices, was 44).
# M5B56 (61.0.0) = M5B55 (all of it, below) + (Dec 22):
#   - STATICLEAN: merged scenery skips the normal turn and unused colours.
# M5B55 (60.0.0) = M5B54 (all of it) + deep frame rate round (Dec 22):
#   - STATICMERGE: static scenery models (misc_model_static trees, rocks,
#     grass: 270 in yavin1b) that share a shader now draw as one batch in
#     world space instead of one batch per model per shader (~380 of the
#     ~400 batches a frame in Nate's M5B52 yavin1b log). Each model keeps
#     its own lighting, worked out with the engine's own sums. r_jkStaticMerge 0
#     turns it off.
#   - FILESUSED: the game writes sdmc:/jka/files-used.txt, every pk3 file it
#     opened, so tools/make-gate-pk3.ps1 can copy an exact set.
#   - TEXUNIT: a texture unit is bound only when its texture changes and
#     switched off when the draw does not sample it. citro3d kept unit 1
#     on (fetching a lightmap) after the first two-texture draw of every
#     frame and cleared the GPU texture cache at every bind; any texture
#     upload still re-binds. TEV stages re-sent only when they change.
# M5B54 (59.0.0) = M5B53 (all of it) + frame rate work from Nate's M5B52 log
#   (in game ~110 ms a frame: CPU ~53 ms then GPU ~58 ms, never together):
#   - LATEBEGIN: WIN_Present no longer waits for the GPU at once; the next
#     frame opens at the first draw, clear, ring reservation or texture
#     change, so game logic and scene building overlap the GPU.
#   - ETCORDER: the ETC1 encoder tries the 5 modifier tables nearest each
#     subblock's spread, nearest first (PC test on frames of Nate's videos:
#     encode time -32%, RMSE 3.097 -> 3.101). ETC1 was 44 s of yavin1's load.
#   - JPGFAST: libjpeg fast IDCT + plain chroma upsampling.
#   - NOVSYNCWAIT: frame open skips the extra VBlank wait when frames are
#     slower than 60 fps (the swap itself still happens in VBlank).
# M5B53 (58.0.0) = M5B52 + fixes from Nate's M5B52 hardware run and videos
#   (Dec 21: ~8.5 min in yavin1, no crash):
#   - CLEARORDER: a clear issued after draws in the same frame now
#     submits those draws first (C3D_FrameSplit). citro3d clears are GX
#     memory fills that otherwise ran before every draw of the frame, so
#     the main view's depth clear after the sky-portal scene was lost and
#     the portal's distant mountains covered the world as pale humps.
#     The GX queue (32 entries) is guarded: at 24 a clear runs the queue.
#   - QUIETDIAG: "M<digit>..." diagnostic lines go to the SD log only, no
#     longer to the console notify area over the game screen.
#   - PARKEXIT: after a close from HOME the main thread logs once and ends
#     the process after 2 s if the client is stuck in a GPU wait (M5B52
#     logged 4,324 lines over 43 s).
#   - B-CROUCH: in game B held = crouch (START is the pause menu); menus
#     keep B = back. BINDS log line shows each button's bind at boot.
# M5B52 (57.0.0) = M5B51 + fixes from Nate's M5B51 hardware run (Dec 21):
#   Luma crash in the yavin1 cutscene (crash_dump_00000052: svcBreak from
#   libctru GPUCMD_Add = the GPU command list was full).
#   - CMDBUF: command list 512 KB (was citro3d's 256 KB default) and each
#     submit sends the list early (NOPRESENT ring flush) when under 32 KB
#     is left, so a heavy frame can no longer overflow it.
#   - LOWSPEC (Nate: an old PC game need not run at top settings): boot
#     sets r_subdivisions 12, r_detailtextures 0, r_dynamiclight 0,
#     r_surfaceSprites 0, r_flares 0, cg_marks 0 (music untouched).
#   - SCENECENSUS: every 200 frames the log counts what the 3D scene drew
#     (sky, sky portal, models, blended, alpha-tested, missing shaders or
#     textures) to find the cutscene's missing layer.
# M5B51 (56.0.0) = M5B50 + ETCART: big opaque single-level art loaded from
#   files (loading screens, menu/sky art) stored ETC1 instead of RGB565 when
#   the round-trip quality gate passes, and the CPU copies of all static file
#   textures released from main memory after the GPU build.
# M5B50 (55.0.0) = M5B49 54.0.1 (all of it, see below) + BIGREAD (pk3 data
#   read in requests of up to 128 KB instead of 16 KB) + a UI pool usage
#   report after each menu load. The M5B49 grep checks still apply.
# M5B49 (54.0.1 after the Dec 21 review; 54.0.0 was the first send) = M5B48 + fixes from Nate's M5B48 hardware log (Dec 21): yavin1b
#   loaded and played ~12 s, then the console went to HOME with no crash
#   screen; cutscene models flashed.
#   - NOPRESENT: a mid-frame geometry ring wrap no longer shows the
#     half-drawn frame on screen (the model flashing), and no longer
#     waits for a VBlank; index ring 3x larger so wraps are rare.
#   - SNDCAP: loaded sound data capped at 10 MB (engine LRU, reload on
#     demand); yavin1b held 19 MB and main memory ran dry in play.
#   - NEWFALLBACK: C++ new falls back to the zone / linear memory
#     instead of throwing when main memory is full.
#   - LASTWORDS + NDEBUG: abort/terminate/exit write a final log line;
#     engine asserts compiled out as in retail builds.
# M5B48 history follows.
# M5B48 = M5B43 whole (see build-m5-43.sh, build-m5-42.sh) + fixes from
# Nate's M5B43 hardware log (Dec 17):
#   SDFILE: the texture cache reads and writes through the FS service
#   directly (source/jk_sdfile.cpp): one open, a few whole writes, one
#   close. M5B43's stdio path moved the SD card 1 KiB at a time
#   (~45 KB/s, 12 s per 512x512 texture), so the menu load ran 4+ min
#   on a screen parked at 72% and the run was ended there.
#   WRITEBUDGET: saving stops for the session after 45 s of SD time.
#   Cache files are sealed by a last 4-byte magic write (no .tmp/rename).
#   HEAPFIX: libctru caps the main heap at 96 MiB (HEAP_AREA_SIZE), so
#   M5B41's main 99 and M5B42's main 105 were silently 96 and the linear
#   MiB they gave up were simply lost (M5B43 log: main=96 linear=39).
#   Linear goes back to 48 MiB (+9 MiB of texture room vs M5B43, +3 vs
#   M5B41); main is declared at its real 96.
#   VER 50176 = 49.0.0. SD unchanged; sdmc:/jka/cache may be deleted.
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OJ=$HOME/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

VARIANT=${VARIANT:-ship}
LAYEREXTRA=''
case "$VARIANT" in
  previewclip) LAYEREXTRA='-DJK_GATE_PREVIEWCLIP' ;;
esac

echo "=== gl-layer (JKA_GL_FLIP_UPLOAD_ROWS=1 $LAYEREXTRA) ==="
make -C gl-layer clean >/dev/null
make -C gl-layer -j2 JKA_GL_EXTRA_CFLAGS="-DJKA_GL_FLIP_UPLOAD_ROWS=1 $LAYEREXTRA"

echo "=== m4 tree links (upstream dirs/files the engine includes) ==="
M4=m4
mkdir -p $M4/code/client $M4/code/qcommon $M4/code/server $M4/code/ui $M4/code/game $M4/code/ghoul2 $M4/code/mp3code $M4/code/cgame $M4/code/icarus $M4/code/Ratl $M4/code/Ravl $M4/code/Rufl $M4/sharedsys $M4/sharedq $M4/safeq $M4/minizip $M4/generated/qcommon
link() { [ -e "$2" ] || [ -L "$2" ] || ln -s "$1" "$2"; }
for f in $OJ/code/client/*; do b=$(basename $f); [ "$b" = cl_main.cpp ] || [ "$b" = cl_cgame.cpp ] || [ "$b" = cl_cin.cpp ] || link $f $M4/code/client/$b; done
for f in $OJ/code/qcommon/*; do b=$(basename $f); [ "$b" = common.cpp ] || [ "$b" = hstring.cpp ] || [ "$b" = files.cpp ] || [ "$b" = ojk_saved_game.cpp ] || link $f $M4/code/qcommon/$b; done
link $OJ/code/qcommon/safe $M4/code/qcommon/safe
for f in $OJ/code/server/*; do b=$(basename $f); [ "$b" = sv_main.cpp ] || [ "$b" = sv_world.cpp ] || link $f $M4/code/server/$b; done
for f in $OJ/code/ui/*; do link $f $M4/code/ui/$(basename $f); done
for f in $OJ/code/game/*.h $OJ/code/game/*.cpp; do b=$(basename $f); [ "$b" = g_vehicleLoad.cpp ] || link $f $M4/code/game/$b; done
for f in $OJ/code/ghoul2/*; do link $f $M4/code/ghoul2/$(basename $f); done
for f in $OJ/code/mp3code/*; do link $f $M4/code/mp3code/$(basename $f); done
for f in $OJ/code/cgame/*; do b=$(basename $f); [ "$b" = FxSystem.cpp ] || link $f $M4/code/cgame/$b; done
[ -L $M4/code/game/g_headers.h ] && rm $M4/code/game/g_headers.h
[ -e $M4/code/game/g_headers.h ] || cp $OJ/codeJK2/game/g_headers.h $M4/code/game/g_headers.h
for f in $OJ/code/icarus/*; do link $f $M4/code/icarus/$(basename $f); done
for f in $OJ/code/Ratl/*; do link $f $M4/code/Ratl/$(basename $f); done
for f in $OJ/code/Ravl/*; do link $f $M4/code/Ravl/$(basename $f); done
for f in $OJ/code/Rufl/*; do link $f $M4/code/Rufl/$(basename $f); done
link $OJ/code/shared $M4/code/shared
if [ -L $M4/rd-common ]; then rm $M4/rd-common; fi
mkdir -p $M4/rd-common
for f in $OJ/code/rd-common/*; do b=$(basename $f); [ "$b" = tr_image_png.cpp ] || link $f $M4/rd-common/$b; done
[ -f $M4/rd-common/tr_image_png.cpp ] || { echo "MISSING vendored rd-common/tr_image_png.cpp (JK M5 rung 2)"; exit 1; }
for v in rd-common/tr_image_jpg.cpp rd-common/tr_image_tga.cpp code/client/snd_mem.cpp; do [ -f $M4/$v ] && [ ! -L $M4/$v ] || { echo "$v must be the vendored M5B42+ copy"; exit 1; }; done
grep -q 'jkaGLTexImageCached' gl-layer/src/gl_texture.c || { echo "gl-layer lacks the M5B43 TEXCACHE entry points"; exit 1; }
grep -q 'JK_SdWriteParts' $M4/source/jk_sdfile.cpp || { echo "m4 lacks the M5B48 SDFILE helpers"; exit 1; }
grep -q 'JK_SdWriteParts' $M4/rd-vanilla/tr_image.cpp || { echo "tr_image.cpp lacks the M5B48 SDFILE cache I/O"; exit 1; }
grep -q 'wrap=jpeg_get_small' $M4/Makefile || { echo "Makefile lacks the M5B42 JPEGZONE --wrap flags"; exit 1; }
grep -q 'fsigned-char' $M4/Makefile || { echo "Makefile lacks the M5B48 -fsigned-char fix"; exit 1; }
grep -q 'JK M5B45: never index cg_entities' $M4/code/cgame/FxScheduler.cpp || { echo "FxScheduler.cpp lacks the M5B48 guard"; exit 1; }
grep -q 'M5B46 BSPGROW' $M4/code/qcommon/z_memman_pc.cpp || { echo "z_memman_pc.cpp lacks the M5B48 fixes"; exit 1; }
grep -q 'M5B47 BSPDROP' $M4/rd-vanilla/tr_bsp.cpp && [ ! -L $M4/rd-vanilla/tr_bsp.cpp ] || { echo "tr_bsp.cpp must be the vendored M5B48 copy"; exit 1; }
grep -q 'M5B47 SNDFLUSH' $M4/code/client/cl_main.cpp || { echo "cl_main.cpp lacks the M5B48 sound flush"; exit 1; }
grep -q 'JK_BspSplitLoad' $M4/code/qcommon/cm_load.cpp && [ ! -L $M4/code/qcommon/cm_load.cpp ] && [ -f $M4/source/jk_bspsplit.cpp ] || { echo "cm_load.cpp must be the vendored M5B48 BSPSPLIT copy"; exit 1; }
grep -q 'M5B49 NOPRESENT' gl-layer/src/gl_core.c || { echo "gl_core.c lacks the M5B49 ring flush fix"; exit 1; }
grep -q 'M5B49 SNDCAP' $M4/code/client/snd_dma.cpp || { echo "snd_dma.cpp lacks the M5B49 sound cap"; exit 1; }
grep -q 'DNDEBUG' $M4/Makefile || { echo "Makefile lacks the M5B49 NDEBUG"; exit 1; }
[ -f $M4/source/jk_lastwords.cpp ] || { echo "m4 lacks jk_lastwords.cpp (M5B49)"; exit 1; }
grep -q 'M5B50 BIGREAD' $M4/minizip/unzip.c || { echo "unzip.c lacks the M5B50 BIGREAD"; exit 1; }
grep -q 'M5B51 ETCART' gl-layer/src/gl_texture.c && grep -q 'jkaGLSetStaticArtHint' $M4/rd-vanilla/tr_image.cpp || { echo "M5B51 ETCART missing"; exit 1; }
grep -q 'M5B52 CMDBUF flush' gl-layer/src/gl_core.c && grep -q 'C3D_Init(JKA_CMDBUF_BYTES)' gl-layer/src/gl_core.c || { echo "gl_core.c lacks the M5B52 CMDBUF fix"; exit 1; }
grep -q 'M5B52 LOWSPEC' $M4/platform3ds/client_boot.cpp || { echo "client_boot.cpp lacks the M5B52 LOWSPEC settings"; exit 1; }
grep -q 'M5B54 LATEBEGIN' gl-layer/src/gl_core.c && grep -q 'M5B54 LATEBEGIN' gl-layer/src/gl_texture.c || { echo "gl-layer lacks the M5B54 LATEBEGIN"; exit 1; }
grep -q 'M5B54 ETCORDER' gl-layer/src/etc1_codec.c || { echo "etc1_codec.c lacks the M5B54 ETCORDER"; exit 1; }
grep -q 'M5B54 JPGFAST' $M4/rd-common/tr_image_jpg.cpp || { echo "tr_image_jpg.cpp lacks the M5B54 JPGFAST"; exit 1; }
grep -q 'M5B54 NOVSYNCWAIT' gl-layer/src/gl_core.c || { echo "gl_core.c lacks the M5B54 NOVSYNCWAIT"; exit 1; }
grep -q 'M5B53 CLEARORDER' gl-layer/src/gl_core.c || { echo "gl_core.c lacks the M5B53 CLEARORDER fix"; exit 1; }
grep -q 'M5B53 QUIETDIAG' $M4/code/qcommon/common.cpp || { echo "common.cpp lacks the M5B53 QUIETDIAG"; exit 1; }
grep -q 'M5B53 PARKEXIT' $M4/source/main.cpp || { echo "main.cpp lacks the M5B53 PARKEXIT"; exit 1; }
grep -q 'M5B63 OPTFLAGS' $M4/Makefile && grep -q 'M5B64 SAVEWRITE' $M4/code/qcommon/ojk_saved_game.cpp && grep -q 'M5B63 SAVEPARTS' $M4/code/game/g_savegame.cpp && [ ! -L $M4/code/game/g_savegame.cpp ] && grep -q 'M5B63 WORLDCACHE' m2/rd-vanilla/tr_surface.cpp && grep -q 'JK_WcReset' $M4/rd-vanilla/tr_bsp.cpp && grep -q 'O3 -fno-math-errno' gl-layer/Makefile && grep -q 'M5B63 MIPS' gl-layer/src/gl_texture.c && grep -q 'jkaEtc1EncodeLevelTiledFast' gl-layer/src/etc1_codec.c && grep -q 'jkaGLMipArm' $M4/platform3ds/client_boot.cpp && grep -q 'M5B63 G2TEX' m2/rd-vanilla/tr_ghoul2.cpp && grep -q 'M5B62 VRAMTEX' gl-layer/src/gl_texture.c && grep -q 'jkaGLVramArm' $M4/platform3ds/client_boot.cpp && grep -q 'M5B61 LAYOUT' $M4/platform3ds/sys_3ds_input.cpp && grep -q 'M5B61 AIM' $M4/platform3ds/sys_3ds_input.cpp && grep -q 'IN_JkPadTake' $M4/code/client/cl_input.cpp && [ ! -L $M4/code/client/cl_input.cpp ] || { echo "M5B61 LAYOUT/AIM/MOVE missing (cl_input.cpp must be the vendored copy)"; exit 1; }
grep -q 'M5B66 SNDKEEP' $M4/code/client/snd_mem.cpp && grep -q 'M5B66 SNDROOM' $M4/code/client/snd_dma.cpp && grep -q 'M5B66 SNDRING' $M4/platform3ds/sys_3ds_sound.cpp && grep -q 'M5B66 ZIPREWIND' $M4/minizip/unzip.c && grep -q 'M5B66 ZIPREWIND' $M4/code/qcommon/files.cpp && grep -q 'M5B66 BTMFAST' $M4/platform3ds/jk_btm.cpp && grep -q 'M5B66 SAVELIST' $M4/code/server/sv_savegame.cpp && grep -q 'M5B66 SWIZFAST' gl-layer/src/gl_texture.c || { echo "M5B66 BTMFAST missing"; exit 1; }
grep -q 'M5B65 HEAPROOM' $M4/source/main.cpp && grep -q 'M5B65 SAVEBUILD' $M4/code/qcommon/ojk_saved_game.cpp && grep -q 'M5B65 SEGBOX' $M4/code/qcommon/cm_trace.cpp && grep -q 'M5B65 LEAFBOX' $M4/code/qcommon/cm_trace.cpp && grep -q 'M5B65 SEGBOX' $M4/code/server/sv_world.cpp && grep -q 'M5B65 UITEXT' $M4/code/qcommon/files.cpp && grep -q 'JK_UiTextReport' $M4/code/ui/ui_main.cpp || { echo "M5B65 SEGBOX missing"; exit 1; }
grep -q 'M5B64 SNDALIGN' $M4/code/client/snd_mem.cpp && grep -q 'M5B64 SNDALIGN' $M4/source/jk_sdfile.cpp && grep -q 'M5B64 DEFIMG' m2/rd-vanilla/tr_shade.cpp && grep -q 'JK_SaveWriterWait' $M4/code/qcommon/files.cpp || { echo "M5B64 SNDALIGN/DEFIMG/SAVEWRITE missing"; exit 1; }
grep -q 'M5B52 SCENECENSUS' m2/rd-vanilla/tr_shade.cpp || { echo "tr_shade.cpp lacks the M5B52 SCENECENSUS"; exit 1; }
grep -q 'M5B55 STATICMERGE' m2/rd-vanilla/tr_backend.cpp && grep -q 'M5B55 STATICMERGE' m2/rd-vanilla/tr_surface.cpp && grep -q 'M5B55 STATICMERGE' m2/rd-vanilla/tr_main.cpp && grep -q 'jkStaticLit' m2/rd-vanilla/tr_shade.cpp || { echo "rd-vanilla lacks the M5B55 STATICMERGE"; exit 1; }
grep -q 'JK_ShaderSpriteMergeOK' m2/rd-vanilla/tr_backend.cpp && grep -q 'jkSpriteState' m2/rd-vanilla/tr_local.h || { echo "rd-vanilla lacks the M5B55 SPRITEMERGE"; exit 1; }
grep -q 'M5B57 BYTECOLOR' gl-layer/shader/vshader.pica && grep -q 'GPU_UNSIGNED_BYTE, 4)' gl-layer/src/gl_core.c || { echo "gl-layer lacks the M5B57 BYTECOLOR"; exit 1; }
grep -q 'JK_FS_FileExistsQuick' $M4/code/qcommon/files.cpp && grep -q 'M5B58 QUICKEXISTS' $M4/code/ui/ui_main.cpp || { echo "m4 lacks the M5B58 QUICKEXISTS"; exit 1; }
grep -q 'M5B59 EARLYKICK' gl-layer/src/gl_core.c && grep -q 'r_jkEarlyKick' m2/rd-vanilla/tr_cmds.cpp || { echo "M5B59 EARLYKICK missing"; exit 1; }
grep -q 'M5B59 TEXPACK' $M4/rd-vanilla/tr_image.cpp && grep -q 'JK_SdReplace' $M4/source/jk_sdfile.cpp && grep -q 'jkaGLTexImageCachedRead' gl-layer/src/gl_texture.c || { echo "M5B59 TEXPACK missing"; exit 1; }
grep -q 'M5B59 SNDPACK' $M4/code/client/snd_mem.cpp && grep -q 'JK_SndPackSave' $M4/code/client/cl_cgame.cpp && grep -q 'M5B59 WRITEBUF' $M4/code/qcommon/files.cpp || { echo "M5B59 SNDPACK/WRITEBUF missing"; exit 1; }
grep -q 'M5B60 MUSICAHEAD' $M4/code/client/cl_mp3.cpp && grep -q 'S_JkMusicAheadPass' $M4/code/client/snd_dma.cpp && grep -q 'M5B60 SNDSPLIT' $M4/code/client/snd_dma.cpp || { echo "M5B60 MUSICAHEAD/SNDSPLIT missing"; exit 1; }
grep -q 'M5B57 DENSEFETCH' gl-layer/src/gl_draw.c || { echo "gl_draw.c lacks the M5B57 DENSEFETCH"; exit 1; }
grep -q 'M5B56 STATICLEAN' m2/rd-vanilla/tr_surface.cpp || { echo "tr_surface.cpp lacks the M5B56 STATICLEAN"; exit 1; }
[ -f $M4/code/game/g_main.cpp ] && [ ! -L $M4/code/game/g_main.cpp ] && grep -q 'M5B57 GAMESPLIT' $M4/code/game/g_main.cpp || { echo "g_main.cpp must be the vendored M5B57 GAMESPLIT copy"; exit 1; }
[ -f $M4/code/cgame/cg_view.cpp ] && [ ! -L $M4/code/cgame/cg_view.cpp ] && grep -q 'M5B57 CGSPLIT' $M4/code/cgame/cg_view.cpp || { echo "cg_view.cpp must be the vendored M5B57 CGSPLIT copy"; exit 1; }
[ -f $M4/code/client/cl_cin.cpp ] && [ ! -L $M4/code/client/cl_cin.cpp ] && grep -q 'M5B57 CINLOG' $M4/code/client/cl_cin.cpp || { echo "cl_cin.cpp must be the vendored M5B57 CINLOG copy"; exit 1; }
grep -q 'M5B55 CLSPLIT' $M4/code/client/cl_main.cpp && grep -q 'M5B55 CLSPLIT' $M4/platform3ds/client_boot.cpp || { echo "m4 lacks the M5B55 CLSPLIT timers"; exit 1; }
grep -q 'M5B55 TEXUNIT' gl-layer/src/gl_core.c && grep -q 'jkaTexUploadGen++' gl-layer/src/gl_texture.c || { echo "gl-layer lacks the M5B55 TEXUNIT"; exit 1; }
grep -q 'JK_NoteUsedFile' $M4/code/qcommon/files.cpp && grep -q 'JK_SaveUsedFiles' $M4/platform3ds/client_boot.cpp || { echo "m4 lacks the M5B55 FILESUSED list"; exit 1; }
grep -q 'M5B60 LOGWRITER' $M4/source/harness_log.cpp || { echo "harness_log.cpp lacks the M5B60 LOGWRITER"; exit 1; }
grep -q 'M5B60 STICKTURN' $M4/platform3ds/sys_3ds_input.cpp || { echo "sys_3ds_input.cpp lacks the M5B60 STICKTURN"; exit 1; }
grep -q 'unzDupOpen' $M4/minizip/unzip.c && grep -q 'M5B60 UNZDUP' $M4/code/qcommon/files.cpp || { echo "m4 lacks the M5B60 UNZDUP"; exit 1; }
grep -q 'M5B60 MUSICREWIND' $M4/code/client/snd_dma.cpp || { echo "snd_dma.cpp lacks the M5B60 MUSICREWIND"; exit 1; }
grep -q 'M5B60 SLOWFRAME' $M4/platform3ds/client_boot.cpp || { echo "client_boot.cpp lacks the M5B60 SLOWFRAME"; exit 1; }
grep -q 'M5B61 HANGWATCH' $M4/source/main.cpp && grep -q 'HLogLineCount' $M4/source/harness_log.cpp || { echo "M5B61 HANGWATCH missing"; exit 1; }
grep -q 'M5B61 SDBATCH' $M4/source/jk_sdfile.cpp && grep -q 'M5B61 TPSPREAD' $M4/rd-vanilla/tr_image.cpp || { echo "M5B61 SDBATCH/TPSPREAD missing"; exit 1; }
grep -q 'JK_SegMayHitSurface' m2/rd-vanilla/G2_misc.cpp && grep -q 'cm_jkPatchBox' $M4/code/qcommon/cm_trace.cpp && [ ! -L $M4/code/qcommon/cm_trace.cpp ] || { echo "M5B61 SURFBOX/PATCHBOX missing"; exit 1; }
grep -q 'M5B60 MKDIRCACHE' $M4/platform3ds/sys_3ds.cpp || { echo "sys_3ds.cpp lacks the M5B60 MKDIRCACHE"; exit 1; }
[ -f $M4/code/server/sv_savegame.cpp ] && [ ! -L $M4/code/server/sv_savegame.cpp ] && grep -q 'M5B60 SLOWFRAME' $M4/code/server/sv_savegame.cpp || { echo "sv_savegame.cpp must be the vendored M5B60 copy"; exit 1; }
[ -f $M4/code/ui/ui_shared.cpp ] && [ ! -L $M4/code/ui/ui_shared.cpp ] && grep -q 'M5B60 UIPARSEPROF' $M4/code/ui/ui_shared.cpp || { echo "ui_shared.cpp must be the vendored M5B60 copy"; exit 1; }
if [ -L $M4/rd-vanilla ]; then rm $M4/rd-vanilla; fi
mkdir -p $M4/rd-vanilla
for f in $PWD/m2/rd-vanilla/*; do b=$(basename $f); case "$b" in tr_image.cpp|tr_model.cpp|tr_bsp.cpp) : ;; *) link $f $M4/rd-vanilla/$b;; esac; done
[ -f $M4/rd-vanilla/tr_image.cpp ] || { echo "MISSING vendored rd-vanilla/tr_image.cpp (JK M5 rung 2)"; exit 1; }
[ -f $M4/rd-vanilla/tr_model.cpp ] || { echo "MISSING vendored rd-vanilla/tr_model.cpp (JK M5 rung 2)"; exit 1; }
link $OJ/shared/sys/sys_event.cpp $M4/sharedsys/sys_event.cpp
link $OJ/shared/sys/con_log.cpp $M4/sharedsys/con_log.cpp
link $OJ/shared/sys/snapvector.cpp $M4/sharedsys/snapvector.cpp
link $OJ/shared/qcommon/q_math.c $M4/sharedq/q_math.c
link $OJ/shared/qcommon/q_string.c $M4/sharedq/q_string.c
link $OJ/shared/qcommon/q_color.c $M4/sharedq/q_color.c
link $OJ/shared/qcommon/safe/string.cpp $M4/safeq/string.cpp
link $OJ/shared/qcommon/safe/files.cpp $M4/safeq/ojk_safe_files.cpp
for f in $OJ/shared/qcommon/safe/*.h; do link $f $M4/safeq/$(basename $f); done
link $OJ/lib/minizip/ioapi.c $M4/minizip/ioapi.c
link $OJ/lib/minizip/unzip.c $M4/minizip/unzip.c
[ -L $M4/minizip/unzip.c ] && { echo "unzip.c must be the vendored M5B41 copy"; exit 1; }
[ -f $M4/generated/qcommon/q_version.h ] || printf '/* generated stand-in for the cmake-configured q_version.h (M4 build) */\n#ifndef Q_VERSION_H\n#define Q_VERSION_H\n#define GIT_TAG "vUNKNOWN-m4"\n#endif\n' > $M4/generated/qcommon/q_version.h
[ -f $M4/icon.png ] || [ ! -f m2/icon.png ] || cp m2/icon.png $M4/icon.png

# TAG and VER are the single source of truth — the
# -DBUILD_TAG define (which drives the log filename, the log
# header and the bottom-screen status) and the makerom -ver
# stamp both derive from these two lines, so they can never
# drift apart. VER is the MAJOR-field stamp: 20.0.0 = 20 << 10.
TAG=M5B66
VER=64518   # 63.0.2: the major field stops at 63 and this makerom drops the minor field, but the micro field (4 bits) is kept, so M5B61 = 63.0.1 is above M5B58-60's 63.0.0 and a console shows the newer version
M5BOOTDEF=''
JKZDEF=''
JKWITDEF=''
JKBTMDEF=''
JKUIDEF=''
case "$VARIANT" in
  ship)     JKWITDEF='-DJK_WITNESS=0' ;;
  splitoff) TAG=M5B66S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B66C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  previewclip) TAG=M5B66PV ;;
  arenachurn) TAG=M5B66G; JKZDEF='-DJK_GATE_ARENACHURN' ;;
  btmframe) TAG=M5B66F; JKBTMDEF='-DJK_GATE_BTM_EVERYFRAME' ;;
  uiprobe) TAG=M5B66U; JKUIDEF='-DJK_GATE_UIPROBE' ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census|previewclip|arenachurn|btmframe|uiprobe)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48 -DJK_CTRU_MAIN_HEAP_MB=96"
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 19 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF" JKWITDEF="$JKWITDEF" JKBTMDEF="$JKBTMDEF" JKUIDEF="$JKUIDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
# M5B61: the HOME menu title carries the build tag. Same icon picture as
# programme-support/icons/smdh/jk.icn (smdhtool from m4/icon.png with the old
# strings gives that file byte for byte); only the text changes.
/opt/devkitpro/tools/bin/smdhtool --create "Jedi Academy 3DS $TAG" "OpenJK port (BYO data) - build $TAG" "unowncollectables" m4/icon.png dist/$tag.icn || exit 1
echo "icon: dist/$tag.icn titled \"Jedi Academy 3DS $TAG\" (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
