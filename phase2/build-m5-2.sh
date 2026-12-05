#!/bin/bash
# Builds JK M5 rung 2 variants on the M5B1 client tree.
#
# Usage: build-m5-2.sh <diag|twin|ship>
#   diag  tag M5B2D — linear 48, PNG arena DISABLED (pre-fix
#         routing) + the rung-2 instrumentation (M5PNG requester
#         lines, M5ZMALLINFO/M5ZARENA failure snapshot, COMMIT
#         geometry prints). The conviction-soak build. Gate-only.
#   twin  tag M5B2G — linear 48, full rung-2 fix. The Azahar
#         gate build (the emulator's memory model caps declared
#         heap totals at the proven 144 MiB).
#   ship  tag M5B2 — 96/48 (the proven split), full rung-2 fix.
#         The diag soak's COMMIT probe showed the grant does
#         not support a larger declaration (commit at 96/48
#         already reads 176.7 of the 178.0 MiB limit), and the
#         demand-side purge attempt was tried, measured and
#         reverted (see m5-2-impl.md). Ship == twin
#         configuration, so the gated code is the shipped code.
#
# Rung 2 carries rung 1's whole payload (static jagame, clamp,
# all-linear textures, JPEG enum-ABI fix, workspace arena,
# quiet screens) and adds: the TAG_TEMP_PNG arena (the M5B1
# hardware run died in-game on a 262,144 B PNG decode alloc —
# hardware-verdict-m5-1.md section 3) and the linear heap
# re-split (the 100 failed texture inits are real on hardware).
# Version: -ver 7168 (7.0.0) per the standing rule in
# m5-1-impl.md's addendum (MAJOR field, TMD parse-back verified
# before delivery).
#
# Rung 1 of the settled M5 plan (phase2/advance/m5-plan/m5-plan.md
# §6.2): jagame is linked statically into the client — the full
# code/game set (~114 TUs), code/cgame added to SOURCES, plus
# code/icarus (5 TUs), code/Ratl (ratl.cpp), code/Ravl (CBounds/
# CVec), code/Rufl (hfile/hstring) — with -DSP_GAME applied to the
# jagame objects only (Makefile GAME_OFILES block). The two dispatch
# seams in platform3ds/sys_3ds.cpp are wired: Sys_LoadSPGameDll
# returns the static jagame handle + real GetGameAPI, and
# Sys_LoadFunction resolves dllEntry/vmMain on the game handle.
# Sys_LoadGameDll/Sys_LoadLegacyGameDll stay stubs (nothing on the
# SP path calls them). The baked command line appends +map academy5
# last, so boot drives SV_SpawnServer -> SV_InitGameProgs ->
# CL_InitCGame to CA_ACTIVE; the client boot loop's MAP watchdog
# logs M5 MAP REACHED + post-load zone_details + STACK watermark +
# the CG_S_REGISTERSOUND census (counter in the vendored
# code/client/cl_cgame.cpp).
#
# Save contact: only the two incidental, layout-independent touches
# annotated in plan §6.2 (S): SV_Map_'s autosave-slot wipe
# (SG_WipeSavegame("auto"), a delete) and ge->Init invoked with the
# ordinary map-load values. No .sav is read or written; the
# fixture-save load is a later rung.
#
# The M4-3 enum flag-day is the base-tree precondition (verified for
# rung 0 in m5-0-impl.md; this tree descends from it unchanged).
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) — never increment. Version 5.1.0 per the M5
# rung ladder: -ver 5136 (major 5, minor 1). NOTE: this makerom has
# a recorded habit of dropping minor/micro (see build-m4-5.sh); the
# impl doc records the version parsed back from the shipped CIA's
# TMD, whatever it lands as.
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
# g_headers.h must be a REAL file, not a symlink: GCC resolves its
# "../game/..." relative includes against the physical directory, so
# a symlink into codeJK2 would drag in the JK2 header chain. The
# snapshot's code/game lacks the file (only g_vehicleLoad.cpp uses
# it); the shared Raven header is restored verbatim from codeJK2.
[ -L $M4/code/game/g_headers.h ] && rm $M4/code/game/g_headers.h
[ -e $M4/code/game/g_headers.h ] || cp $OJ/codeJK2/game/g_headers.h $M4/code/game/g_headers.h
for f in $OJ/code/icarus/*; do link $f $M4/code/icarus/$(basename $f); done
for f in $OJ/code/Ratl/*; do link $f $M4/code/Ratl/$(basename $f); done
for f in $OJ/code/Ravl/*; do link $f $M4/code/Ravl/$(basename $f); done
for f in $OJ/code/Rufl/*; do link $f $M4/code/Rufl/$(basename $f); done
link $OJ/code/shared $M4/code/shared
# rd-common: per-file links, EXCEPT tr_image_png.cpp, which is a
# vendored real file in the tree (JK M5 rung 2 instrumentation).
# Convert the old whole-dir symlink if it is still in place.
if [ -L $M4/rd-common ]; then rm $M4/rd-common; fi
mkdir -p $M4/rd-common
for f in $OJ/code/rd-common/*; do b=$(basename $f); [ "$b" = tr_image_png.cpp ] || link $f $M4/rd-common/$b; done
[ -f $M4/rd-common/tr_image_png.cpp ] || { echo "MISSING vendored rd-common/tr_image_png.cpp (JK M5 rung 2)"; exit 1; }

# rd-vanilla: the dir is a whole-dir symlink to m2's tree in the
# base build. Rung 2 vendors tr_image.cpp (early purge) and
# tr_model.cpp (purge call) as real files; link the rest.
if [ -L $M4/rd-vanilla ]; then rm $M4/rd-vanilla; fi
mkdir -p $M4/rd-vanilla
for f in $PWD/m2/rd-vanilla/*; do b=$(basename $f); case "$b" in tr_image.cpp|tr_model.cpp) : ;; *) link $f $M4/rd-vanilla/$b;; esac; done
[ -f $M4/rd-vanilla/tr_image.cpp ] || { echo "MISSING vendored rd-vanilla/tr_image.cpp (JK M5 rung 2)"; exit 1; }
[ -f $M4/rd-vanilla/tr_model.cpp ] || { echo "MISSING vendored rd-vanilla/tr_model.cpp (JK M5 rung 2)"; exit 1; }
# (rd-vanilla handled by the rung-2 per-file vendoring block above)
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

VARIANT="${1:?usage: build-m5-2.sh <diag|twin|ship>}"
case "$VARIANT" in
  diag) tag=M5B2D; JKMAINDEF='-DBUILD_TAG=\"M5B2D\" -DJK_CTRU_LINEAR_HEAP_MB=48'; JKZDEF='-DJK_PNG_ARENA_DISABLE';;
  twin) tag=M5B2G; JKMAINDEF='-DBUILD_TAG=\"M5B2G\" -DJK_CTRU_LINEAR_HEAP_MB=48'; JKZDEF='';;
  ship) tag=M5B2;  JKMAINDEF='-DBUILD_TAG=\"M5B2\" -DJK_CTRU_LINEAR_HEAP_MB=48';  JKZDEF='';;
  *) echo "unknown variant: $VARIANT" >&2; exit 2;;
esac

dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, variant $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 7168
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
