#!/bin/bash
# Builds the JK M5B8 SHIP build (tag M5B8) on the base tree.
#
# M5B8 = M5B7 whole (its memory layout is hardware-PROVEN — the
# first M5 run since M5B3 with zero allocator deaths; the hunk
# region served the exact 1,142,214 B request that killed M5B6;
# the layout is NOT disturbed) PLUS:
#   1. THE PRINTF CRASH FIX (hardware-verdict-m5-7.md — dump 38:
#      M5B7's hardware run died in character creation's precache
#      when CL_RefPrintf -> Q_vsnprintf -> _svfprintf_r fed a %s
#      the integer 2 and __utf8_mbtowc walked address 0x2). The
#      source audit (m5-8-impl.md) did NOT convict a specific
#      precache call site — every direct ri.Printf in
#      precache-reachable renderer code is type-correct on its
#      face — but it convicted a live defect cluster of the exact
#      class: M5B7's own seven skinning prints in tr_ghoul2.cpp
#      called ri.Printf WITHOUT the print_level argument (format
#      string in the level slot, first integer in the format
#      slot). They never executed in the crash run (zero SKIN
#      lines; worker never created; their corruption faults
#      reading the format itself, not in mbtowc), so they are
#      fixed as surfaced suspicious sites, not as the convicted
#      site. AND the funnel is hardened: CL_RefPrintf
#      (cl_main.cpp) now logs "M5B8 FUNNEL level fmt w0 w1" —
#      the format-string pointer and the first two vararg words
#      as integers, via a va_copy peek — BEFORE formatting, so
#      any recurrence names its caller in the log instead of
#      dying anonymous in libc (verdict §9.1's ask).
#   2. WORKER CORE ORDER (tr_ghoul2.cpp JKA_SkinEnsureWorker):
#      core 2 FIRST, then core 1. M5B7's hardware run proved
#      this console refuses core 1 (rc=0xe0a01839 — the same
#      refusal Jak's loader and Sam's port met) and grants
#      core 2; Azahar grants both, which masked the order.
#      Probe-verified grants still gate the choice.
#   3. Instrument strings relabelled to M5B8 (skin prints,
#      COREPROBE/CENSUS — those now derive from BUILD_TAG —
#      HUNKCENSUS/HUNKREGION/BIGSLOT/BSPSLOT, TEXSUBCHK,
#      PREVIEWDRAW). Log is m5b8.log; bottom screen shows the
#      tag; TAG/VER below are the single source.
# See phase2/m5-8-impl.md.
#
# M5B7 (the base, inherited whole) =
# M5B6 whole (BSP slot, three arenas, ETC1 + deferred
# build, ring staging, single-level, copy release, TEXSUBCHK +
# PREVIEWDRAW, parachute LOAD STARTED rider) PLUS:
#   1. CORE CENSUS + PROOF OF GRANT (source/main.cpp): raw
#      svcCreateThread probes for cores 1/2 (Sam's B22 pattern —
#      a core counts only when a probe thread is created AND
#      runs; the affinity-mask readback is logged, never
#      interpreted) and a thread/core census at boot, menu and
#      MAP REACHED. Nate's steer: "if star wars is same way fix
#      that shit" — gameplay was single-core; the Dec 4
#      utilisation audit measured core 1 never running a thread
#      and Ghoul2 skinning at 52-55 ms of the ~80 ms character
#      frame.
#   2. SECOND-CORE GHOUL2 SKINNING (rd-vanilla/tr_ghoul2.cpp —
#      the Phase-1 A5 fix, finally built): bone-snapshot jobs on
#      the proven second core; ONE factored loop serves both the
#      serial path and the worker, so output is identical by
#      construction. Proof in the binary: SKINCHK dual-computes
#      the first surfaces of every process in both cvar
#      settings, jk_skin_verify dual-computes every surface,
#      SKINFRAME logs a submission-ordered FNV. Cvars:
#      jk_skin_split (default 1), jk_skin_verify (default 0).
#      Drain at the top of RB_EndSurface (tr_shade.cpp).
#   4. HUNK-CLASS RELIEF + THE NAMED GIANTS (z_memman_pc.cpp,
#      Item 4 — re-scoped by hardware-verdict-m5-6.md Part II,
#      which supersedes Part I's §11): the wall is LOWER and
#      EARLIER — M5B6 proper died in model PRECACHE on
#      Z_Malloc 1,142,214 B TAG_HUNKALLOC with 25,441,048 B
#      free in 6,507 blocks (fragmentation, not exhaustion),
#      and the BSP read was never reached (slot serves=0).
#      Part I's 4,869,520 B post-BSP death (R_LoadPlanes'
#      yavin1 planes request, convicted by arithmetic) is
#      the same tag's disease at a later phase. Final shape,
#      after the build's own six-run census gate (impl doc
#      tells the whole relay): each giant load request gets
#      a named reservation, and ordinary traffic keeps the
#      heap. (a) a fourth JKArena — a 13 MiB TAG_HUNKALLOC
#      region backed eagerly at Com_Init, HUNKCENSUS/
#      HUNKREGION census lines (precache peak measured
#      2,915,782 B; the world tail is statically sized).
#      (b) a 12 MiB big-file slot for _humanoid.gla's
#      11,802,401 B precache read — the gate died on it with
#      27 MB free before this existed. (c) CM's cached disk
#      image (8,153,500 B) claims the M5B6 BSP slot at
#      server init — the renderer consumes it from there
#      (the engine's designed hand-off); the hinted renderer
#      read remains the no-cache fallback. (d) the arena
#      trade, priced (§II.11.2 + gate runs 3-5): the
#      FILESYS arena's backing is RETIRED to 0 (accounting
#      and per-serve attribution stay) — its reserved
#      megabytes starved the heap worse than the churn it
#      quarantined, and every hardware load death in the
#      M5 line was a named giant, never the churn. The GLM
#      pins the accounting named (1,436,573 + 1,342,993
#      permanent, 1,264,357 frees late) classify as
#      session-lifetime character residency. Workspace/PNG
#      arenas 6 -> 5 MiB (census-covered). The BSP slot
#      keeps 18 MiB (census-bound by taspir2.bsp).
#   5. SELF-IDENTIFYING BUILD (Item 5): the log filename
#      carries the tag (sdmc:/jka/m5b7.log), the bottom-screen
#      status shows the tag at boot and menu, and TAG/VER below
#      are the single source the -DBUILD_TAG and the makerom
#      -ver both derive from — they cannot drift apart.
# See phase2/m5-7-impl.md.
#
# Gate twins (VARIANT=splitoff|census) are diagnostic
# configurations only and NEVER ship (the rung-2
# JK_PNG_ARENA_DISABLE precedent): splitoff bakes
# jk_skin_split 0 for the A/B gate; census bakes +map yavin1
# + jk_skin_verify 1 to measure the hunk census on the real
# load path. The ship binary's load leg stays hardware-first.
#
# Configuration is the M5B3 ship configuration
# (JK_CTRU_LINEAR_HEAP_MB=48, JKZDEF empty) so the gated code
# is the shipped code.
#
# FROZEN TITLE IDENTITY: UniqueId 0x4A4C2 / CTR-P-JKM4 (title
# 0x0004000004A4C200) — never increment. Version -ver 12288
# (13.0.0) per the standing MAJOR-field rule in m5-1-impl.md's
# addendum; the TMD is parsed back from the shipped CIA before
# delivery (calibration: M5B1=5120, M4-6=6144, M5B2=7168,
# M5B5=10240, M5B6=11264, M5B7=12288).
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

# Item 5(c): TAG and VER are the single source of truth — the
# -DBUILD_TAG define (which drives the log filename, the log
# header and the bottom-screen status) and the makerom -ver
# stamp both derive from these two lines, so they can never
# drift apart. VER is the MAJOR-field stamp: 13.0.0 = 13 << 10.
TAG=M5B8
VER=13312
VARIANT=${VARIANT:-ship}
M5BOOTDEF=''
case "$VARIANT" in
  ship)     ;;
  splitoff) TAG=M5B8S; M5BOOTDEF='-DJK_GATE_SPLIT_OFF' ;;
  census)   TAG=M5B8C; M5BOOTDEF='-DJK_GATE_CENSUS' ;;
  *) echo "unknown VARIANT=$VARIANT (ship|splitoff|census)"; exit 2 ;;
esac
tag=$TAG
JKMAINDEF="-DBUILD_TAG=\\\"$TAG\\\" -DJK_CTRU_LINEAR_HEAP_MB=48"
JKZDEF=''
dir=m4 target=jka3ds_m5b1
echo "=== $tag ($dir, rung 8 $VARIANT) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2 JKMAINDEF="$JKMAINDEF" JKZDEF="$JKZDEF" M5BOOTDEF="$M5BOOTDEF"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
echo "icon: dist/$tag.icn = programme-support/icons/smdh/jk.icn (md5 $(md5sum dist/$tag.icn | cut -d' ' -f1))"
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver $VER
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
