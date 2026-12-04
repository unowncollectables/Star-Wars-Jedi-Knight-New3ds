#!/bin/bash
# Builds JK Build 13 (M3 noise + Ghoul2-flush diagnostics) .3dsx + .cia
# Build 12's M3 world harness + ladder retained (the ladder's phases are
# the noise discriminator; Build 12's photos could not be attributed to
# phases, so the card asks for one photo per phase in the NPC view).
# New in Build 13:
#   - TEXSUM (GL layer): FNV-1a checksums of the converted level-0
#     buffer, the staged (swizzled) level-0 buffer handed to
#     C3D_TexLoadImage, and the renderer's own level-1 buffer, for the
#     first 20 textures >=128x128 — comparable against the host-side
#     verification in m3-noise-hostcheck.md.
#   - Ghoul2 flush sub-sections (Lane B): FRAMET splits the ghoul2
#     section into RB_SurfaceGhoul total / stage-iterator flush /
#     layer submit (emitState vs drawChunks) + submit/state counters.
#   - Log path corrected: Build 12 still wrote build11.log; Build 13
#     writes sdmc:/jka/build13.log.
# Audits: m3-noise-hostcheck.md, m3-ghoul2-flush-audit.md.
# Title slot JK13 (UniqueId 0x4A4BC in m2/jka-178.rsf).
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

dir=m2 target=jka3ds_build13 tag=BUILD13-M3DIAG-178
echo "=== $tag ($dir) ==="
make -C "$dir" clean >/dev/null 2>&1 || true
make -C "$dir" -j2
cp "$dir/$target.3dsx" "$OUT/jka3ds-$tag.3dsx"
cp "$dir/$target.elf" dist/$tag.elf
"$DEVKITPRO/tools/bin/smdhtool" --create "Jedi Knight 3DS" "$tag" "Ghost" "$dir/icon.png" dist/$tag.icn
"$MAKEROM" -f cia -o "$OUT/jka3ds-$tag.cia" -elf dist/$tag.elf -rsf "$dir/jka-178.rsf" -icon dist/$tag.icn -target t -ver 0
echo "built: $OUT/jka3ds-$tag.cia + .3dsx"
ls -la "$OUT"
