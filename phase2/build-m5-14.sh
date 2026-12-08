#!/bin/bash
# Builds the JK M5B14 SHIP build (tag M5B14) on the base tree.
#
# M5B14 = M5B13 whole (arena geometry fix, IMAGESLOT, MAPGLA,
# FSSLOT, witness retry ladder + beacon adoption, etc= A/B,
# config F1, input G1-G3, NDSP sound, preview, skinning split)
# PLUS the twelve spends of phase2/m5b14-brief.md (the
# conclusions-spent list is that brief's section 0; the
# accounting source is m5b14-knowledge-spend.md):
#   1. MUSIC ARENA FUNDED: jkArenaMusic backing 12 MiB
#      (12,582,912 B) from the linear heap, eager at zone
#      init, carve order MAPGLA -> IMAGESLOT -> MUSIC
#      (descending free ladder in the init receipts). The
#      1,973,547 B dynamic-music request failed fatally on
#      the fragmented libc heap in two consecutive runs
#      (M5B12 cascade, M5B13 unwind). Churn gate: the music
#      set pattern un-SKIPPED plus the new turnover leg.
#      Option B (11 MiB) is the brief's pre-priced fallback
#      on its stated trigger only; Option C (IMAGESLOT
#      shrink) is Nate's-word-gated and NOT taken.
#   2. SUB-BAND CLOSED AT ZERO COST: JK_FSSLOT_MIN lowered
#      1 MiB -> 256 KiB; the seven identical 524,332 B
#      gfx/menus frame files (the M5B13 killer's class) now
#      serve from FSSLOT. Pin-class refusal unchanged. The
#      dedicated 6 MiB small-read arena is deferred, priced,
#      triggered (brief section 2).
#   3. BOTTOM-SCREEN SPEC UI in full (bottom-ui-build-order
#      steps 1-8): GFX_BOTTOM target inside the already-open
#      frame (FrameBegin sites stay at 2), console replaced,
#      HStatus re-sinked, six states, real counters + the
#      sanctioned pulse, amendments A1 (witness-liveness
#      dot via JKBtm_SetWitnessLive, frame-loop poll only),
#      A2 (KEYS pill exempt in LOADING), A3 (toggle slot
#      geometry).
#   4. EXIT-RECEIPTS FUNNEL (exit-funnel-final changes 1-4):
#      one M4_ClientExitReceipts(why) for both exits,
#      witness shutdown strictly first, s_snddmaShutdownRun
#      flag + SNDDMA_HasShutdownRun() gating the idempotent
#      direct call, setjmp pad above JKWitnessInit,
#      threadJoin timeout branch. Receipts only.
#   5. INPUT COMPLETION G4-G13 (input-completion-design):
#      R = Force power, L tap/hold = saber cycle / crouch,
#      D-pad selection cross, SELECT tap/long = quicksave/
#      quickload, START = ESC, touch by state, SE_CHAR +
#      KEYS text entry, named sensitivity cvars. All 59
#      binds covered, zero unreachable actions.
#   6. SAVE F2 + F3: FS_MoveUserGenFile pre-remove dropped
#      (fallback on EXDEV/EEXIST-class only); one fsync in
#      SavedGame::close() before the rename.
#   7. THE EIGHT IN-GAME INSTRUMENTS as a gated bundle
#      (FRAMET, G2COST, in-game SKINFRAME/SKINCHK, LOGICT,
#      TEXFRAME, RE counters, FRAMEHIST, witness in-game
#      waypoints) + the async-FrameBegin A/B toggle +
#      r_lodbias preseed windows + C3D_GetDrawingTime()/
#      GetProcessingTime() per FRAMET window.
#   8. TEXTURE D2 + D3: cpucopy= FNV on TEXSUBCHK; STATECHK
#      emitted-state log at backdrop vs font/UI draws.
#   9. TEXTURE BRANCH SLOT held open: the etc= A/B marker
#      mechanism rides unchanged; arm B is a card item.
#  10. CLASS-81 SPEND: witness load brackets + independent
#      heartbeat (the M5B13 verdict's app digest misread
#      the synchronous load as a stall).
#  11. WITNESS FIXES: NETERR errno (calico stores negative
#      errno; the sign-sentinel discarded it), receive
#      census (discrx-style counter), bind-latch fix.
#  12. CLASS-13 verify-and-fix + TAG_HUNKMISCMODELS
#      >=256 KiB serve line.
# Layout triage (brief section 2): music takes the linear
# slack; hunk region and MAPGLA untouched (deferred/no
# growth, triggers named in the brief); process layout
# byte-for-byte M5B13's.
# Instrument strings relabelled M5B13 -> M5B14 per rung.
# Log is m5b14.log; bottom screen shows the tag. See
# phase2/m5-14-impl.md.
#
# Gate twins (VARIANT=splitoff|census|previewclip|
# arenachurn|witneserrtest) are diagnostic configurations
# only and NEVER ship. witneserrtest passes
# -DJK_GATE_WITNESS_ERRNO to jk_witness.o only (the
# synthetic errno-capture self-test, spend 11). Configuration is the M5B3 ship configuration
# (JK_CTRU_LINEAR_HEAP_MB=48, JKZDEF empty in the ship
# build) so the gated code is the shipped code.
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) — never increment. Version -ver 19456
# (19.0.0) per the standing MAJOR-field rule; the TMD is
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
# drift apart. VER is the MAJOR-field stamp: 14.0.0 = 14 << 10.
TAG=M5B14
VER=19456
M5BOOTDEF=''
JKZDEF=''
JKWITDEF=''
case "$VARIANT" in
  ship)     ;;
  splitoff) TAG=M5B14S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B14C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  previewclip) TAG=M5B14PV ;;
  arenachurn) TAG=M5B14G; JKZDEF='-DJK_GATE_ARENACHURN' ;;
  witneserrtest) TAG=M5B14W; JKWITDEF='-DJK_GATE_WITNESS_ERRNO' ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census|previewclip|arenachurn|witneserrtest)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48"
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 14 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF" JKWITDEF="$JKWITDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
