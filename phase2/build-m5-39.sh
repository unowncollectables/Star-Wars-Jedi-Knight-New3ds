# Builds the JK M5B39 SHIP build (tag M5B39) on the base tree.
# M5B39 = M5B38 whole + load-time cuts from the M5B37 hardware stamps
# (Nathan, Dec 15: "Yes, keep going").
#   PK3READ: minizip streams wrapped (m4/minizip/ioapi.c, vendored): the
#   FILE is unbuffered, reads >= 8 KB go to the card in one read, small
#   reads come from a 32 KB read-ahead window. Newlib's ~1 KB default
#   buffer made every 16 KB unzip read ~16 card reads (~0.8 MB/s seen).
#   MODELKEEP: MODELDUMP keeps model binaries that pin no libc (the
#   BIGSLOT humanoid GLA, hunk-arena GLMs) across the menu-to-map change;
#   models the new map never registers are freed at its LevelLoadEnd.
#   GLMHUNK cap 10 -> 11.5 MiB to hold the survivors.
#   VER 45056 = 44.0.0. SD unchanged.
#
# --- M5B38 header follows ---
# Builds the JK M5B38 SHIP build (tag M5B38) on the base tree.
# M5B38 = M5B37 whole + the M5B37 hardware crash fix (Nathan, Dec 15).
#   JPEGFIX: libjpeg errors jump back and skip the image (setjmp) instead
#   of returning into a destroyed decoder (data abort in read_markers);
#   at most 2 warning lines per image; 256+ warnings abandon the file.
#   PNGMEM: libpng's own buffers come from the zone as TAG_TEMP_PNG
#   (PNG arena first), not straight from libc.
#   MAPGLACLAIM: per-map GLA slot carved claim-sized (was 11 MiB flat),
#   freeing ~9 MB of linear for the music arena and textures.
#   LOADSTEP: renderer / sound / UI / cgame init timed and stamped;
#   LOADPROF also printed after cgame init and on a Sys_Error exit.
#   VER 44032 = 43.0.0. SD unchanged.
#
# --- M5B37 header follows ---
# Builds the JK M5B37 SHIP build (tag M5B37) on the base tree.
# M5B37 = M5B36 whole + load-time work (Nathan, Dec 15: "dramatically
# improve the load times ... before I test"). See m5-37-impl.md.
#   LOGQUIET: SD log and witness log buffered, card writes every 2-3 s
#   (urgent lines still flush at once).
#   LOOSEGATE: failed loose-file lookups on sdmc:/jka/base skipped.
#   TEXSUBCHK cadence fixed (was hashing on every panel transfer).
#   Bottom panel pump 250 -> 500 ms.
#   LOADPROF: per-phase load timers printed at MAP REACHED / death.
#   VER 43008 = 42.0.0. SD unchanged.
#
# --- M5B36 header follows ---
# Builds the JK M5B36 SHIP build (tag M5B36) on the base tree.
# M5B36 = M5B35 whole + two fixes from the M5B35 hardware run
# (map parse completed; load died ~4m20s in, in sound
# registration). See m5-36-impl.md.
#   SPILL: a zone claim libc cannot place borrows idle hunk /
#   png / workspace arena backing (each keeps a reserve)
#   before the freeup ladder runs (z_memman_pc.cpp).
#   BTMNOW: a dropped bottom-panel TexSub is re-uploaded in
#   the same transfer, not the next (jk_btm.cpp).
#   VER 41984 = 41.0.0. SD unchanged.
#
# --- M5B35 header follows ---
# Builds the JK M5B35 SHIP build (tag M5B35) on the base tree.
# M5B35 = M5B34 whole + ONE fix for the hunk death the M5B34
# hardware run showed (Nathan, Dec 13: menus all good, load
# died mid world parse). See m5-35-impl.md.
#   THE DEATH: Z_Malloc 1,337,600 B TAG_HUNKALLOC (the
#     R_LoadNodesAndLeafs claim) with hunk free 1,287,552
#     (50,048 B short) and no pool hole for the libc route.
#   PLANESHALF (m2/rd-vanilla/tr_bsp.cpp): R_LoadPlanes
#     allocates count planes, not count*2 (upstream fills and
#     indexes only count). -2,434,760 B of hunk on yavin1.
#   HUNK 18 -> 20 MiB (m4/code/qcommon/z_memman_pc.cpp):
#     headroom for visibility + light grid after the nodes.
#   NOTHING ELSE MOVES. VER 40960 = 40.0.0. SD unchanged.
#
# Builds the JK M5B34 SHIP build (tag M5B34) on the base tree.
# M5B34 = M5B33 whole + LOAD SPEED (Nathan's standing call:
# faster loading is a priority). Built in the cloud with a
# devkitARM (gcc 16.1.0) built from devkitPro's own GitHub
# sources; see m5-34-impl.md.
#   ETCSPLIT (gl-layer/src/etc1_codec.c): levels of >= 1024
#     blocks encode on two cores, top half on the caller, bottom
#     half on a persistent worker on the census's proven core
#     (core 2 first, then 1). Output bytes identical to serial.
#   FASTSEL (etc1_codec.c): per-subblock modifier pick by exact
#     thresholds when no candidate clamps, exact search otherwise.
#     Host test set: RMSE equal or better on every image, 10-56%
#     fewer instructions (callgrind). -DJKA_ETC1_EXHAUSTIVE
#     restores the old search.
#   NOMIPCHAIN (m4/rd-vanilla/tr_image.cpp): no CPU mip chain
#     under a mipmap texture mode; since B31 every level >0 was
#     converted and then dropped at the GL layer door.
#   BUILD SCRIPT: link() also skips dangling links (re-runs no
#     longer die on m4/code/shared); the safe headers are linked
#     into m4/safeq so ojk_safe_files.cpp finds its "files.h".
#   NOTHING ELSE MOVES: every M5B33 memory decision (BSPSLOT
#     retention, 18 MiB hunk, B31 ladder/formats, deferred MUSIC
#     /MAPGLA carves, music reserve, SNDSLOT 24 MiB) is
#     byte-identical. VER 39936 = 39.0.0. SD unchanged.
#
# Builds the JK M5B33 SHIP build (tag M5B33) on the base tree.
# M5B33 = M5B32 whole + ONE fix for the load death the
# M5B32 Azahar gate exposed (m5b32-azahar-visual-gate.md):
# the hunk resize held (fallbacks=0) and textures held at
# 0 failures, but the load died EARLIER, on the BSPSLOT
# re-carve: the CM disk image (8,153,500 B) released
# mid-load, its backing returned to the pool under
# M5B18 SS2's return-at-release, and the renderer's
# re-read of maps/yavin1.bsp (8,153,501 B, TAG_FILESYS)
# then needed a fresh 8,388,608 B carve the fragmented
# pool refused (arena=98,816,000 of 100,663,296 B,
# 1,847,296 B of top left, fordblks=21,171,112 in 7,942
# blocks) -> Z_Malloc failure -> Sys_Error in LOADING.
# Diagnosis + the full >=1 MB claim enumeration:
# m5-33-impl.md.
#   THE FIX: JKBSPSlot_Release no longer returns the
#     backing. The release frees the block's contents
#     only; the claim-sized carve (8,388,608 B for
#     yavin1) is retained for the session and the
#     renderer's re-read — whenever the engine's cache
#     ditch makes it necessary, in any claim order —
#     re-serves from it with no malloc at all. This is
#     the shape every other slot in z_memman_pc.cpp
#     (BIGSLOT, FSSLOT, MAPGLA, IMAGESLOT) already has.
#     Growth past the retained take still mallocs the
#     new take first and frees the old backing only on
#     success. The arenachurn leg-7 assertions are
#     updated to the retention semantics (take retained
#     after release; a smaller claim re-serves from the
#     retained backing; the take never shrinks).
#   NOTHING ELSE MOVES: B32's hunk size (18 MiB), B31's
#     texture ladder/formats and deferred MUSIC (full
#     12 MiB) / MAPGLA carves, the music reserve, SNDSLOT
#     24 MiB, the panel fix, T1 accounting, FAILEDCOPY,
#     WSMUSIC/FSMOVE/LOGBATCH are all byte-identical
#     to M5B32.
# VER 38912 = 38.0.0. SD unchanged.
# Builds the JK M5B32 SHIP build (tag M5B32) on the base tree.
# M5B32 = M5B31 whole + ONE fix for the late-load allocation
# wall the M5B31 Azahar gate exposed (m5b31-azahar-visual-
# gate.md section 4): the gate's texture falsifier was
# answered completely (373 -> 0 TexInit failures) but the
# load died on Z_Malloc 4,869,520 B TAG_HUNKALLOC (the
# R_LoadPlanes claim) and, in the unwind, 2,047,732 B
# TAG_SND_DYNAMICMUSIC. Diagnosis + receipts: m5-32-impl.md.
#   THE FIX: JK_HUNK_ARENA_BYTES 13 MiB -> 18 MiB. The
#     planes claim was never container-servable at its
#     arrival point in ANY build (hunk live=11,314,068,
#     largest hole 2,297,096 at the claim, both gates);
#     it always rode a lucky libc hole, and M5B31's pool
#     had none (arena=97,255,424 of the 100,663,296 B
#     extent, fordblks=17,344,968 in 8,097 blocks). The
#     hunk region is this claim class's container (M5B7);
#     it is now sized to the measured whole-path need
#     (11,314,068 + 4,869,520 = 16,183,588 + overhead +
#     the 862,868 B post-planes serve). Eager process
#     carve, first in the eager set, as before.
#   NOTHING ELSE MOVES: B31's texture ladder/formats,
#     deferred MUSIC (full 12 MiB) / MAPGLA carves, the
#     music reserve (its arithmetic is documented in
#     z_memman_pc.cpp's M5B32 note — the four linear
#     carves total 57,671,680 B against 44,131,328 B of
#     usable linear free, so no carve order lands them
#     all pre-release; music's first serve is post-load
#     in every surviving run), SNDSLOT 24 MiB, the panel
#     fix, T1 accounting, FAILEDCOPY, WSMUSIC/FSMOVE/
#     LOGBATCH are all byte-identical to M5B31.
# VER 37888 = 37.0.0. SD unchanged.
# Builds the JK M5B31 SHIP build (tag M5B31) on the base tree.
# M5B31 = M5B30 whole + the texture round scoped in
# hardware-verdict-m5b30.md section 7 and priced by the
# M5B31 crew's eight lane reports (m5b31-lane1..8). Impl:
# m5-31-impl.md. The build's job: the texture wall comes
# down far enough that yavin1 reads as the place it is
# (B30 put Nate IN Yavin with a white, noise-textured
# world — 373 textures died on linearAlloc refusals in a
# window the boot carves had squeezed to LINEAR free=768).
#   ITEM 1 DEFERRED CARVES: the MUSIC arena (full 12 MiB,
#     NO shrink — lane 6 priced every shrink as unsafe)
#     and the MAPGLA slot (11 MiB) leave the eager set;
#     both carve at first serve and retry per claim, the
#     SNDSLOT pattern. Window gain +24,117,248 B. Landing
#     discipline: SNDSLOT/MAPGLA may only land while the
#     uncarved music arena still fits after them (the
#     reserve), so B30's 11,734,528 < 12,582,912 trap
#     cannot recur. SNDSLOT stays 24 MiB (B29 census floor
#     20,216,634 B; B30's 5.8 MB peak was a late-carve
#     artefact). Receipts: "M5B31 MUSIC arena carve
#     deferred" / "M5B19 MUSIC arena init OK ... M5B31
#     deferred carve landed at first serve, attempt N"
#     (necessarily before the first MUSIC serve line),
#     "M5B31 MAPGLA carve deferred", "M5B31 SNDSLOT carve
#     deferred ... reserving".
#   ITEM 2 T3 LADDER + FORMATS (gl_texture.c): R1 —
#     mipmapped builds allocate SINGLE-LEVEL only (the
#     maxLevel=0 pin means chains were stored but never
#     sampled; caller levels >0 drop at the door). ETC
#     refusal -> one ETC retry -> a genuinely smaller
#     resident (565/5551/RGBA4 by alpha class) instead of
#     the ~8x RGBA8 chain. Class C (NoMip) gains a ladder:
#     force-pack retry -> half-res retry. PACK16 alpha
#     threshold 512x512 -> 128x128 px with alpha-class
#     choice (graded -> RGBA4, two-level -> RGBA5551);
#     ETC escapes -> 565/5551 (alpha-gated). Receipts:
#     "jkaGL M5B31 LADDER ..." lines; PACK16 aggregate now
#     carries rgba5551= and the twolevel=/graded= census.
#   ITEM 3 PANEL FIX (lane 8, CONVICTED): panel texture
#     rebuilt at LOADING entry (fresh storage in the load
#     allocator epoch), the TexSub freeze arm exempts the
#     panel texture, a frozen panel sub counts as a drop.
#     Lane 8's diff was malformed and did not apply; its
#     three parts are implemented by hand to the same
#     spec (m5-31-impl.md). Receipt: "JKBTM panel tex
#     rebuilt at LOADING (old=.. new=..)".
#   ITEM 4 T1 ACCOUNTING (log-only): per-texture resident
#     cost in the layer's books, running total + high-
#     water, failure-time TEXCENSUS dump naming the 8
#     largest residents, a LINEAR release detector (the
#     ~30 MB boundary return, receipted not guessed), and
#     the aggregate ETC encode receipt at MAP REACHED
#     ("M5B31 ETCENCODE ... calls=.. ms=.. blocks=..").
#   ITEM 5 T2 RESIDENCY: investigated, NOT shipped — the
#     architecture cannot re-supply a texture at first bind
#     (proof in m5-31-impl.md: FAILEDCOPY frees the failed
#     copy at build; the renderer's only supply path is
#     R_CreateImage/Upload32 at registration). FAILEDCOPY
#     itself is byte-identical (lane 3: KEEP).
# VER 36864 = 36.0.0.
# M5B30 = M5B29 whole + Ghost's three targets from
# hardware-verdict-m5b29.md section 7 (the first Ghost build
# since the Claude hand-back; brief + impl: m5-30-impl.md):
#   T1 SNDSLOT: TAG_SND_RAWDATA >= 64 KiB routes to a
#     dedicated free-list arena (sixth JKArena, "snd")
#     carved 24 MiB from the LINEAR heap, DEFERRED to the
#     first routed claim and retried per claim (an eager
#     carve does not fit the post-carve linear free of
#     11,363,328 B; B29's run died on this tag's 3,578,112 B
#     cinematic request against 3,582,560 B free in 6,185
#     blocks). Receipts: "M5B30 SNDSLOT init OK" (linear
#     before/after + attempt), "carve deferred", census-size
#     serve/miss lines, M5ZARENA snd + SNDSLOT aggregate.
#   T2 FSMOVE: the remove+rename fallback's own outcome
#     (OK/FAILED + its errno) prints after every fire —
#     "M5B30 FSMOVE fallback outcome".
#   T3 PANEL: TEXSUBCHK gains a panel cadence (tex 1
#     registered by jk_btm; first 3 + every 30th panel sub
#     read back across the load/cinematic windows), the
#     panel's TexSub drop / full-re-upload events are
#     logged, and the JKBTM INGAME hook latches at the
#     first of CA_PRIMED/CA_CINEMATIC/CA_ACTIVE after a
#     load start (B29 never reached CA_ACTIVE, so the
#     panel never left LOADING). The body-noise FIX is
#     deliberately NOT in this build — T3 convicts the
#     seat first.
# VER 35840 = 35.0.0.
# M5B29 = M5B21 (M5B19 + MODELDUMP) + the bottom-screen pair:
#   WHITE FIX: jk_btm re-uploads its panel with TexSubImage2D after
#     the first upload (no per-transfer re-create in linear memory;
#     the re-create failing on a full linear heap was the white F2).
#   LOAD PUMP: every FS_ReadFile while LOADING presents the bottom
#     panel alone (<=4 Hz, jkaGL_PumpBottomOnly) with FILES n /
#     TIME m:ss / current file, so a minutes-long load visibly moves.
#   PACK16: NoMip (menu/creation/HUD) art is stored 16-bit at build --
#     opaque -> RGB565, >=512x512 with alpha -> RGBA4 -- halving the
#     12.8 MB of RGBA8 that overflowed the ~11 MB of linear left for
#     textures (77 failed inits before BEGIN = the white creation
#     screen). Music arena untouched (Nate's call). Opt-out:
#     -DJKA_GL_PACK16=0 in the gl-layer CFLAGS.
# Receipts: exit line "JKBTM ... loadpumps=<n>" (>0 after a load);
# no "texture 1: C3D_TexInit 512x256 failed" lines after boot;
# "jkaGL PACK16 rgb565=.. rgba4=.. saved=.." lines; far fewer
# "C3D_TexInit ... failed" lines before BEGIN than M5B21's 77.
# VER 34816 = 34.0.0. M5B29 = M5B25 + WSMUSIC (a large TEMP_WORKSPACE miss borrows the idle music arena: M5B25 finished the whole yavin1 load then died on the 7.16 MB cinematic_1.mp3 decode scratch; receipt "M5B29 WSMUSIC") + BOTTOMFLIP (bottom panel was vertically flipped on hardware).
#
# M5B29 = M5B18 whole (the ETC1 PACK-PIXIDX fix, the FSSLOT
# structural bracket, the F3/F4 input fixes, music Option A,
# the BSPSLOT deferral + claim-sized take, and the SS2
# boundary reset machinery, carried unchanged) PLUS the one
# scope correction the M5B18 Azahar visual gate priced
# (phase2/m5b18-azahar-visual-gate.md, decision space 1):
#   CORRECTED-SCOPE BOUNDARY RESET: the reset releases the
#      WORKSPACE ARENA ONLY. M5B18's gate run 3 convicted
#      the PNG half of SS2's scope -- the PNG arena is
#      load-bearing during the load (census peak grew
#      1,050,624 -> 2,099,200 B across the load leg), its
#      released backing's re-carve failed in the churned
#      pool, and the load died at a 2,097,152 B
#      TAG_TEMP_PNG claim. PNG now keeps its backing for
#      the whole load; the slot keeps return-at-release.
#      Expected yield: +13,631,488 B in two large blocks
#      against the 65,581 B contiguity death.
# Brief: phase2/m5b19-brief.md. Impl: phase2/m5-19-impl.md.
# Log is m5b19.log; bottom screen shows the tag.
#
# Gate twins (VARIANT=splitoff|census|previewclip|
# arenachurn|witneserrtest|btmframe) are diagnostic
# configurations only and NEVER ship. btmframe passes
# JKBTMDEF=-DJK_GATE_BTM_EVERYFRAME to jk_btm.o only.
# Configuration is the M5B3 ship configuration
# (JK_CTRU_LINEAR_HEAP_MB=48, JKZDEF empty in the ship
# build) so the gated code is the shipped code.
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) -- never increment. Version -ver 34816
# (24.0.0) per the standing MAJOR-field rule; the TMD is
# parsed back from the shipped CIA before delivery.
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
for f in $OJ/code/client/*; do b=$(basename $f); [ "$b" = cl_main.cpp ] || [ "$b" = cl_cgame.cpp ] || link $f $M4/code/client/$b; done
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
if [ -L $M4/rd-vanilla ]; then rm $M4/rd-vanilla; fi
mkdir -p $M4/rd-vanilla
for f in $PWD/m2/rd-vanilla/*; do b=$(basename $f); case "$b" in tr_image.cpp|tr_model.cpp) : ;; *) link $f $M4/rd-vanilla/$b;; esac; done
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
[ -f $M4/generated/qcommon/q_version.h ] || printf '/* generated stand-in for the cmake-configured q_version.h (M4 build) */\n#ifndef Q_VERSION_H\n#define Q_VERSION_H\n#define GIT_TAG "vUNKNOWN-m4"\n#endif\n' > $M4/generated/qcommon/q_version.h
[ -f $M4/icon.png ] || [ ! -f m2/icon.png ] || cp m2/icon.png $M4/icon.png

# TAG and VER are the single source of truth — the
# -DBUILD_TAG define (which drives the log filename, the log
# header and the bottom-screen status) and the makerom -ver
# stamp both derive from these two lines, so they can never
# drift apart. VER is the MAJOR-field stamp: 20.0.0 = 20 << 10.
TAG=M5B39
VER=45056
M5BOOTDEF=''
JKZDEF=''
JKWITDEF=''
JKBTMDEF=''
JKUIDEF=''
case "$VARIANT" in
  ship)     ;;
  splitoff) TAG=M5B39S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B39C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  previewclip) TAG=M5B39PV ;;
  arenachurn) TAG=M5B39G; JKZDEF='-DJK_GATE_ARENACHURN' ;;
  witneserrtest) TAG=M5B39W; JKWITDEF='-DJK_GATE_WITNESS_ERRNO' ;;
  btmframe) TAG=M5B39F; JKBTMDEF='-DJK_GATE_BTM_EVERYFRAME' ;;
  uiprobe) TAG=M5B39U; JKUIDEF='-DJK_GATE_UIPROBE' ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census|previewclip|arenachurn|witneserrtest|btmframe|uiprobe)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48"
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 19 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF" JKWITDEF="$JKWITDEF" JKBTMDEF="$JKBTMDEF" JKUIDEF="$JKUIDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
