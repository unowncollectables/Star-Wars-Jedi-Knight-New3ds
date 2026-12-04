#!/bin/bash
# Builds JK Build 5 (Spike A smoke v2: VRAM texture-upload fix) .3dsx + .cia
# Layer fix: gl_texture.c stages tiled levels on the heap and uploads via
# C3D_TexLoadImage (Build 4 died CPU-writing a VRAM texture; VRAM is mapped
# read-only in the CIA RSF — see phase2/crash-analysis-build4.md).
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

echo "=== gl-layer (with the TexLoadImage upload fix) ==="
make -C gl-layer clean >/dev/null
make -C gl-layer -j2

dir=smoke5 target=jka3ds_build5 tag=BUILD5-SMOKEB-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
