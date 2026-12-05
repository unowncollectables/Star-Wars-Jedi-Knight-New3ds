#!/bin/bash
# Builds JK M4-7 (tag M4BOOT7): the NoMip CLAMP build — the gate
# vehicle for the cheat-sheet fix (phase2/m4-7-impl.md; evidence:
# phase2/cheatsheet-texture-audit.md + hardware-verdict-m4-5.md).
# The demote rebuild is DELETED: jkaTexReassert pins maxLevel = 0
# for non-mipmap-filtered textures on the existing allocation, so
# uploaded bytes never move. Deleted with it: DEMOTECHK, the
# demote A/B switch (and its client_boot phase-B call site), the
# M4-6 SENTINEL section (and its present hook + arm call site),
# demotePending and every other piece of demote bookkeeping, and
# the symmetric PROMOTE rebuild in texParamCommon — no code path
# destroys/re-uploads a texture in response to a filter parameter;
# texBuild runs only from the TexImage upload paths. The retire
# list STAYS (upload-path users only: texBuild re-registration,
# uploadStagedLevel VRAM staging).
# CHANGE OF PLAN (Nate, Dec 4, 2026): there is NO separate M4-7
# hardware test. This build exists to Azahar-gate the clamp diff;
# the diff itself (phase2/m4-7-clamp.patch) is the deliverable and
# ships inside the M5 rung-1 build. The CIA this script produces
# stays UNPUBLISHED in builds/ — Nate is never asked to install it.
#   FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
#   0x0004000004A4C200) — never increment. Build number rides in
#   the CIA version MAJOR field (this makerom drops minor/micro):
#   M4-7 -> -ver 7168 (7.0.0). Never -ver 0, never reuse/decrease.
#   BUILD PROVENANCE: built in a full copy of the M4-6 tree
#   (scratch/m47-build-tree/phase2/) — same method as M4-5/M4-6:
#   the M4 configuration lives in the copy only; the shared tree
#   is left exactly as the M5 line has it, and the clamp reaches
#   it via m4-7-clamp.patch, applied by the rung-1 crew.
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
link $OJ/code/shared $M4/code/shared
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

dir=m4 target=jka3ds_m4boot7 tag=M4BOOT7
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 7168
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
