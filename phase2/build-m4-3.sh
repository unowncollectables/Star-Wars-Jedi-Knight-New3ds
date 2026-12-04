#!/bin/bash
# Builds JK M4-3 (tag M4BOOT3): M4-1's real OpenJK SP client plus
# the convicted M4-2 scope (phase2/m4-3-impl.md):
#   1. texture row flip at upload staging, gated by
#      JKA_GL_FLIP_UPLOAD_ROWS=1 — defined ONLY by this build
#      (passed to the gl-layer make below + m4/Makefile M4DEFS);
#   2. real TexSubImage2D (menu background cinematic animates);
#   3. HLog mutex (bottom-screen console serialisation);
#   4. M4-3: full-frame SUBMIT CENSUS armed at MENU REACHED
#      (jkaGLDebugArmCensus(80)) — replaces M4-2's one-shot
#      CLIPLOG/STATELOG labels probe, which the frame's first
#      submit (the fullscreen background quad) always consumed.
#   5. ABI FLAG-DAY (programme-support/abi-audit.md, JK-1/JK-2b):
#      -fno-short-enums now in m4/Makefile CFLAGS (and every harness
#      Makefile) — the whole engine previously ran with 1-byte enums
#      (DWARF-proven in the shipped objects), which corrupts the
#      whole-struct savegame writes at the desktop-fixture boundary.
#      Landed BEFORE savegames are a supported feature; any ARM save
#      written by a pre-flag build is layout-incompatible.
#   6. FROZEN TITLE IDENTITY (programme-support/fbi-alignment.md):
#      UniqueId 0x4A4C2 and product code CTR-P-JKM4 are FROZEN for
#      the M4 line — never increment them again. The build number
#      rides in the CIA title-version field instead: makerom -ver
#      N<<10 for build N (displays as N.0.0 to the FBI port
#      updater). NOTE: the audit's (1<<10)|(N<<4) encoding does NOT
#      survive this makerom binary — empirically it drops the
#      minor/micro fields of -ver (1072 -> 1024, 48 -> 0, while
#      2048 -> 2048), so the build number MUST ride in the major
#      field. M4-3 -> -ver 3072 (3.0.0). Never -ver 0, never reuse
#      or decrease a value on this title.
#      Capture only, no fix attempted.
# Title slot after M4-1: UniqueId 0x4A4C2 (m4/jka-178.rsf).
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OJ=$HOME/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

echo "=== gl-layer (JKA_GL_FLIP_UPLOAD_ROWS=1, M4-only gate) ==="
make -C gl-layer clean >/dev/null
make -C gl-layer -j2 JKA_GL_EXTRA_CFLAGS=-DJKA_GL_FLIP_UPLOAD_ROWS=1

echo "=== m4 tree links (upstream dirs/files the engine includes) ==="
M4=m4
mkdir -p $M4/code/client $M4/code/qcommon $M4/code/server $M4/code/ui $M4/code/game $M4/code/ghoul2 $M4/code/mp3code $M4/code/cgame $M4/sharedsys $M4/sharedq $M4/safeq $M4/minizip $M4/generated/qcommon
link() { [ -e "$2" ] || ln -s "$1" "$2"; }
for f in $OJ/code/client/*; do b=$(basename $f); [ "$b" = cl_main.cpp ] || link $f $M4/code/client/$b; done
for f in $OJ/code/qcommon/*; do b=$(basename $f); [ "$b" = common.cpp ] || [ "$b" = hstring.cpp ] || link $f $M4/code/qcommon/$b; done
link $OJ/code/qcommon/safe $M4/code/qcommon/safe
for f in $OJ/code/server/*; do link $f $M4/code/server/$(basename $f); done
for f in $OJ/code/ui/*; do link $f $M4/code/ui/$(basename $f); done
for f in $OJ/code/game/*.h $OJ/code/game/genericparser2.cpp; do link $f $M4/code/game/$(basename $f); done
for f in $OJ/code/ghoul2/*; do link $f $M4/code/ghoul2/$(basename $f); done
for f in $OJ/code/mp3code/*; do link $f $M4/code/mp3code/$(basename $f); done
for f in $OJ/code/cgame/*; do link $f $M4/code/cgame/$(basename $f); done
link $OJ/shared $M4/code/shared
link $OJ/code/rd-common $M4/rd-common
link $PWD/m2/rd-vanilla $M4/rd-vanilla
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

dir=m4 target=jka3ds_m4boot3 tag=M4BOOT3
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 3072
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
