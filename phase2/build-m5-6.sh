#!/bin/bash
# Builds the JK M5B6 SHIP build (tag M5B6) on the base tree.
#
# M5B6 = the M5B5 ship build PLUS the M5B5 hardware verdict's
# §10 items (hardware-verdict-m5-5.md): per-serve FILESYS
# arena accounting, and the dedicated 18 MiB BSP slot that
# takes the renderer's whole-BSP read out of every allocator
# (the arena fragmented internally around morphed model pins
# and the 8,153,501 B transient died on the libc fallback);
# the filesystem arena shrinks 13 -> 5 MiB to part-fund the
# slot. See phase2/m5-6-impl.md. The M5B5 record follows.
#
# M5B5 = the M5B4 ship build (rung 2 payload + rung 3 ETC1 +
# deferred build + the Quake-audit ring/single-level/menu-first
# payload, all on phase2/gl-layer / phase2/m4) PLUS the M5B4
# hardware verdict's three items (hardware-verdict-m5-4.md §9):
#   1. TAG_FILESYS ARENA (m4/code/qcommon/z_memman_pc.cpp):
#      large FILESYS reads in the [1 MiB, 10 MiB) band are
#      served from a dedicated 13 MiB arena — the menu-first
#      load died on an 8,153,501 B whole-BSP FS_ReadFile with
#      18.15 MB free in 8,022 fragments. Workspace/PNG arenas
#      shrink 8 -> 6 MiB each to fund it (commit is capped).
#   2. TEXSUBCHK witness (gl_texture.c): staged-vs-readback
#      FNV on the cinematic-TexSub-fed menu backdrop texture —
#      staged snapshot at sub time, destination readback at
#      retire age, MATCH/DIFF logged (verdict §7a).
#   3. PREVIEWDRAW instrument (gl_core.c): submits arriving
#      under a sub-rect viewport (the character preview's
#      signature) are counted and logged with vert counts —
#      the preview pane renders empty while its model is
#      provably resident (verdict §7b); host-side trace found
#      the upstream path intact, so the instrument ships
#      instead of a fix.
#   Plus the verdict §9.4 rider: M5 LOAD STARTED now also
#   fires on the parachute-release condition (client_boot.cpp).
# The gate for this build drives the REAL path — character
# creation included — per the standing gate lesson (the M5B4
# gate's autoexec bypass is what let the FILESYS death ship).
# See phase2/m5-5-impl.md.
#
# Configuration is the M5B3 ship configuration (BUILD_TAG,
# JK_CTRU_LINEAR_HEAP_MB=48, JKZDEF empty) so the gated code
# is the shipped code.
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) — never increment. Version -ver 11264
# (11.0.0) per the standing MAJOR-field rule in m5-1-impl.md's
# addendum; the TMD is parsed back from the shipped CIA before
# delivery (calibration: M5B1=5120, M4-6=6144, M5B2=7168,
# M5B5=10240).
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OJ=$HOME/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

echo "=== gl-layer (JKA_GL_FLIP_UPLOAD_ROWS=1) ==="
make -C gl-layer clean >/dev/null
make -C gl-layer -j2 JKA_GL_EXTRA_CFLAGS=-DJKA_GL_FLIP_UPLOAD_ROWS=1

echo "=== m4 tree links (upstream dirs/files the engine includes) ==="
M4=m4
mkdir -p $M4/code/client $M4/code/qcommon $M4/code/server $M4/code/ui $M4/code/game $M4/code/ghoul2 $M4/code/mp3code $M4/code/cgame $M4/code/icarus $M4/code/Ratl $M4/code/Ravl $M4/code/Rufl $M4/sharedsys $M4/sharedq $M4/safeq $M4/minizip $M4/generated/qcommon
link() { [ -e "$2" ] || ln -s "$1" "$2"; }
for f in $OJ/code/client/*; do b=$(basename $f); [ "$b" = cl_main.cpp ] || [ "$b" = cl_cgame.cpp ] || link $f $M4/code/client/$b; done
for f in $OJ/code/qcommon/*; do b=$(basename $f); [ "$b" = common.cpp ] || [ "$b" = hstring.cpp ] || link $f $M4/code/qcommon/$b; done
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

tag=M5B6
JKMAINDEF='-DBUILD_TAG=\"M5B6\" -DJK_CTRU_LINEAR_HEAP_MB=48'
JKZDEF=''
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 6 ship) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 11264
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
