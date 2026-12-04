#!/bin/bash
# Builds JK Build 12 (M3 + red-smear ladder + FRAMET) .3dsx + .cia
# Build 11's M3 world harness unchanged in content, plus:
#   - GL layer fix (proven, Lane B): drop TexImage2D levels beyond
#     the allocated mip chain — Build 11 wrote 122 of them past
#     texture allocations (heap corruption; prime smear suspect)
#   - red-smear phase ladder (Lane A): 8 s phases P-A lightmap-only,
#     P-B diffuse-only, P-C stock, P-D texcoord sets swapped, with
#     STATELOG + LIGHTMAPDUMP instrumentation
#   - FRAMET section timing (Lane B): front/world/ghoul2/other/
#     present/harness ms per frame in the 10 s summaries
# Audits: m3-redsmear-audit.md, m3-framecost-audit.md.
# Title slot JK12 (UniqueId 0x4A4BB in m2/jka-178.rsf).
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

dir=m2 target=jka3ds_build12 tag=BUILD12-M3LADDER-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
