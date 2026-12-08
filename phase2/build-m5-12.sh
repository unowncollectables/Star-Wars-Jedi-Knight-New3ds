#!/bin/bash
# Builds the JK M5B12 SHIP build (tag M5B12) on the base tree.
#
# M5B12 = M5B11 whole (FSSLOT — 9/9 serves on hardware incl.
# the M5B10 killer TGA; BSPSLOT's sixth serve + release;
# LOAD STARTED firing from the CM claim with the parachute
# released; hunk region, BIGSLOT, NDSP sound audible, the
# preview, the skinning split — all hardware-proven) PLUS
# the two items scoped by hardware-verdict-m5-11.md §6:
#   1. THE PER-MAP GLA CONTAINER (MAPGLA): M5B11 died ~9 s
#      into the load, in Game Initialization, on the per-map
#      humanoid models/players/_humanoid_yavin1/
#      _humanoid_yavin1.gla (2,178,413 B, TAG_FILESYS) —
#      FSSLOT refused it by name (pin-class, a rule written
#      for the SESSION humanoid, which BIGSLOT held), the FS
#      arena is 0, and libc failed it with 20,041,104 B free
#      in 8,470 blocks. MAPGLA is a dedicated 11 MiB
#      single-holder slot on the BSPSLOT pattern, claimed by
#      NAME (_humanoid_*.gla — the session _humanoid.gla
#      cannot match and stays BIGSLOT's) in Z_Malloc's
#      FILESYS route BEFORE the pin-class refusal, released
#      at free by pointer identity (the block morphs to
#      TAG_MODEL_GLA at registration). Sized from a fresh
#      pk3 census: 32 per-map humanoid GLAs, all in
#      assets1.pk3, max _humanoid_kor2 10,464,694 B (a
#      10,464,695 B request). Funded from the LINEAR heap
#      (48 MiB), NOT the process heap: this build's first
#      gate proved the process heap is full at menu time
#      (M5ZMALLINFO fordblks=525,464 in 4,681 blocks) and
#      an eager process-heap carve killed a menu font read
#      M5B11 served; the linear heap's consumers are small
#      and bounded, and the init line receipts its free
#      space. Process-heap backings stay M5B11's
#      60,817,408 B. See z_memman_pc.cpp's MAPGLA note.
#   2. THE WITNESS CLIENT (JK adopts THE WITNESS second,
#      after Sam — ADOPTION.md): twelve waypoints (five in
#      OpenJK's frame loop, seven at the GL ring-staging
#      choke points) stamped into a snapshot cell; a
#      dedicated sampler thread (core 2 first, from the boot
#      census) emits W31* lines every 250 ms while parked
#      (5 s heartbeat while flowing) on two channels — a UDP
#      stream to The Witness receiver (default broadcast
#      :39731, sdmc:/jka/witness.cfg) and a private flushed
#      file, sdmc:/jka/m5b12-witness.log. Tag JK/12 derives
#      from BUILD_TAG — TAG/VER below stay the single
#      source. soc:U is already granted in jka-178.rsf (no
#      RSF change). Release-strippable via -DJK_WITNESS=0.
#      See platform3ds/jk_witness.cpp + jka_witness.h.
# Witnesses: M5B12 MAPGLA init/serve/release + the stats
# line in every zone dump; the witness file/stream (W31HEAD
# / W31NET / W31 samples / W31RING / W31END; under Azahar
# every send fails EPERM and the client's W31NETERR line
# names it — the file channel is the gate's authority).
# Instrument strings relabelled M5B11 -> M5B12 per rung.
# Log is m5b12.log; bottom screen shows the tag. See
# phase2/m5-12-impl.md.
#
# M5B11 = M5B10 whole (NDSP sound, preview, skinning split,
# the M5B7 memory layout) PLUS the transient-read slot
# (FSSLOT, 5 MiB, pin-class reads refused by name), named
# FS_ReadFile fallbacks (files.cpp vendored), and the LOAD
# STARTED rider re-sited to the CM disk-image claim. See
# phase2/m5-11-impl.md.
#
# M5B10 = M5B9 whole (the character-preview fold + in-queue
# sub-rect depth clear, printf funnel hardening, core-2-first
# skinning worker, the hardware-proven memory layout, the
# skinning split with SKINCHK proof) PLUS THE SOUND BACKEND:
# the M4-1 null SNDDMA stub is replaced by a real NDSP backend
# (platform3ds/sys_3ds_sound.cpp) — one looping stereo PCM16
# wave buffer on NDSP channel 0 at 22050 Hz; the engine's own
# mixer paints into dma.buffer and SNDDMA_GetDMAPos reads the
# DSP's sample position back, so the engine's sound clock IS
# the audio clock (class 49: mix advances on the audio clock,
# never the frame rate). The baked cmdline flips to
# +set s_initsound 1. Graceful absence: if ndspInit or the
# buffer allocation fails, SNDDMA_Init returns qfalse and the
# engine runs silent, logged — never a fake success.
# Witnesses: M5B10 SNDINIT once at init, M5B10 SNDSTAT every
# 300th submit (pos + submits). See phase2/m5-10-impl.md.
#
# M5B9 = M5B8 whole (printf funnel hardening, core-2-first
# skinning worker, the hardware-proven memory layout, the
# skinning split with SKINCHK proof) PLUS:
#   1. THE CHARACTER PREVIEW FIX (hardware-verdict-m5-5.md §7b —
#      the pane rendered empty since M5B4 although its draws
#      provably reach the layer: PREVIEWDRAW 12 submits / 11,658
#      verts at creation, gate and hardware alike). Two defects,
#      both in the GL layer's sub-rect handling (gl_core.c):
#      a) EMISSION: the tilt in jkaClipRows (clip.x = GL y row,
#         clip.y = -(GL x row)) maps a GL window point (wx, wy)
#         to framebuffer (fx = wy, fy = 400 - wx), but emitState
#         set the C3D viewport with the pure axes swap and no
#         y-reflection, so the model rasterized at fy in
#         [288,341] while the pane lives at fy in [-8,178] —
#         zero overlap (PVCLIP gate twin). A directly reflected
#         origin is unusable (the pane's origin is negative —
#         the item rect extends 8 px past the 400-wide screen),
#         so emitState now emits the pane's on-screen
#         INTERSECTION and jkaClipRows folds the clip rows
#         affinely onto it. The fold is the identity for
#         full-screen views (menus/world bit-identical). PVCLIPF
#         gate numbers: folded model rects spread across the
#         pane (fx 19..187, fy 60..121).
#      b) DEPTH: with the fold in, the Azahar gate showed only a
#         sliver of the model. PVCLR/PVSTATE proved the depth
#         clear is issued per frame with the right value and the
#         state is textbook — and the depth-kill twin renders
#         the WHOLE character. The fragments are depth-rejected
#         against stale depth in the emulator (the GX fill rides
#         a different queue than citro3d's draws). Fix:
#         jkaBackend_Clear also issues an in-queue far-plane
#         color-masked triangle for depth clears under a
#         sub-rect viewport; full views keep the fill alone.
#      Full evidence: phase2/m5-9-impl.md.
#   2. Instrument strings relabelled per rung (skin prints,
#      FUNNEL, HUNKCENSUS/HUNKREGION/BIGSLOT/BSPSLOT, TEXSUBCHK,
#      PREVIEWDRAW; COREPROBE/CENSUS derive from BUILD_TAG).
#      Log is m5b9.log; bottom screen shows the tag; TAG/VER
#      below are the single source.
# See phase2/m5-9-impl.md.
#
# M5B8 (the base, inherited whole) = M5B7 whole (memory layout
# hardware-PROVEN — first M5 run since M5B3 with zero allocator
# deaths) PLUS the printf crash fix (seven skinning prints given
# their missing print_level argument), the CL_RefPrintf funnel
# witness, and the core-2-first worker order. See
# phase2/m5-8-impl.md.
#
# Gate twins (VARIANT=splitoff|census|previewclip) are
# diagnostic configurations only and NEVER ship (the rung-2
# JK_PNG_ARENA_DISABLE precedent): splitoff bakes
# jk_skin_split 0 for the A/B gate; census bakes +map yavin1
# + jk_skin_verify 1 to measure the hunk census on the real
# load path; previewclip bakes the PVCLIP clip-space logger
# into the GL layer (gl_core.c, JK_GATE_PREVIEWCLIP) for the
# preview investigation. The ship binary's load leg stays
# hardware-first.
#
# Configuration is the M5B3 ship configuration
# (JK_CTRU_LINEAR_HEAP_MB=48, JKZDEF empty) so the gated code
# is the shipped code.
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) — never increment. Version -ver 16384
# (16.0.0) per the standing MAJOR-field rule in m5-1-impl.md's
# addendum; the TMD is parsed back from the shipped CIA before
# delivery (calibration: M5B1=5120, M4-6=6144, M5B2=7168,
# M5B5=10240, M5B6=11264, M5B7=12288, M5B8=13312, M5B9=14336,
# M5B10=15360).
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
TAG=M5B12
VER=17408
M5BOOTDEF=''
case "$VARIANT" in
  ship)     ;;
  splitoff) TAG=M5B12S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B12C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  previewclip) TAG=M5B12PV ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census|previewclip)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48"
JKZDEF=''
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 12 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
