#!/usr/bin/env python3
"""
extract_benchdata2.py — Jedi Knight 3DS port, Phase 1 tooling (Build 3).

Emits benchdata2.bin for the skinbench v2: for each requested model and
each LOD, ONLY the surfaces the engine actually transforms — those with
mdxmSurfHierarchy_t.flags == 0 (the others are '*' bolt tags and '*_off'
dismember caps; see phase1/audit-lane-b-engine-path.md §1). Vertices are
sorted by weight count (1, then 2, then >=3) so the benchmark's fast
paths can process each class in a tight loop; per-dataset counts of each
class are stored in the header.

Format walk follows OpenJK's R_LoadMDXM and mdx_format.h, same as
extract_benchdata.py (v1); the surface-hierarchy walk follows
audit-lane-b-onsurface.py. Weight unpacking is v1's verbatim logic.

benchdata2.bin format (little-endian):
  char[4] "G2B2", u32 version (2), u32 numDatasets
  per dataset:
    char[64] name ("<model> lod<L>")
    u32 headerBones, u32 maxBoneIndex, u32 numVerts, u32 numSurfacesON
    f32 meanWeights
    u32 n1, u32 n2, u32 n34   (verts with 1 / 2 / >=3 weights, in order)
    verts: numVerts x { f32 pos[3], f32 nrm[3], 4 x { u8 bone, f32 weight } }

Output derives from the user's own game data: workspace-local, never
committed (this tool is what ships).

Usage: extract_benchdata2.py <base-folder> <out.bin> [model paths...]
"""
import struct
import sys
import zipfile

MDXM_VERSION = 6
VERTEX_SIZE = 32


def find_in_pk3s(base, name):
    for pk in ("assets0.pk3", "assets1.pk3", "assets2.pk3", "assets3.pk3"):
        try:
            z = zipfile.ZipFile(f"{base}/{pk}")
        except FileNotFoundError:
            continue
        if name in z.namelist():
            return z.read(name), pk
    raise FileNotFoundError(name)


def parse_hierarchy(buf, ofs_surf_hier, num_surfaces):
    hier = []
    p = ofs_surf_hier
    for _ in range(num_surfaces):
        name = buf[p:p + 64].split(b"\0")[0].decode()
        flags, = struct.unpack_from("<I", buf, p + 64)
        parent, num_children = struct.unpack_from("<2i", buf, p + 136)
        hier.append((name, flags))
        p += 144 + num_children * 4
    return hier


def parse_lod_verts(buf, surf_pos, num_surfaces, on_flags):
    """Walk one LOD's surfaces; return verts of ON surfaces only."""
    verts_out = []
    max_bone = -1
    weight_sum = 0
    for si in range(num_surfaces):
        (s_ident, this_idx, ofs_header, num_verts, ofs_verts,
         num_tris, ofs_tris, num_bonerefs, ofs_bonerefs,
         s_ofs_end) = struct.unpack_from("<10i", buf, surf_pos)
        if on_flags[si]:
            bonerefs = struct.unpack_from(f"<{num_bonerefs}i", buf,
                                          surf_pos + ofs_bonerefs)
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
                verts_out.append((nweights, (px, py, pz, nx, ny, nz, slots)))
        surf_pos += s_ofs_end
    return verts_out, max_bone, weight_sum


def parse_glm_all_lods(buf):
    (ident, version) = struct.unpack_from("<II", buf, 0)
    if version != MDXM_VERSION:
        raise ValueError(f"MDXM version {version}, expected {MDXM_VERSION}")
    (anim_index, num_bones, num_lods, ofs_lods,
     num_surfaces, ofs_surf_hier, ofs_end) = struct.unpack_from("<7I", buf, 8 + 128)
    assert ofs_end == len(buf), (ofs_end, len(buf))
    hier = parse_hierarchy(buf, ofs_surf_hier, num_surfaces)
    on_flags = [f == 0 for (_, f) in hier]
    n_on = sum(on_flags)

    datasets = []
    lod = ofs_lods
    for L in range(num_lods):
        lod_ofs_end = struct.unpack_from("<i", buf, lod)[0]
        surf_pos = lod + 4 + num_surfaces * 4
        verts, max_bone, weight_sum = parse_lod_verts(buf, surf_pos,
                                                      num_surfaces, on_flags)
        # sort by weight class: 1, 2, >=3 (stable within class)
        verts.sort(key=lambda t: min(t[0], 3))
        n1 = sum(1 for t in verts if t[0] == 1)
        n2 = sum(1 for t in verts if t[0] == 2)
        n34 = len(verts) - n1 - n2
        datasets.append({
            "lod": L,
            "header_bones": num_bones,
            "num_surfaces_on": n_on,
            "verts": [t[1] for t in verts],
            "max_bone": max_bone,
            "mean_weights": weight_sum / len(verts) if verts else 0.0,
            "n1": n1, "n2": n2, "n34": n34,
        })
        lod += lod_ofs_end
    return datasets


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
        short = name.split("/")[-2]  # kyle / reborn
        for d in parse_glm_all_lods(raw):
            d["name"] = f"{short} lod{d['lod']}"
            datasets.append(d)
            print(f"{d['name']} (from {pk}): verts={len(d['verts'])} "
                  f"surfacesON={d['num_surfaces_on']} "
                  f"headerBones={d['header_bones']} maxBoneIdx={d['max_bone']} "
                  f"meanWeights={d['mean_weights']:.3f} "
                  f"n1={d['n1']} n2={d['n2']} n34={d['n34']}")

    with open(out_path, "wb") as f:
        f.write(b"G2B2")
        f.write(struct.pack("<II", 2, len(datasets)))
        for d in datasets:
            nm = d["name"].encode()[:63]
            f.write(nm + b"\0" * (64 - len(nm)))
            f.write(struct.pack("<4I", d["header_bones"], d["max_bone"],
                                len(d["verts"]), d["num_surfaces_on"]))
            f.write(struct.pack("<f", d["mean_weights"]))
            f.write(struct.pack("<3I", d["n1"], d["n2"], d["n34"]))
            for (px, py, pz, nx, ny, nz, slots) in d["verts"]:
                f.write(struct.pack("<6f", px, py, pz, nx, ny, nz))
                for (bone, w) in slots:
                    f.write(struct.pack("<Bf", bone, w))
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main()
