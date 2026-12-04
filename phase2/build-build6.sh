#!/bin/bash
# Builds JK Build 6 (Spike A ladder: clip-space fix verification) .3dsx + .cia
# Layer fix: gl_core.c uploadMvp rewritten (jkaClipRows) — PICA clip z is
# [-1,0] not [0,1] (Build 5 z-clipped every fragment); tilt is a row swap,
# uniform rows upload verbatim (see phase2/clip-space-analysis-build6.md).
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

dir=smoke6 target=jka3ds_build6 tag=BUILD6-LADDER-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
