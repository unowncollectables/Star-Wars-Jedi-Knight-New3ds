#!/bin/bash
# Builds JK Build 9 (M1 state scene: fog LUT, stencil split-pass,
# clear depth/stencil word, depth precision, polygon-offset decal,
# TexEnv env colour) .3dsx + .cia
# Layer changes riding along: PolygonOffset units term folded into
# the MVP z-row (jkaClipRows), jkaGLTexEnvfv added (GL_TEXTURE_ENV_COLOR),
# FOGLUT rebuild log line in fogEmit.
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

echo "=== gl-layer (M1: polygon-offset units fold, TexEnvfv, FOGLUT log) ==="
make -C gl-layer clean >/dev/null
make -C gl-layer -j2

dir=smoke9 target=jka3ds_build9 tag=BUILD9-M1STATE-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
