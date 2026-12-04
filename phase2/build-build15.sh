#!/bin/bash
# Builds JK Build 15 (M3 floor hunt: FLOORLOG/TEXLIVE + bind-time
# texture re-assert + load progress bar) .3dsx + .cia
# Build 14's M3 world harness + ladder retained.
# New in Build 15:
#   - FLOORLOG/TEXLIVE (gl_texture.c + gl_core.c): the C3D_Tex
#     struct fields and the texture memory contents for tex 2097
#     (textures/rift/floor1b, the static floor) and the control
#     tex 2098 (walls) are read back at draw time — the two things
#     TEXSUM never checked (it only checksummed staging buffers).
#   - BIND-TIME RE-ASSERT (gl_texture.c jkaTexReassert, called from
#     emitState): every bound texture's GPU-visible C3D_Tex fields
#     (data, fmt, size, dim, lod, wrap/filter param) are rewritten
#     from the layer's own records immediately before C3D_TexBind.
#     FLOORDIAG removed (Build 14 exonerated the LOD/mip path).
#   - LOAD PROGRESS (m2 main.cpp LoadScreen): stage bar at the real
#     load-stage boundaries (Nate, Dec 4: no black-screen loads).
# Title slot JK15 (UniqueId 0x4A4BE in m2/jka-178.rsf).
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

dir=m2 target=jka3ds_build15 tag=BUILD15-M3FLOOR-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
