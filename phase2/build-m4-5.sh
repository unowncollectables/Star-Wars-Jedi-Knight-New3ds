#!/bin/bash
# Builds JK M4-5 (tag M4BOOT5): the DEMOTE-REBUILD CONVICTION build
# (phase2/m4-5-impl.md; evidence: hardware-verdict-m4-4.md §10).
# M4-4 proved the NoMip demote fires perfectly in every record the
# layer keeps, yet every demoted texture samples gold noise — the
# fault is in the GPU-side object the rebuild produces. citro3d
# disassembly (this build) indicts the mechanism: a VRAM upload
# with a frame open is a QUEUED GX texture copy, and
# uploadStagedLevel freed its staging buffer on return — the DMA
# copied from freed, reused heap. M4-5 ships:
#   1. THE FIX: staging buffers for VRAM destinations and C3D_Tex
#      objects replaced by a rebuild are RETIRED, destroyed by
#      jkaTexFrameTick at age 2 frames (SYNCDRAW makes that a
#      proof, not a hope). Covers the demote rebuild AND the
#      TexSubImage re-upload path (tex 2056 post-demote).
#   2. DISCRIMINATOR 1 — DEMOTECHK: post-demote destination
#      readbacks (immediate + decisive deferred-at-next-bind) for
#      tex 2083 (font) and tex 2056 (cinematic), with the data
#      address + storage class logged before/after the rebuild.
#   3. DISCRIMINATOR 2 — DEMOTE A/B: the demote switch starts OFF
#      (phase A = exact M4-3 behaviour from boot); the host
#      enables it frame-sequenced at menu frame 30 (phase B).
#      Automatic, no config swapping.
#   4. RULES PASS (Dec 4, 2026): MAX_TEXTURE_SIZE 256 -> 512
#      (the splash was downscaled by the old cap) — texture
#      resolution per the utilization audit gap 3. 1024 + picmip
#      0 was tried first and the Azahar gate killed it (linear
#      heap exhausted by full-res mip chains, zone died before
#      the menu), so picmip stays at the proven 1 and the cap
#      ships bounded at 512; see m4-5-impl.md §5. Frame was
#      already true 400x240 1:1. ETC1 + CPU-copy redesign:
#      explicitly out of scope.
#   5. EXIT LADDER from the first input: START is logged at the
#      input site (kept), the parked APT signal is now logged by
#      main() as it fires, and the worker names the exit trigger
#      before the teardown brackets. Class 44 itself unchanged.
#   6. NEW ICON: programme-support/icons/smdh/jk.icn replaces the
#      Phase-1 placeholder glyph (verified by extraction from the
#      shipped CIA — see m4-5-impl.md).
#   Kept from M4-4: clean frame at menu entry, census/CENSUS2 +
#   arms B-E, TexSubImage, class 13/44/62 fixes, row flip gate,
#   -fno-short-enums flag-day. M5_CMPROBE is NOT defined by this
#   build (the Makefile knob is back to the M4 line).
#   FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
#   0x0004000004A4C200) — never increment. Build number rides in
#   the CIA version MAJOR field (this makerom drops minor/micro):
#   M4-5 -> -ver 5120 (5.0.0). Never -ver 0, never reuse/decrease.
#   NOTE: M5CM0 (rung 0) also shipped -ver 5120 on this title —
#   a version-ladder collision between the two lines, flagged in
#   m4-5-impl.md for the parent to resolve; this build follows
#   its tasking (5.0.0) and does not silently renumber.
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

dir=m4 target=jka3ds_m4boot5 tag=M4BOOT5
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 5120
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
