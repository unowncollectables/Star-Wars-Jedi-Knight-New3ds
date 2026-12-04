#!/bin/bash
# Builds the JK M5 rung 1 Gate 1B variant (tag M5B1BAD) — GATE-ONLY
# artifact, never shipped and never on Nate's card.
#
# Identical to build-m5-1.sh's binary except the baked command line
# asks for a nonexistent map (+map no_such_map_xyz, via
# -DM5_BADMAP_PROBE on client_boot.o only — the Makefile's
# M5BOOTDEF knob). Gate 1B proves the failure path: SV_Map_ prints
# "Can't find map maps/no_such_map_xyz.bsp", the client stays alive
# at the menu, and the run exits cleanly — a bad map name is a
# shrug, never a death (azahar-gate-m5-1.md, Run 1B; m5-plan.md §4
# R1-bridge proof).
#
# Mechanics: reuses the rung-1 build tree's objects; only
# client_boot.o is rebuilt (with the probe define), then the link
# reruns under a different TARGET so the 1A binary is untouched.
# The script finishes by deleting the variant client_boot.o so a
# later plain make can never silently reuse the bad-map object.
# Same frozen title identity (it installs over 1A in the emulator's
# title slot; the two gate runs are sequential).
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

dir=m4 target=jka3ds_m5b1bad tag=M5B1BAD
echo "=== $tag ($dir, gate-only) ==="
rm -f "$dir/build/client_boot.o" "$dir/build/client_boot.d"
make -C "$dir" -j2 TARGET=$target M5BOOTDEF=-DM5_BADMAP_PROBE
# retire the variant object so the tree's next plain build is clean
rm -f "$dir/build/client_boot.o" "$dir/build/client_boot.d"
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 5136
echo "built: $OUT/jka3ds-$tag.cia + .3dsx (gate-only)"
