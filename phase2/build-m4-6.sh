#!/bin/bash
# Builds JK M4-6 (tag M4BOOT6): the SENTINEL DISCRIMINATOR build
# (phase2/m4-6-impl.md; spec: hardware-verdict-m4-5.md §8).
# M4-5's DEMOTECHK read the demote rebuilds' destinations back and
# they did NOT contain the staged bytes — the retire-list theory
# died, the fault localised to the queued copy's source/destination
# addressing, with one caveat: both dest checksums shared a 0x9dc5
# low halfword, so the CPU readback of VRAM may itself lie. M4-6 is
# the one more isolated M4 shot at the conviction, built exactly as
# verdict §8 specified:
#   1. SENTINEL: one deterministic position-dependent pattern
#      (R=x ramp, G=y ramp, B=8px checker) forced through the EXACT
#      demote path — mipmapped build, NoMip filter after, deferred
#      rebuild at first bind mid-frame into VRAM (queued GX copy).
#   2. CONTROL: identical bytes uploaded with NO frame open
#      (citro3d's synchronous route) — validates the readback
#      witness on a known-good upload.
#   3. LINEAR ARM: a second demote whose rebuild is forced to a
#      linear destination (memcpy branch) — §8's fourth data point.
#   Readbacks at +1/+2/+10/+60 frame boundaries classify what
#   landed (FNV, zero fraction, two shift searches, cross-texture
#   match, first-16 hex), and the three textures draw in fixed
#   quads on the menu (white/red/green borders) so the eyes judge
#   them without the font/art stack in between.
#   Kept from M4-5, unchanged: the retire list (exonerated as the
#   cause, harmless — and the discriminator must ride the exact
#   M4-5 path), DEMOTECHK on tex 2083/2056, the DEMOTE A/B arm,
#   arms B-E + censuses, cap 512 + picmip 1, exit ladder, frozen
#   identity, new JK icon. Quiet screens does NOT bind this M4-line
#   build (it binds the M5 line): the bottom console stays as
#   M4-5 had it.
#   FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
#   0x0004000004A4C200) — never increment. Build number rides in
#   the CIA version MAJOR field (this makerom drops minor/micro):
#   M4-6 -> -ver 6144 (6.0.0). Never -ver 0, never reuse/decrease.
#   (M4-5 and M5CM0 both shipped 5120 on this title — the ladder
#   collision flagged in m4-5-impl.md §8; 6144 clears it.)
#   BUILD PROVENANCE: built in a full copy of the tree
#   (scratch/m46-build-tree/phase2/) with the M4 configuration
#   restored there only — same method as M4-5 (m4-5-impl.md §9a):
#   Makefile TARGET/TITLE/DESCRIPTION, M4-era SOURCES, BUILD_TAG,
#   the cmdline without the map command, the M5-added
#   code/game/*.cpp links pruned (genericparser2.cpp kept),
#   cm_probe.cpp pruned, and the jagame dispatch wiring reverted
#   to the M4-era honest stubs. The shared tree is left exactly
#   as the M5 line has it.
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

dir=m4 target=jka3ds_m4boot6 tag=M4BOOT6
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 6144
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
