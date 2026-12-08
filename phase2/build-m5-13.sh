#!/bin/bash
# Builds the JK M5B13 SHIP build (tag M5B13) on the base tree.
#
# M5B13 = M5B12 whole (MAPGLA serving the per-map humanoid
# GLA, LOAD STARTED firing from the CM claim, BSPSLOT served
# + released, world textures through #2273, FSSLOT serving
# the menu background, NDSP sound, the preview, the skinning
# split, THE WITNESS client — all as M5B12 shipped them)
# PLUS the three items scoped by
# hardware-verdict-m5-12.md, phase2/temp-workspace-census.md
# and texture-corruption-audit2.md §6:
#   1. THE ARENA GEOMETRY FIX + THE LAYOUT RE-PRICE.
#      The dedicated-arena allocator's coalescing was
#      defeated by its own size accounting: carving advances
#      by the 8-aligned size while blocks record the smaller
#      stamped request size, so JKArena_Free's exact-
#      adjacency merge never matched — M5B12 died on a
#      4,194,304 B TAG_TEMP_WORKSPACE request with the
#      workspace arena holding 5,125,972 B free in 2,607
#      unmergeable blocks, livepayload = 0. The fix is a
#      matched pair in z_memman_pc.cpp (Alloc no longer
#      absorbs sub-header remainders; Free normalises the
#      recorded size to the true carved extent before
#      insertion), healing every arena that shares the
#      allocator (workspace, PNG, hunk, filesystem, music)
#      by construction. Around it, the layout is re-priced
#      SIX times (phase2/m5-13-impl.md carries the full
#      account): the first pricing followed Nate's steer
#      (census as floor, not ceiling — workspace 16 MiB on
#      linear, MAPGLA 12, FSSLOT/PNG 8) and passed its menu
#      gate; the second pricing falsified it on the M5B7
#      census gate's own numbers — the yavin1 load's
#      post-zone-init LINEAR demand is ~24.6 MB of texture
#      span against 45.4 MB of linear free, a ~19.9 MiB
#      carve ceiling the first pricing overshot by ~17 MiB;
#      four further pricings then died in the gate's menu
#      phase on process-pool totals, and a control boot of
#      M5B12's own binary in the same rig pinned the death
#      band at (60,817,408, 63,963,136] of process carves.
#      What ships: M5B12's process layout byte-for-byte
#      (workspace arena 5 MiB, proven lazy timing), a NEW
#      single-holder IMAGESLOT (8 MiB, linear) claiming the
#      decode band [1 MiB, 5 MiB) before the arena — busy
#      is a route, not an error (the mipmap temp during
#      its own decode's upload is arena-served by design),
#      a NEW music arena (container built; backing WITHHELD
#      at 0 in this layout — the 12/8/5 MiB pricings all died
#      in the gate's menu phase; both heaps' funding lines
#      are measured-spent, named in the impl doc) for
#      TAG_SND_DYNAMICMUSIC per snd-dynamicmusic-census.md
#      (the 1,973,547 B cascade request convicted as
#      swamp_explore.mp3; largest shipped set 7.0 MB), and
#      MAPGLA/FSSLOT/PNG at their proven M5B12 sizes — the
#      blocked growths are named with their budget lines in
#      the impl doc, per the steer's escape clause.
#      BSPSLOT (18), hunk region (13) and BIGSLOT (12) are
#      census-bound and stand. No heap's commit moves:
#      every carve lives inside an already-declared extent.
#      Witnesses: M5B13 IMAGESLOT init/serve/release +
#      busy-route lines, MUSIC serve/miss lines, the
#      workspace arena serve/miss lines (a workspace
#      failure is now NAMED, never again convicted by size
#      + adjacency), ARENAGEOM skips + LINEAR free in every
#      zone dump. GATE: the arenachurn twin (below) runs
#      300 mixed-size churn cycles + the census OVERLAP
#      pattern (a 4,194,304 B decode resident in the slot,
#      a 1,048,576 B tenant resident in the arena, a second
#      4,194,304 B request that must be arena-served) + the
#      yavin1 music set's 8 sizes held simultaneously,
#      through the real Z_Malloc/Z_Free path at zone init;
#      the build gate fails unless ARENACHURN RESULT reads
#      PASS.
#   1c. CONFIG F1 (save-config-audit.md §8): the config
#      write is atomic — Com_WriteConfigToFile writes
#      openjk_sp.tmp and renames over openjk_sp.cfg via
#      FS_MoveUserGenFile, the saves' own pattern; the
#      in-place truncate-rewrite window is gone.
#   1d. INPUT G1-G3 (input-menu-audit.md §4): the in-game
#      seam stops being a menu stub — ZL/ZR queue
#      A_MOUSE2/A_MOUSE1 (alt-attack/attack), the C-stick
#      queues SE_MOUSE look (IRRST initialised in IN_Init;
#      nothing had ever initialised it), and in-game
#      (CA_ACTIVE, no key catcher) the circle pad switches
#      from mouse to movement key emulation (+forward/+back
#      on the cursor keys, strafe on 'a'/'d'), released on
#      context exit. Menus keep the exact M4-1 surface.
#   2. THE WITNESS THAT CAN'T BE SILENCED. M5B12's stream
#      died at birth on hardware: socket() failed on its
#      single boot-time attempt, no retry, no errno.
#      jk_witness.cpp now runs a retry ladder (attempt at
#      sampler start, then every 20 wakes = 5 s; every
#      failed attempt emits a W31NETERR line naming the
#      step + errno/Result; socInit failure no longer
#      aborts the attempt — socket() is the operative test)
#      and adopts the §5 beacon auto-discovery in the same
#      reopening logic: the socket binds the witness port
#      at stream-up, a W2BEACON datagram's SOURCE becomes
#      the unicast target (verbatim, nothing parsed),
#      10 s of beacon silence reverts to the home target
#      (sdmc:/jka/witness.cfg override, else broadcast
#      :39731). Sampler thread only, non-blocking,
#      drop-don't-block. Witnesses: W31NETERR per failed
#      attempt, W31NET with bind=/beacon= state,
#      "(recovered, attempt N)" on a ladder recovery,
#      "beacon adopted" / "beacon lost" lines.
#   3. THE etc= A/B (audit2 §6). One binary; the arm is
#      selected once per boot by the marker file
#      sdmc:/jka/etc-ab-armb (present = Arm B) and acts at
#      exactly one point — texBuild's format decision in
#      gl_texture.c. Arm A = shipped ETC1/ETC1A4 policy;
#      Arm B = the same mipmapped RGBA8 textures build
#      uncompressed RGBA8, everything else byte-identical.
#      The boot line "jkaGL M5B13 ETCAB arm=A|B" names the
#      arm at the first format decision; the per-texture
#      fmt= lines carry it from there. The RGBA8 backdrop
#      is the must-not-change control, an ETC1 pane texture
#      the witness (decision rules in the test card).
# Instrument strings relabelled M5B12 -> M5B13 per rung.
# Log is m5b13.log; bottom screen shows the tag. See
# phase2/m5-13-impl.md.
#
# M5B12 = M5B11 whole PLUS the per-map GLA container
# (MAPGLA, 11 MiB, linear-funded after its first gate
# proved the process heap full at menu time) and THE
# WITNESS client (JK/12). See phase2/m5-12-impl.md.
#
# Gate twins (VARIANT=splitoff|census|previewclip|
# arenachurn) are diagnostic configurations only and NEVER
# ship (the rung-2 JK_PNG_ARENA_DISABLE precedent):
# splitoff bakes jk_skin_split 0 for the A/B gate; census
# bakes +map yavin1 + jk_skin_verify 1 to measure the hunk
# census on the real load path; previewclip bakes the
# PVCLIP clip-space logger into the GL layer
# (gl_core.c, JK_GATE_PREVIEWCLIP); arenachurn (M5B13)
# bakes the ARENACHURN gate into the zone allocator
# (z_memman_pc.cpp, JK_GATE_ARENACHURN via the JKZDEF
# channel) — its RESULT line is a build gate. The ship
# binary's load leg stays hardware-first.
#
# Configuration is the M5B3 ship configuration
# (JK_CTRU_LINEAR_HEAP_MB=48, JKZDEF empty in the ship
# build) so the gated code is the shipped code.
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) — never increment. Version -ver 18432
# (18.0.0) per the standing MAJOR-field rule in m5-1-impl.md's
# addendum; the TMD is parsed back from the shipped CIA before
# delivery (calibration: M5B1=5120, M4-6=6144, M5B2=7168,
# M5B5=10240, M5B6=11264, M5B7=12288, M5B8=13312, M5B9=14336,
# M5B10=15360, M5B12=17408).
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
link() { [ -e "$2" ] || ln -s "$1" "$2"; }
for f in $OJ/code/client/*; do b=$(basename $f); [ "$b" = cl_main.cpp ] || [ "$b" = cl_cgame.cpp ] || link $f $M4/code/client/$b; done
for f in $OJ/code/qcommon/*; do b=$(basename $f); [ "$b" = common.cpp ] || [ "$b" = hstring.cpp ] || [ "$b" = files.cpp ] || link $f $M4/code/qcommon/$b; done
link $OJ/code/qcommon/safe $M4/code/qcommon/safe
for f in $OJ/code/server/*; do link $f $M4/code/server/$(basename $f); done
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
link $OJ/lib/minizip/ioapi.c $M4/minizip/ioapi.c
link $OJ/lib/minizip/unzip.c $M4/minizip/unzip.c
[ -f $M4/generated/qcommon/q_version.h ] || printf '/* generated stand-in for the cmake-configured q_version.h (M4 build) */\n#ifndef Q_VERSION_H\n#define Q_VERSION_H\n#define GIT_TAG "vUNKNOWN-m4"\n#endif\n' > $M4/generated/qcommon/q_version.h
[ -f $M4/icon.png ] || cp m2/icon.png $M4/icon.png

# TAG and VER are the single source of truth — the
# -DBUILD_TAG define (which drives the log filename, the log
# header and the bottom-screen status) and the makerom -ver
# stamp both derive from these two lines, so they can never
# drift apart. VER is the MAJOR-field stamp: 14.0.0 = 14 << 10.
TAG=M5B13
VER=18432
M5BOOTDEF=''
JKZDEF=''
case "$VARIANT" in
  ship)     ;;
  splitoff) TAG=M5B13S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B13C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  previewclip) TAG=M5B13PV ;;
  arenachurn) TAG=M5B13G; JKZDEF='-DJK_GATE_ARENACHURN' ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census|previewclip|arenachurn)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48"
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 13 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
