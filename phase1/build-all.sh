#!/bin/bash
# Builds JK Builds 1+2 (.3dsx + .cia) into ~/workspace/jedi-knight-3ds-port/builds/
# Toolchain: devkitARM (ELF/3DSX) + makerom built from Project_CTR source
# (same makerom the Serious Sam Build 0 CIAs were built with).
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

build_one() {
  local dir="$1" target="$2" tag="$3" title="$4"
  echo "=== $tag ($dir) ==="
  make -C "$dir" clean >/dev/null 2>&1 || true
  make -C "$dir" -j2
  cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
  cp "$dir/$target.elf" dist/$tag.elf
  "$DEVKITPRO/tools/bin/smdhtool" --create "$title" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
  # No HOME-menu banner animation (bannertool unavailable in this
  # environment — same as Sam Build 0); makerom accepts the NCCH without
  # -banner and FBI installs the CIA fine.
  "$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
  echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
}

build_one probe     jka3ds_build1 BUILD1-PROBE-178     "Jedi Knight 3DS"
build_one skinbench jka3ds_build2 BUILD2-SKINBENCH-178 "Jedi Knight 3DS"
cp benchdata/benchdata.bin "$OUT/benchdata.bin"
ls -la "$OUT"
