# Phase 0 — Census on Nate's real JKA data

**Run Dec 3, 2026**, against Nate's own Steam/GOG `base/` folder at
`~/workspace/user-data/jka/base/`. This replaces the plan's placeholder
shader percentages (§2, Spike A) and the Round 2 Ghoul2 cost model's two
softest estimates with counted numbers.

Data present and byte-size-verified against the Drive records:
`assets0.pk3` 561,806,019 · `assets1.pk3` 652,804,510 ·
`assets2.pk3` 1,116,384 · `assets3.pk3` 9,282,026 — total ≈ 1.22 GB,
matching Round 1's checksum-verified figure for retail JKA.

Machine-readable outputs alongside this file: `census-full-base.json`
(+ `.log`), `census-assets1.json`, `glm-census.json`.

---

## 1. Shader census (Spike A's placeholder percentages — REPLACED)

Tool: `shader_census.py` (Round 2, task4), run over the whole base folder.
All 3,391 shaders live in `assets1.pk3` (68 `.shader` files);
assets0/2/3 contribute none.

| Bucket | Shaders | Share |
|---|---|---|
| MAPS | 1,608 | 47.4% |
| DEGRADES | 1,782 | 52.6% |
| DIES | **0** | 0% |
| UNKNOWN | 1 | ~0% |

6,786 stages total. Stage-count distribution: 0 stages ×216 (sky/global-only
shaders), 1 ×946, 2 ×1,193, 3 ×787, 4 ×160, 5 ×81, 6 ×8.
**249 shaders (7.3%) have ≥4 stages** — the multipass set that interacts
with PICA's 6 TEV stages and picaGL's missing GL_COMBINE.

### What "DEGRADES" is actually made of (reason frequency over 1,782)

| Reason | Shaders touched | Note |
|---|---|---|
| `rgbgen` (arg-dependent forms) | 857 | Wave/identity approximations — soft degradation, not missing effects |
| `glow` | 659 (467 glow-only) | Raven dynamic-glow keyword. Round 2 flagged dynamic glow as the likeliest *de-facto* DIES (framebuffer post-process the census can't see). **This is the single biggest open shader question.** |
| `tcmod` forms | 160 | e.g. turb — approximated transforms |
| `tcgen` forms | 158 | e.g. environment — approximated |
| `skyparms` | 101 | Cloud-layer parallax approximated |
| `deformvertexes` | 49 | Vertex deformation — CPU-side substitute or drop |
| `alphagen` forms | 44 | e.g. portal |
| `surfacesprites` | 39 | Grass/reed sprites — geometry substitute |
| `videomap` | 13 | RoQ-on-surface shaders |
| `portal` | 6 | True portal surfaces — need second pass / substitute |

The one UNKNOWN is `textures/tests/mirror_floor` in `shaders/test.shader`
— a leftover Raven test shader (portal mirror), not shipping content.

### Reading vs the plan

- **Zero DIES is the headline.** Nothing in retail JKA uses a shader
  feature that is architecturally impossible on PICA200 by keyword
  inventory. The plan's Spike A kill line was ">20% of shader scripts
  visibly degrading" *in the Kejim/Tatooine flythroughs* — the raw 52.6%
  DEGRADES figure is **not** comparable to that line: the bulk of it is
  `rgbgen` approximations and `glow`, i.e. effects that render
  *approximately*, not effects that vanish. The flythrough-visible subset
  is what Spike A measures on hardware; the census says the raw material
  is far friendlier than the placeholder fear.
- **The one number to watch is `glow`: 659 shaders (19.4% of all
  shaders), 467 of them degrading for no other reason.** If dynamic glow
  cannot be approximated on PICA, those 467 become the de-facto DIES set
  and Spike A's degradation budget needs re-cutting around them (most are
  lamps/switches/consoles — small emissive surfaces where a static
  additive substitute is plausible). Spike A must carry an explicit
  dynamic-glow disposition, per Round 2's revised Step 0.

## 2. Per-BSP inventory (assets0.pk3 — all 57 maps)

Largest levels by BSP file size (the Spike C RAM ladder, real order):

| BSP | MiB | | BSP | MiB |
|---|---|---|---|---|
| taspir2 | 17.17 | | t2_wedge | 13.22 |
| t2_rancor | 16.19 | | vjun3 | 13.08 |
| t3_bounty | 15.08 | | t1_fatal | 12.88 |
| taspir1 | 14.79 | | vjun2 | 12.72 |
| yavin2 | 13.79 | | t3_rift | 12.43 |
| t1_rail | 13.63 | | t3_stamp | 12.16 |
| vjun1 | 13.63 | | kor1 | 11.98 |
| t2_trip | 13.50 | | kor2 | 11.41 |
| hoth2 | 13.32 | | t1_inter (smallest SP) | 0.70 |

Full 57-map list in the run log. SP maps: 33 (incl. academy1–6 at
1.1–3.9 MiB — the natural first rungs of the test ladder); MP maps: 24.
**Spike C's ceiling pair should be taspir2 + t2_rancor**, not the
plan's unnamed "two largest": taspir2 is also a saber-crowd level,
so it double-serves Spike B's survey.

**RoQ inventory — settled for real this time:** 14 `.roq` files in
assets0.pk3, **123.5 MiB total**. (Round 1's "assets2 is the RoQ pack"
impression was wrong: assets2.pk3 is 1.1 MB.) Carry-the-decoder sizing
(~3 MB code+buffers per Round 2 task5) stands; the decode-cost question
is now bounded by 14 known files.

## 3. .glm character census (feeds Round 2 task6's Ghoul2 cost model)

Parser written against OpenJK's own `mdx_format.h` struct definitions
(`mdxmHeader_t`/`mdxmLOD_t`/`mdxmSurface_t`, including the
`mdxmLODSurfOffset_t` table the loader skips before LOD surfaces —
first two hand-rolled attempts failed on exactly this and were fixed
from `tr_ghoul2.cpp`'s `R_LoadMDXM`). **127/127 `.glm` files parsed,
zero warnings** on the final layout.

Headlines:

- **Humanoid skeleton is 53 bones** — median and mode across player
  models (max 61, the howler). Round 2's cost model assumed ~53; confirmed.
- **Typical NPC/player LOD0: ~2,500–3,500 verts, ~3,000–5,000 tris.**
  Player-model median LOD0 = 2,542 verts (77 player models). Named
  examples: jan 4,139 v / 4,956 t; protocol droid 3,427 v; hazardtrooper
  3,312 v.
- **The customizable-Jedi part bins are the outliers:** jedi_hf/zf/tf/
  rm/hm/kdm at **11,569–12,533 LOD0 verts, ~15,000–16,200 tris,
  ~200 surfaces/LOD** — these are aggregates of every customization part,
  never drawn whole in game; they must NOT be used as the per-NPC cost
  basis (a dressed player character is one selection from the bin).
- Non-player heavies: mutant_rancor 3,837 v / 56 bones; rancor-class and
  vehicles are one-off setpieces, not crowd members.
- Saber-crowd planning number (replaces task6's softest estimate):
  **~3,000 verts / 53 bones per engaged NPC at LOD0.** At the cost
  model's ~2.2 ms skinning estimate for 6–8 NPCs, that's the input the
  model was missing; the hidden saber-trace second pass scales with the
  same vert counts.

Full per-model table: `glm-census.json`.

## 4. What waited / what's still open

- Nothing in the census waited on downloads by the end: all four .pk3s
  completed during this pass and the full-base run is final.
- The `.gla` skeleton census (bone counts per animation file, vs the
  .glm header's claim) is not yet run — the .glm `numBones` field is
  documented in-source as a version-check value only. If Spike B wants
  true skeleton sizes, parse `models/players/_humanoid/_humanoid.gla`
  the same way (66 `.gla` files in assets1).
- Per-BSP *runtime* footprint (textures + lightmaps + entities) is a
  Spike C measurement, not a file-size one; the table above is the
  ladder order, not the answer.
