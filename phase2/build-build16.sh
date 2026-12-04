#!/bin/bash
# Builds JK Build 16 (LoadScreen tex2d fix + indexed unique-vertex
# perf candidate; FLOORLOG/TEXLIVE + re-assert + ladder retained)
# .3dsx + .cia. Build 15's M3 world harness + ladder retained.
# New in Build 16:
#   - LOADSCREEN TEX2D FIX (m2 main.cpp, night-shift F2 convicted):
#     LoadScreen saves each unit's GL_TEXTURE_2D enable before its
#     draws and restores it after — Build 15 disabled both units and
#     restored neither, leaving unit0 tex2d=0 all run (TEV stage0
#     passthrough; floor diffuse never sampled; visual test void).
#     The load bar itself is unchanged.
#   - PERF CANDIDATE 1+3 (gl-layer, already in tree, host-verified
#     bit-exact): indexed unique-vertex submission + fetch
#     force-inline/single-unit + fetch-direct-into-VBuf. Default
#     ON; harness A/B-alternates indexedOpt per FRAMET window.
#   - F3 attribute/TEV audit EXONERATED the layer — no fix carried.
#   - FLOORLOG/TEXLIVE + bind-time re-assert stay in as witnesses.
# Title slot JK16 (UniqueId 0x4A4BF in m2/jka-178.rsf).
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

dir=m2 target=jka3ds_build16 tag=BUILD16-M3FLOOR-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
