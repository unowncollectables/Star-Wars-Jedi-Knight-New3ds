#!/bin/bash
# Builds the JK M5 rung 2 Gate 1B variant (tag M5B2GBAD): the
# twin configuration (M5B2G) with client_boot.o rebuilt with
# -DM5_BADMAP_PROBE (auto map load targets the deliberately
# missing "jka_missing_map"), so the bad-map path is exercised
# with the full rung-2 payload (PNG arena + early purge) live.
# Mirrors build-m5-1b.sh; run IMMEDIATELY after build-m5-2.sh
# twin, before anything else touches the m4 tree.
set -eu
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
OUT="$PWD/../builds"; mkdir -p "$OUT"
MAKEROM="$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom"
tag=M5B2GBAD
JKMAINDEF='-DBUILD_TAG=\"M5B2G\" -DJK_CTRU_LINEAR_HEAP_MB=48'
echo "=== $tag (twin objects + badmap client_boot.o) ==="
rm -f m4/build/client_boot.o
make -C m4 -j2 JKMAINDEF="$JKMAINDEF" M5BOOTDEF=-DM5_BADMAP_PROBE
cp m4/jka3ds_m5b1.elf dist/$tag.elf
cp "$HOME/workspace/programme-support/icons/smdh/jk.icn" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf m4/jka-178.rsf -icon dist/$tag.icn -target t -ver 7168
echo "built: $OUT/jka3ds-$tag.cia"
