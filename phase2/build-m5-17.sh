# Builds the JK M5B17 SHIP build (tag M5B17) on the base tree.
#
# M5B17 = M5B16 whole (the FSSLOT structural bracket, the F3/F4
# input fixes and music Option A, carried unchanged) PLUS the
# two items the M5B16 Azahar visual gate routed
# (phase2/m5b16-azahar-visual-gate.md):
#   BSPSLOT DEFERRAL: the 18,874,368 B BSP slot carve moves
#      from Com_InitZoneMemory to first use (JKBSPSlot_Alloc's
#      lazy init, previously the fallback path). At the M5B16
#      creation death the slot had serves=0 -- its first
#      possible serve is the map load, strictly after
#      creation -- while the process heap sat 98.7% consumed
#      with a ~1.3 MB shortfall; the deferral frees the whole
#      carve across the menu/creation leg. Receipt: the
#      "M5B17 BSPSLOT deferred carve taken" line at first
#      claim; no BSPSLOT init line may appear before BEGIN.
#      Carve audit (m5b17-brief.md SS0.2): every other
#      init-time carve KEEPS with its reason (hunk live in
#      creation, BIGSLOT/FSSLOT serving, workspace/PNG peaks
#      are load-leg events -- shrink refused).
#   ETC1 FIX: per the host known-answer gate
#      (phase2/etc1-known-answer-plan.md) -- the convicted
#      convention corrected in gl-layer/src/etc1_codec.c
#      only, gated by kat/run_kat.sh. The M5B16 arm-A/B
#      discrimination convicted ETC1 conversion of the
#      menu-backdrop class (arm A confetti, arm B clean).
# Brief: phase2/m5b17-brief.md. Impl: phase2/m5-17-impl.md.
# Log is m5b17.log; bottom screen shows the tag.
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
# 0x0004000004A4C200) -- never increment. Version -ver 22528
# (22.0.0) per the standing MAJOR-field rule; the TMD is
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
link() { [ -e "$2" ] || ln -s "$1" "$2"; }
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
link $OJ/lib/minizip/ioapi.c $M4/minizip/ioapi.c
link $OJ/lib/minizip/unzip.c $M4/minizip/unzip.c
[ -f $M4/generated/qcommon/q_version.h ] || printf '/* generated stand-in for the cmake-configured q_version.h (M4 build) */\n#ifndef Q_VERSION_H\n#define Q_VERSION_H\n#define GIT_TAG "vUNKNOWN-m4"\n#endif\n' > $M4/generated/qcommon/q_version.h
[ -f $M4/icon.png ] || cp m2/icon.png $M4/icon.png

# TAG and VER are the single source of truth — the
# -DBUILD_TAG define (which drives the log filename, the log
# header and the bottom-screen status) and the makerom -ver
# stamp both derive from these two lines, so they can never
# drift apart. VER is the MAJOR-field stamp: 20.0.0 = 20 << 10.
TAG=M5B17
VER=22528
M5BOOTDEF=''
JKZDEF=''
JKWITDEF=''
JKBTMDEF=''
JKUIDEF=''
case "$VARIANT" in
  ship)     ;;
  splitoff) TAG=M5B17S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B17C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  previewclip) TAG=M5B17PV ;;
  arenachurn) TAG=M5B17G; JKZDEF='-DJK_GATE_ARENACHURN' ;;
  witneserrtest) TAG=M5B17W; JKWITDEF='-DJK_GATE_WITNESS_ERRNO' ;;
  btmframe) TAG=M5B17F; JKBTMDEF='-DJK_GATE_BTM_EVERYFRAME' ;;
  uiprobe) TAG=M5B17U; JKUIDEF='-DJK_GATE_UIPROBE' ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census|previewclip|arenachurn|witneserrtest|btmframe|uiprobe)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48"
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 17 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF" JKWITDEF="$JKWITDEF" JKBTMDEF="$JKBTMDEF" JKUIDEF="$JKUIDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
