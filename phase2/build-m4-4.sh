#!/bin/bash
# Builds JK M4-4 (tag M4BOOT4): the FIX build for everything the
# M4-3 verdict convicted (phase2/m4-4-impl.md):
#   1. YELLOW BAR FIX: at MENU REACHED the host clears colour+depth
#      and presents ONE clean frame before the menu accumulates —
#      the loadscreen's 88% progress-fill residue (m4-3-yellowbar.md)
#      cannot survive that present.
#   2. FONT SLAB FIX (m4-3-textslab.md §7.1): the layer now DEMOTES
#      a mipmapped texture whose min filter is set non-mipmap
#      (texBuild(t,0) from the retained CPU copy) — the font (and
#      every NoMip image) is no longer built/sampled as a 5-level
#      mip chain with maxLevel re-pinned to 4. The rebuild is
#      DEFERRED to first bind (jkaTexReassert): rebuilding inside
#      the load-time TexParameteri storm doubled GX upload traffic
#      and panicked gxCmdQueueAdd in the first Azahar gate.
#   3. ART-ABSENCE ARMS (m4-3-artabsence.md §7), frame-sequenced by
#      the host in client_boot.cpp, one run discriminates:
#      CENSUS2 (emitted-state logging), B depth kill-switch,
#      C emit-everything, D submit isolation (#6 only), E cinematic
#      TexSub freeze (verdict §9b: freezes tex 2056, the corner
#      block). Menu frames never clear, so art landed under an arm
#      persists into Nate's photo.
#   4. CLASS 13 FIX (registry sweep, audit-greps-jk.md): the single
#      C3D_FrameBegin site tests its return and begin is idempotent
#      (early-return while a frame is open); WIN_Present's
#      deliberate double-begin is removed.
#   5. CLASS 44 FIX (registry sweep, audit-class44.md §2.3): exit
#      teardown waits are skip-on-park — g_m4ExitParked (set only
#      when aptMainLoop() fails) makes the worker skip the frame
#      close + GL teardown and main skip gfxExit, each with a
#      flushed SKIPPED line; the voluntary path keeps the ladder,
#      bracketed by shutdown begin/done lines.
#   6. CLASS 62 FIX (registry sweep, audit-class62.md §1.4):
#      libjkagl.a is now an ELF prerequisite in all six GL-layer
#      consumer Makefiles (smoke/smoke5/smoke6/smoke9/m2/m4), so a
#      GL-layer-only change can never again test a stale binary.
#   Kept from M4-3: row flip gate, real TexSubImage2D, console
#   mutex, periodic census, -fno-short-enums flag-day.
#   FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
#   0x0004000004A4C200) — never increment. Build number rides in
#   the CIA version MAJOR field (this makerom drops minor/micro):
#   M4-4 -> -ver 4096 (4.0.0). Never -ver 0, never reuse/decrease.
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

dir=m4 target=jka3ds_m4boot4 tag=M4BOOT4
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 4096
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
