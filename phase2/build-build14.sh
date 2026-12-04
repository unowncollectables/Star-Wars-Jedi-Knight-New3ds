#!/bin/bash
# Builds JK Build 14 (M3 fetch fast path + floor diagnostic) .3dsx + .cia
# Build 13's M3 world harness + ladder retained.
# New in Build 14:
#   - FETCH FAST PATH (gl_draw.c, m3-flush2-lane-b.md): the per-index
#     fetchVertex loop was ~90 ms of the Ghoul2 flush; the tess layout
#     is now detected per call and copied directly (colour via a
#     256-entry i/255 table), generic path retained as fallback.
#     FRAMET gains lfetchT / lfetchFast% and a SHADE section.
#   - FLOORDIAG (gl_texture.c, m3-noise2-lane-a.md): tex 2097
#     (textures/rift/floor1b — content host-proven bit-exact) is
#     forced to a non-mipmap min filter for this run only, splitting
#     LOD-past-chain sampling from tc-fetch/TEV in one hardware run.
#   - TEXSUM widened: gate 20 -> 64 and caller checksums for every
#     level, so tex 2097 is checksummed on device.
# Audits: m3-flush2-lane-b.md, m3-noise2-lane-a.md.
# Title slot JK14 (UniqueId 0x4A4BD in m2/jka-178.rsf).
set -e
cd "$(dirname "$0")"
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
MAKEROM=${MAKEROM:-$HOME/workspace/sam-3ds-port/tools/project_ctr/makerom/bin/makerom}
OJ=$HOME/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK
OUT=$HOME/workspace/jedi-knight-3ds-port/builds
mkdir -p "$OUT" dist

echo "=== gl-layer ==="
make -C gl-layer clean >/dev/null
make -C gl-layer -j2

echo "=== m2 sibling links (upstream dirs the renderer includes relatively) ==="
for d in game qcommon ghoul2 client icarus Ratl Ragl Ravl Rufl; do
  [ -e "m2/$d" ] || ln -s "$OJ/code/$d" "m2/$d"
done
[ -e m2/rd-common ] || ln -s "$OJ/code/rd-common" m2/rd-common

echo "=== qdeps refresh (unmodified upstream support files) ==="
cp "$OJ/code/qcommon/q_shared.cpp" m2/qdeps/q_shared.cpp
cp "$OJ/code/qcommon/matcomp.cpp"  m2/qdeps/matcomp.cpp
cp "$OJ/shared/qcommon/q_math.c"   m2/qdeps/q_math.c
cp "$OJ/shared/qcommon/q_string.c" m2/qdeps/q_string.c
cp "$OJ/shared/qcommon/q_color.c"  m2/qdeps/q_color.c

dir=m2 target=jka3ds_build14 tag=BUILD14-M3FETCH-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
