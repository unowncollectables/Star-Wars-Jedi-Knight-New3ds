#!/usr/bin/env python3
"""
extract_benchdata.py — Jedi Knight 3DS port, Phase 1 tooling.

Reads .glm (Ghoul2 mesh, MDXM v6) files out of the user's own JKA .pk3
archives and emits a compact skinning-benchmark data file (benchdata.bin)
containing ONLY the numbers the on-device Ghoul2 skinning benchmark needs:
per-vertex position, normal, and up to 4 (global bone index, weight) pairs,
for LOD 0 of each requested model.

The .glm walk follows OpenJK's own loader (code/rd-vanilla/tr_ghoul2.cpp,
R_LoadMDXM) and the struct definitions in code/rd-common/mdx_format.h:
  - header mdxmHeader_t (164 bytes)
  - LOD block at ofsLODs: mdxmLOD_t (one int) + numSurfaces int offsets,
    surfaces follow sequentially
  - per surface: mdxmSurface_t fields; verts at surf+ofsVerts (32-byte
    mdxmVertex_t records), bone references at surf+ofsBoneReferences
  - vertex weight unpacking is G2_GetVertWeights / G2_GetVertBoneIndex /
    G2_GetVertBoneWeight from mdx_format.h, verbatim logic.

benchdata.bin format (little-endian):
  char[4]  magic "G2BD"
  u32      version (1)
  u32      numDatasets
  per dataset:
    char[64] name (NUL-padded)
    u32      headerBones   (mdxmHeader_t.numBones, version-check value)
    u32      maxBoneIndex  (largest global bone index referenced)
    u32      numVerts
    u32      numSurfaces
    f32      meanWeights   (mean skinning weights per vertex)
    verts: numVerts x { f32 pos[3], f32 nrm[3],
                        4 x { u8 boneIndex, f32 weight } }
           (unused weight slots have weight 0.0)

The output derives from the user's own game data: keep it workspace-local.
It is delivered to Nate alongside the benchmark build; it is NEVER committed
to the public repo (this tool is what ships instead — anyone with their own
copy of the game can regenerate the data).

Usage:
  extract_benchdata.py <base-folder> <out.bin> [model paths...]
Default models: models/players/kyle/model.glm, models/players/reborn/model.glm
"""
import struct
import sys
import zipfile

MDXM_VERSION = 6
VERTEX_SIZE = 32  # sizeof(mdxmVertex_t)


def find_in_pk3s(base, name):
    for pk in ("assets0.pk3", "assets1.pk3", "assets2.pk3", "assets3.pk3"):
        try:
            z = zipfile.ZipFile(f"{base}/{pk}")
        except FileNotFoundError:
            continue
        if name in z.namelist():
            return z.read(name), pk
    raise FileNotFoundError(name)


def parse_glm(buf):
    (ident, version) = struct.unpack_from("<II", buf, 0)
    if version != MDXM_VERSION:
        raise ValueError(f"MDXM version {version}, expected {MDXM_VERSION}")
    # mdxmHeader_t fields after name[64]+animName[64]
    (anim_index, num_bones, num_lods, ofs_lods,
     num_surfaces, ofs_surf_hier, ofs_end) = struct.unpack_from("<7I", buf, 8 + 128)
    assert ofs_end == len(buf), (ofs_end, len(buf))

    lod = ofs_lods
    lod_ofs_end = struct.unpack_from("<i", buf, lod)[0]
    surf_pos = lod + 4 + num_surfaces * 4  # skip mdxmLOD_t + offset table

    verts_out = []
    total_tris = 0
    max_bone = -1
    weight_sum = 0
    for _ in range(num_surfaces):
        (s_ident, this_idx, ofs_header, num_verts, ofs_verts,
         num_tris, ofs_tris, num_bonerefs, ofs_bonerefs,
         s_ofs_end) = struct.unpack_from("<10i", buf, surf_pos)
        total_tris += num_tris
        bonerefs = struct.unpack_from(f"<{num_bonerefs}i", buf, surf_pos + ofs_bonerefs)
        vbase = surf_pos + ofs_verts
        for vi in range(num_verts):
            off = vbase + vi * VERTEX_SIZE
            nx, ny, nz, px, py, pz = struct.unpack_from("<6f", buf, off)
            packed = struct.unpack_from("<I", buf, off + 24)[0]
            bw = buf[off + 28:off + 32]
            nweights = (packed >> 30) + 1
            slots = []
            total = 0.0
            for wi in range(4):
                if wi < nweights:
                    slot = (packed >> (5 * wi)) & 31
                    bone = bonerefs[slot]
                    if wi == nweights - 1:
                        w = 1.0 - total
                    else:
                        temp = bw[wi] | ((packed >> (12 + wi * 2)) & 0x300)
                        w = temp * (1.0 / 1023.0)
                        total += w
                    slots.append((bone, w))
                    if bone > max_bone:
                        max_bone = bone
                else:
                    slots.append((0, 0.0))
            weight_sum += nweights
            verts_out.append((px, py, pz, nx, ny, nz, slots))
        surf_pos += s_ofs_end
    assert surf_pos == lod + lod_ofs_end, (surf_pos, lod + lod_ofs_end)
    return {
        "header_bones": num_bones,
        "num_surfaces": num_surfaces,
        "verts": verts_out,
        "tris": total_tris,
        "max_bone": max_bone,
        "mean_weights": weight_sum / len(verts_out),
    }


def main():
    base = sys.argv[1]
    out_path = sys.argv[2]
    models = sys.argv[3:] or [
        "models/players/kyle/model.glm",
        "models/players/reborn/model.glm",
    ]
    datasets = []
    for name in models:
        raw, pk = find_in_pk3s(base, name)
        d = parse_glm(raw)
        d["name"] = name
        datasets.append(d)
        print(f"{name} (from {pk}): verts={len(d['verts'])} tris={d['tris']} "
              f"surfaces={d['num_surfaces']} headerBones={d['header_bones']} "
              f"maxBoneIdx={d['max_bone']} meanWeights={d['mean_weights']:.3f}")

    with open(out_path, "wb") as f:
        f.write(b"G2BD")
        f.write(struct.pack("<II", 1, len(datasets)))
        for d in datasets:
            nm = d["name"].encode()[:63]
            f.write(nm + b"\0" * (64 - len(nm)))
            f.write(struct.pack("<4I", d["header_bones"], d["max_bone"],
                                len(d["verts"]), d["num_surfaces"]))
            f.write(struct.pack("<f", d["mean_weights"]))
            for (px, py, pz, nx, ny, nz, slots) in d["verts"]:
                f.write(struct.pack("<6f", px, py, pz, nx, ny, nz))
                for (bone, w) in slots:
                    f.write(struct.pack("<Bf", bone, w))
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main()
