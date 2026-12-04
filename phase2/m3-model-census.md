# M3 Model Census — Ghoul2 Characters in the World (Lane A, data only)

Date: 2026-12-04. Pure data census of Nate's retail Jedi Academy archives on the VM.
No game data was copied anywhere; every number below was parsed in-memory from the pk3s.

## Sources & method

- Archives (pk3 = zip), precedence high → low: `assets3.pk3`, `assets2.pk3`, `assets1.pk3`, `assets0.pk3`
  in `~/workspace/user-data/jka/base/`. Every file cited below resolves to exactly one archive
  under that precedence; the archive is named per item.
- GLM/GLA structs: the task brief pointed at `code/qcommon/qfiles.h`, but that file contains only
  the MD3 and BSP structs. The Ghoul2 structs actually live in
  `~/workspace/research_notes/jedi-knight-deep/round2/downloads/OpenJK/code/rd-common/mdx_format.h`
  (`mdxmHeader_t`, `mdxmSurfHierarchy_t`, `mdxmLOD_t`, `mdxmSurface_t`, `mdxmVertex_t`, `mdxaHeader_t`),
  and the BSP structs (`dheader_t`, `LUMP_ENTITIES = 0`) are in `qfiles.h` as briefed.
  Loader cross-check: `code/rd-vanilla/tr_ghoul2.cpp` (`R_LoadMDXM`) — surface hierarchy records are
  sequential from `ofsSurfHierarchy` (record size 144 + 4×numChildren), each LOD is
  `mdxmLOD_t` + `numSurfaces` surface-offset ints + sequential `mdxmSurface_t` records
  (10 ints each, chained by `ofsEnd`). All parses validated: `ofsEnd` == file size for every
  GLM/GLA, and every LOD's surface chain lands exactly on the next LOD / EOF.
- GLM ident: bytes `2LGM` (MDXM_IDENT, stored little-endian), version **6** for every model below.
  GLA ident: bytes `2LGA`, version **6**.
- Skin semantics — three different things that all look like "off", kept separate in this census:
  1. **Explicit skin-off**: a `model_default.skin` line mapping a surface to `*off`. Only then is a
     surface switched off *by the skin*.
  2. **Absent from the skin**: a surface with no skin line at all is not textured/rendered as a
     normal surface. For these models that is exactly the `*`-prefixed bolt/tag surfaces
     (3 verts / 1 tri each) plus, for Kyle/Reborn, `stupidtriangle_off`.
  3. **`*_off` cap surfaces** (e.g. `torso_cap_head_off`): despite the name these are **not off in
     the default skin** — every one of them is mapped in `model_default.skin` to
     `models/players/stormtrooper/caps.tga`. The `_off` suffix / hierarchy flag `0x2`
     (`G2SURFACEFLAG_OFF`) is the Ghoul2 "show this cap when the limb is severed" mechanism;
     the loader strips the `_off` suffix from the name at load. Do not budget them as hidden.

---

## 1. Kyle + Reborn model census

### 1.1 Kyle — `models/players/kyle/model.glm` (assets1.pk3)

| Field | Value |
|---|---|
| File size | 394,276 bytes |
| Header `name` | `model.glm` |
| Header `animName` | `models/players/_humanoid/_humanoid` |
| Header `animIndex` | 0 (filled in at runtime; carcass default) |
| `numBones` | **53** |
| `numLODs` | **4** |
| `numSurfaces` (per LOD, hierarchical) | **82** |
| `ofsLODs` / `ofsSurfHierarchy` / `ofsEnd` | 12,624 / 492 / 394,276 (= file size ✓) |

Per-LOD totals (all 82 surfaces present in every LOD):

| LOD | Surfaces | Total verts | Total tris | Bone refs / surface (min–max) |
|---|---|---|---|---|
| 0 | 82 | **2,920** | **2,948** | 1–10 |
| 1 | 82 | 2,146 | 1,953 | 1–10 |
| 2 | 82 | 1,264 | 887 | 1–10 |
| 3 | 82 | 895 | 509 | 1–9 |

Default-skin visible geometry at LOD0 (only the 35 skin-mapped surfaces): **2,779 verts / 2,901 tris**.
The difference vs. the LOD0 total is 46 bolt/tag surfaces × 1 tri + `stupidtriangle_off` (1 tri).

Skin files present (all in assets1.pk3): `model_default.skin`, `model_blue.skin`, `model_red.skin`,
`model_menu.skin` (4).

`model_default.skin` — 35 entries, **zero explicit `*off` entries**:

| Surface | Texture |
|---|---|
| hips | models/players/kyle/kyle_legs.tga |
| hips_torso | models/players/kyle/kyle_torso.tga |
| r_leg | models/players/kyle/kyle_legs.tga |
| r_leg_cap_hips_off | models/players/stormtrooper/caps.tga |
| l_leg | models/players/kyle/kyle_legs.tga |
| l_leg_cap_hips_off | models/players/stormtrooper/caps.tga |
| hips_belt | models/players/kyle/kyle_extras.tga |
| torso | models/players/kyle/kyle_torso.tga |
| torso_l_shoulder | models/players/kyle/kyle_torso.tga |
| torso_r_shoulder | models/players/kyle/kyle_torso.tga |
| r_arm | models/players/kyle/kyle_torso.tga |
| r_hand | models/players/kyle/basic_hand.tga |
| r_hand_wrist | models/players/kyle/kyle_torso.tga |
| r_hand_cap_r_arm_off | models/players/stormtrooper/caps.tga |
| r_arm_cap_r_hand_off | models/players/stormtrooper/caps.tga |
| r_arm_cap_torso_off | models/players/stormtrooper/caps.tga |
| l_arm | models/players/kyle/kyle_torso.tga |
| l_hand | models/players/kyle/basic_hand.tga |
| l_hand_wrist | models/players/kyle/kyle_torso.tga |
| l_hand_cap_l_arm_off | models/players/stormtrooper/caps.tga |
| l_arm_cap_l_hand_off | models/players/stormtrooper/caps.tga |
| l_arm_cap_torso_off | models/players/stormtrooper/caps.tga |
| torso_shoulder_pad | models/players/kyle/kyle_extras.tga |
| torso_collar | models/players/kyle/kyle_extras.tga |
| head | models/players/kyle/kyle_head.tga |
| head_face | models/players/kyle/kyle_face.tga |
| head_cap_torso_off | models/players/stormtrooper/caps.tga |
| head_eyes_mouth | models/players/kyle/mouth_eyes.tga |
| torso_cap_head_off | models/players/stormtrooper/caps.tga |
| torso_cap_hips_off | models/players/stormtrooper/caps.tga |
| torso_cap_l_arm_off | models/players/stormtrooper/caps.tga |
| torso_cap_r_arm_off | models/players/stormtrooper/caps.tga |
| hips_cap_l_leg_off | models/players/stormtrooper/caps.tga |
| hips_cap_torso_off | models/players/stormtrooper/caps.tga |
| hips_cap_r_leg_off | models/players/stormtrooper/caps.tga |

Surfaces absent from the default skin (47 = not rendered as normal surfaces):
`stupidtriangle_off` plus all 46 `*` bolt/tag surfaces:
`*r_leg_calf, *r_leg_cap_hips, *r_leg_foot, *l_leg_calf, *l_leg_cap_hips, *l_leg_foot, *r_hand,
*r_hand_cap_r_arm, *r_arm_cap_r_hand, *r_arm_cap_torso, *r_arm_elbow, *l_hand, *l_hand_cap_l_arm,
*l_arm_cap_l_hand, *l_arm_cap_torso, *l_arm_elbow, *head_back, *head_cap_torso, *head_eyes,
*head_front, *head_left, *head_right, *head_top, *back, *chestg, *hip_bl, *hip_br, *hip_fl,
*hip_fr, *hip_l, *hip_r, *lchest_l, *lchest_r, *shldr_l, *shldr_r, *torso_cap_head,
*torso_cap_hips, *torso_cap_l_arm, *torso_cap_r_arm, *uchest_l, *uchest_r, *hips_cap_l_leg,
*hips_cap_r_leg, *hips_cap_torso, *hips_l_knee, *hips_r_knee`.

Hierarchy-flagged OFF surfaces (`G2SURFACEFLAG_OFF` 0x2, all the `*_off` caps + root):
`stupidtriangle_off, r_leg_cap_hips_off, l_leg_cap_hips_off, r_hand_cap_r_arm_off,
r_arm_cap_r_hand_off, r_arm_cap_torso_off, l_hand_cap_l_arm_off, l_arm_cap_l_hand_off,
l_arm_cap_torso_off, head_cap_torso_off, torso_cap_head_off, torso_cap_hips_off,
torso_cap_l_arm_off, torso_cap_r_arm_off, hips_cap_l_leg_off, hips_cap_torso_off,
hips_cap_r_leg_off` (17).

Kyle LOD0 per-surface (index, name: verts / tris / bone refs):

| # | Surface | V/T/BR | # | Surface | V/T/BR |
|---|---|---|---|---|---|
| 0 | stupidtriangle_off | 3/1/1 | 41 | head | 248/275/3 |
| 1 | hips | 261/382/8 | 42 | head_face | 306/344/10 |
| 2 | hips_torso | 36/32/2 | 43 | *head_back | 3/1/1 |
| 3 | r_leg | 131/135/2 | 44 | *head_cap_torso | 3/1/1 |
| 4 | *r_leg_calf | 3/1/1 | 45 | *head_eyes | 3/1/1 |
| 5 | *r_leg_cap_hips | 3/1/1 | 46 | *head_front | 3/1/1 |
| 6 | *r_leg_foot | 3/1/1 | 47 | *head_left | 3/1/1 |
| 7 | r_leg_cap_hips_off | 11/7/1 | 48 | *head_right | 3/1/1 |
| 8 | l_leg | 131/135/2 | 49 | *head_top | 3/1/1 |
| 9 | *l_leg_calf | 3/1/1 | 50 | head_cap_torso_off | 16/14/2 |
| 10 | *l_leg_cap_hips | 3/1/1 | 51 | head_eyes_mouth | 166/142/8 |
| 11 | *l_leg_foot | 3/1/1 | 52 | *back | 3/1/1 |
| 12 | l_leg_cap_hips_off | 11/7/1 | 53 | *chestg | 3/1/1 |
| 13 | hips_belt | 179/116/2 | 54 | *hip_bl | 3/1/2 |
| 14 | torso | 200/306/9 | 55 | *hip_br | 3/1/2 |
| 15 | torso_l_shoulder | 27/31/3 | 56 | *hip_fl | 3/1/2 |
| 16 | torso_r_shoulder | 27/31/3 | 57 | *hip_fr | 3/1/2 |
| 17 | r_arm | 66/102/5 | 58 | *hip_l | 3/1/2 |
| 18 | r_hand | 300/233/9 | 59 | *hip_r | 3/1/2 |
| 19 | r_hand_wrist | 29/26/3 | 60 | *lchest_l | 3/1/1 |
| 20 | *r_hand | 3/1/1 | 61 | *lchest_r | 3/1/1 |
| 21 | *r_hand_cap_r_arm | 3/1/1 | 62 | *shldr_l | 3/1/2 |
| 22 | r_hand_cap_r_arm_off | 10/8/2 | 63 | *shldr_r | 3/1/2 |
| 23 | *r_arm_cap_r_hand | 3/1/1 | 64 | *torso_cap_head | 3/1/1 |
| 24 | *r_arm_cap_torso | 3/1/1 | 65 | *torso_cap_hips | 3/1/1 |
| 25 | *r_arm_elbow | 3/1/2 | 66 | *torso_cap_l_arm | 3/1/1 |
| 26 | r_arm_cap_r_hand_off | 10/8/2 | 67 | *torso_cap_r_arm | 3/1/1 |
| 27 | r_arm_cap_torso_off | 8/6/3 | 68 | *uchest_l | 3/1/2 |
| 28 | l_arm | 66/102/5 | 69 | *uchest_r | 3/1/2 |
| 29 | l_hand | 300/233/9 | 70 | torso_cap_head_off | 16/14/2 |
| 30 | l_hand_wrist | 29/26/3 | 71 | torso_cap_hips_off | 16/14/2 |
| 31 | *l_hand | 3/1/1 | 72 | torso_cap_l_arm_off | 8/6/3 |
| 32 | *l_hand_cap_l_arm | 3/1/1 | 73 | torso_cap_r_arm_off | 8/6/3 |
| 33 | l_hand_cap_l_arm_off | 10/8/2 | 74 | *hips_cap_l_leg | 3/1/1 |
| 34 | *l_arm_cap_l_hand | 3/1/1 | 75 | *hips_cap_r_leg | 3/1/1 |
| 35 | *l_arm_cap_torso | 3/1/1 | 76 | *hips_cap_torso | 3/1/1 |
| 36 | *l_arm_elbow | 3/1/2 | 77 | hips_cap_l_leg_off | 11/7/1 |
| 37 | l_arm_cap_l_hand_off | 10/8/2 | 78 | hips_cap_torso_off | 16/14/2 |
| 38 | l_arm_cap_torso_off | 8/6/3 | 79 | hips_cap_r_leg_off | 11/7/1 |
| 39 | torso_shoulder_pad | 47/64/3 | 80 | *hips_l_knee | 3/1/2 |
| 40 | torso_collar | 50/46/4 | 81 | *hips_r_knee | 3/1/2 |

Note on skin texture names: skins reference `.tga` names; the actual image files in the pk3 are
`.jpg` (e.g. `models/players/kyle/kyle_legs.jpg`) — the engine's extension fallback resolves them.
The cap texture is referenced as `models/players/stormtrooper/caps.tga`; no `caps.*` file exists in
the stormtrooper folder in any pk3 (the only caps images in the archives are
`textures/common/caps.jpg` / `caps_glow.jpg` in assets1.pk3).

### 1.2 Reborn — `models/players/reborn/model.glm` (assets1.pk3)

This is the base Reborn (the `Reborn` NPC in `ext_data/npcs/reborn.npc`, `playerModel reborn`,
`customSkin` unset → default skin; the file's textures are the `forc_*` set).

| Field | Value |
|---|---|
| File size | 345,644 bytes |
| Header `name` | `model.glm` |
| Header `animName` | `models/players/_humanoid/_humanoid` |
| Header `animIndex` | 0 |
| `numBones` | **53** |
| `numLODs` | **4** |
| `numSurfaces` | **81** |

| LOD | Surfaces | Total verts | Total tris | Bone refs / surface (min–max) |
|---|---|---|---|---|
| 0 | 81 | **2,318** | **2,878** | 1–10 |
| 1 | 81 | 1,831 | 2,077 | 1–10 |
| 2 | 81 | 1,064 | 970 | 1–10 |
| 3 | 81 | 740 | 569 | 1–10 |

Default-skin visible geometry at LOD0 (34 skin-mapped surfaces): **2,177 verts / 2,831 tris**.

Skin files present (assets1.pk3): `model_default.skin`, `model_blue.skin`, `model_red.skin`,
`model_boss.skin` (4).

`model_default.skin` — 34 entries, **zero explicit `*off` entries**:

| Surface | Texture |
|---|---|
| hips | models/players/reborn/forc_legs.tga |
| hips_torso | models/players/reborn/forc_torso.tga |
| torso | models/players/reborn/forc_torso.tga |
| torso_l_shoulder | models/players/reborn/forc_torso.tga |
| torso_r_shoulder | models/players/reborn/forc_torso.tga |
| r_arm | models/players/reborn/forc_torso.tga |
| r_hand | models/players/reborn/forc_hand.tga |
| r_hand_wrist | models/players/reborn/forc_torso.tga |
| r_hand_cap_r_arm_off | models/players/stormtrooper/caps.tga |
| r_arm_cap_r_hand_off | models/players/stormtrooper/caps.tga |
| r_arm_cap_torso_off | models/players/stormtrooper/caps.tga |
| l_arm | models/players/reborn/forc_torso.tga |
| l_hand | models/players/reborn/forc_hand.tga |
| l_hand_wrist | models/players/reborn/forc_torso.tga |
| l_hand_cap_l_arm_off | models/players/stormtrooper/caps.tga |
| l_arm_cap_l_hand_off | models/players/stormtrooper/caps.tga |
| l_arm_cap_torso_off | models/players/stormtrooper/caps.tga |
| torso_cap_head_off | models/players/stormtrooper/caps.tga |
| torso_cap_hips_off | models/players/stormtrooper/caps.tga |
| torso_cap_l_arm_off | models/players/stormtrooper/caps.tga |
| torso_cap_r_arm_off | models/players/stormtrooper/caps.tga |
| head | models/players/reborn/forc_hood.tga |
| head_cap_torso_off | models/players/stormtrooper/caps.tga |
| head_eyes_mouth | models/players/imperial/mouth_eyes.tga |
| head_face | models/players/reborn/forc_face.tga |
| torso_cowelbase | models/players/reborn/forc_hood.tga |
| hips_cap_l_leg_off | models/players/stormtrooper/caps.tga |
| hips_cap_torso_off | models/players/stormtrooper/caps.tga |
| hips_cap_r_leg_off | models/players/stormtrooper/caps.tga |
| l_leg | models/players/reborn/forc_boots_hips.tga |
| l_leg_cap_hips_off | models/players/stormtrooper/caps.tga |
| r_leg | models/players/reborn/forc_boots_hips.tga |
| r_leg_cap_hips_off | models/players/stormtrooper/caps.tga |
| hips_flaps | models/players/reborn/forc_flap.tga |

Surfaces absent from the default skin (47): `stupidtriangle_off` plus all 46 `*` bolt/tag surfaces
(same bolt set as Kyle: `*r_hand … *r_leg_foot`, full list in §1.1 pattern — Reborn's are:
`*r_hand, *r_hand_cap_r_arm, *r_arm_cap_r_hand, *r_arm_cap_torso, *r_arm_elbow, *l_hand,
*l_hand_cap_l_arm, *l_arm_cap_l_hand, *l_arm_cap_torso, *l_arm_elbow, *back, *chestg, *hip_bl,
*hip_br, *hip_fl, *hip_fr, *hip_l, *hip_r, *lchest_l, *lchest_r, *shldr_l, *shldr_r,
*torso_cap_head, *torso_cap_hips, *torso_cap_l_arm, *torso_cap_r_arm, *uchest_l, *uchest_r,
*head_back, *head_cap_torso, *head_eyes, *head_front, *head_left, *head_right, *head_top,
*hips_cap_l_leg, *hips_cap_r_leg, *hips_cap_torso, *hips_l_knee, *hips_r_knee, *l_leg_calf,
*l_leg_cap_hips, *l_leg_foot, *r_leg_calf, *r_leg_cap_hips, *r_leg_foot`).

Hierarchy-flagged OFF surfaces (17): `stupidtriangle_off, r_hand_cap_r_arm_off,
r_arm_cap_r_hand_off, r_arm_cap_torso_off, l_hand_cap_l_arm_off, l_arm_cap_l_hand_off,
l_arm_cap_torso_off, torso_cap_head_off, torso_cap_hips_off, torso_cap_l_arm_off,
torso_cap_r_arm_off, head_cap_torso_off, hips_cap_l_leg_off, hips_cap_torso_off,
hips_cap_r_leg_off, l_leg_cap_hips_off, r_leg_cap_hips_off`.

Reborn LOD0 per-surface (index, name: verts / tris / bone refs):

| # | Surface | V/T/BR | # | Surface | V/T/BR |
|---|---|---|---|---|---|
| 0 | stupidtriangle_off | 3/1/1 | 41 | *torso_cap_hips | 3/1/1 |
| 1 | hips | 222/382/8 | 42 | *torso_cap_l_arm | 3/1/1 |
| 2 | hips_torso | 36/32/2 | 43 | *torso_cap_r_arm | 3/1/1 |
| 3 | torso | 198/306/9 | 44 | *uchest_l | 3/1/2 |
| 4 | torso_l_shoulder | 27/31/3 | 45 | *uchest_r | 3/1/2 |
| 5 | torso_r_shoulder | 27/31/3 | 46 | torso_cap_head_off | 17/15/4 |
| 6 | r_arm | 66/102/5 | 47 | torso_cap_hips_off | 16/14/2 |
| 7 | r_hand | 204/233/9 | 48 | torso_cap_l_arm_off | 8/6/3 |
| 8 | r_hand_wrist | 29/26/3 | 49 | torso_cap_r_arm_off | 8/6/3 |
| 9 | *r_hand | 3/1/1 | 50 | head | 164/226/3 |
| 10 | *r_hand_cap_r_arm | 3/1/1 | 51 | head_cap_torso_off | 17/15/4 |
| 11 | r_hand_cap_r_arm_off | 10/8/2 | 52 | *head_back | 3/1/1 |
| 12 | *r_arm_cap_r_hand | 3/1/1 | 53 | *head_cap_torso | 3/1/1 |
| 13 | *r_arm_cap_torso | 3/1/1 | 54 | *head_eyes | 3/1/1 |
| 14 | *r_arm_elbow | 3/1/2 | 55 | *head_front | 3/1/1 |
| 15 | r_arm_cap_r_hand_off | 10/8/2 | 56 | *head_left | 3/1/1 |
| 16 | r_arm_cap_torso_off | 8/6/3 | 57 | *head_right | 3/1/1 |
| 17 | l_arm | 66/102/5 | 58 | *head_top | 3/1/1 |
| 18 | l_hand | 204/233/9 | 59 | head_eyes_mouth | 138/142/9 |
| 19 | l_hand_wrist | 29/26/3 | 60 | head_face | 251/347/10 |
| 20 | *l_hand | 3/1/1 | 61 | torso_cowelbase | 122/182/8 |
| 21 | *l_hand_cap_l_arm | 3/1/1 | 62 | *hips_cap_l_leg | 3/1/1 |
| 22 | l_hand_cap_l_arm_off | 10/8/2 | 63 | *hips_cap_r_leg | 3/1/1 |
| 23 | *l_arm_cap_l_hand | 3/1/1 | 64 | *hips_cap_torso | 3/1/1 |
| 24 | *l_arm_cap_torso | 3/1/1 | 65 | hips_cap_l_leg_off | 9/7/1 |
| 25 | *l_arm_elbow | 3/1/2 | 66 | hips_cap_torso_off | 16/14/2 |
| 26 | l_arm_cap_l_hand_off | 10/8/2 | 67 | hips_cap_r_leg_off | 9/7/1 |
| 27 | l_arm_cap_torso_off | 8/6/3 | 68 | *hips_l_knee | 3/1/2 |
| 28 | *back | 3/1/1 | 69 | *hips_r_knee | 3/1/2 |
| 29 | *chestg | 3/1/1 | 70 | l_leg | 84/109/3 |
| 30 | *hip_bl | 3/1/2 | 71 | *l_leg_calf | 3/1/1 |
| 31 | *hip_br | 3/1/2 | 72 | *l_leg_cap_hips | 3/1/1 |
| 32 | *hip_fl | 3/1/2 | 73 | *l_leg_foot | 3/1/1 |
| 33 | *hip_fr | 3/1/2 | 74 | l_leg_cap_hips_off | 9/7/1 |
| 34 | *hip_l | 3/1/2 | 75 | r_leg | 84/109/3 |
| 35 | *hip_r | 3/1/2 | 76 | *r_leg_calf | 3/1/1 |
| 36 | *lchest_l | 3/1/1 | 77 | *r_leg_cap_hips | 3/1/1 |
| 37 | *lchest_r | 3/1/1 | 78 | *r_leg_foot | 3/1/1 |
| 38 | *shldr_l | 3/1/2 | 79 | r_leg_cap_hips_off | 9/7/1 |
| 39 | *shldr_r | 3/1/2 | 80 | hips_flaps | 52/70/5 |
| 40 | *torso_cap_head | 3/1/1 | | | |

### 1.3 Reborn variations the game actually uses

There are **no subfolders under `models/players/reborn/`** — the variations are two separate
sibling model folders, driven by their own `.npc` files (all in assets1.pk3):

#### `reborn_new` — `models/players/reborn_new/model.glm`
Used by NPCs `reborn_new` and `reborn_new2` (the latter with `customSkin blue`) in
`ext_data/npcs/reborn_new.npc`.

| Field | Value |
|---|---|
| File size | 257,292 bytes |
| `animName` | `models/players/_humanoid/_humanoid` (`animIndex` 0) |
| `numBones` | **53** |
| `numLODs` | **3** |
| `numSurfaces` | **73** |

| LOD | Surfaces | Verts | Tris | Bone refs min–max |
|---|---|---|---|---|
| 0 | 73 | **2,240** | **2,986** | 1–10 |
| 1 | 73 | 1,226 | 1,298 | 1–10 |
| 2 | 73 | 884 | 750 | 1–10 |

Default-skin visible LOD0: **2,102 verts / 2,940 tris** (27 skin entries, zero `*off`;
46 surfaces absent — all `*` bolt/tag surfaces; there is no `stupidtriangle_off` in this model).
Skins present: `model_default.skin`, `model_blue.skin`, `model_red.skin` (3).
Default skin maps (surface → texture, all under `models/players/reborn_new/` except caps):
hips/r_leg/l_leg → `legs.tga`; torso → `torso.tga`; r_arm/l_arm → `arms.tga`;
r_hand/l_hand → `hands.tga`; head → `head.tga`; head_face → `head_face.tga`;
head_hat → `head_hat.tga`; all 16 `*_off` caps → `models/players/stormtrooper/caps.tga`.
Heaviest LOD0 surfaces: torso 321/520/10, hips 378/560/7, r_hand & l_hand 216/247/8 each,
head_face 207/332/4.

#### `reborn_twin` — `models/players/reborn_twin/model.glm`
Used by NPCs `DKothos` and `VKothos` in `ext_data/npcs/reborn_twin.npc` (the Korriban twins).

| Field | Value |
|---|---|
| File size | 279,388 bytes |
| `animName` | `models/players/_humanoid/_humanoid` (`animIndex` 0) |
| `numBones` | **53** |
| `numLODs` | **3** |
| `numSurfaces` | **76** |

| LOD | Surfaces | Verts | Tris | Bone refs min–max |
|---|---|---|---|---|
| 0 | 76 | **2,472** | **3,226** | 1–**11** |
| 1 | 76 | 1,346 | 1,420 | 1–11 |
| 2 | 76 | 932 | 793 | 1–11 |

⚠️ **reborn_twin is the one exception to the "max 10 bone refs" pattern**: its `torso` surface
(339 verts / 524 tris) references **11** bones at every LOD. Budget 11, not 10, if the twins are in scope.

Default-skin visible LOD0: **2,334 verts / 3,180 tris** (30 skin entries, zero `*off`;
46 surfaces absent — all `*` bolt/tag surfaces).
Skins present: `model_default.skin`, `model_blue.skin`, `model_red.skin`, `model_boss.skin` (4).
Default skin maps (under `models/players/reborn_twin/` except caps): hips/head/head_face → `torso.tga`
for hips, `head.tga` for head/head_face/head_teeth; hips_lthigh/hips_rthigh/l_leg/r_leg → `legs.tga`;
torso/head_mouth → `torso.tga`; r_arm/l_arm → `arms.tga`; r_hand/l_hand → `hands.tga`;
all 16 `*_off` caps → `models/players/stormtrooper/caps.tga`.

#### Other Reborn-flavoured NPCs (no new geometry)
`ext_data/npcs/` also defines `rebornboss` (playerModel `reborn`, `model_boss.skin` set),
`rebornforceuser`, `rebornacrobat`, `rebornfencer`, `reborn_dual`, `reborn_staff`,
`rebornchiss/rodian/trandoshan/weequay` — these reuse the base `reborn`, `reborn_new`, `chiss`,
`rodian`, `trandoshan` or `weequay` player models with different skins/stats; no additional
Reborn GLMs exist in any pk3.

### 1.4 Skinning-architecture verdict (phase-1 check)

Phase 1 measured 1–10 bone refs per surface. **Verified for Kyle and base Reborn at every LOD
(min 1, max 10)**, and for `reborn_new` (1–10). Exceptions found in the wider census:
`reborn_twin` torso = **11**, `stormtrooper` `torso_body` = **12** (see §4). Per-vertex weights are
capped at 4 by the format itself (`iMAX_G2_BONEWEIGHTS_PER_VERT` in `mdx_format.h`); every bolt/tag
surface is 3 verts / 1 tri / 1–2 bone refs.

---

## 2. Animation — the humanoid GLA

### 2.1 Main GLA — `models/players/_humanoid/_humanoid.gla` (assets1.pk3)

**Exists: yes.** Confirmed as the `animName` of every GLM in §1 and §4
(`models/players/_humanoid/_humanoid`, extension supplied by the loader).

| Field | Value |
|---|---|
| File size | **11,802,400 bytes** |
| Ident / version | `2LGA` / 6 |
| Header `name` | `models/players/_humanoid/_humanoid` |
| `fScale` | 0.64 |
| `numFrames` | **21,376** |
| `numBones` | **53** |
| `ofsFrames` / `ofsSkel` / `ofsCompBonePool` / `ofsEnd` | 9,636 / 312 / 3,408,420 / 11,802,400 (= file size ✓) |

The GLA's 53 bones exactly match the `numBones = 53` declared in every humanoid GLM header —
the GLM-vs-GLA bone-count check the engine does will pass for all models in this census.
Folder companions (assets1.pk3): `_humanoid/animation.cfg`, `_humanoid/animevents.cfg`.

### 2.2 Academy5 cinematic GLA — `models/players/_humanoid_academy5/_humanoid_academy5.gla` (assets1.pk3)

Academy5's intro is a cinematic, and SP precaches a **per-map cinematic GLA** for humanoid NPCs:
`NPC_stats.cpp` builds `"_humanoid_<mapname>"` and precaches
`models/players/_humanoid_academy5/_humanoid_academy5.gla` immediately after the normal GLA
(it hard-errors if the cinematic GLA index is not exactly normal+1). The `BOTH_CIN_*` animations
the academy5 intro script plays come from this file, not the main GLA.

| Field | Value |
|---|---|
| File size | **572,814 bytes** |
| Ident / version | `2LGA` / 6 |
| Header `name` | `models/players/_humanoid_academy5/_humanoid_academy5` |
| `fScale` | 0.64 |
| `numFrames` | **1,111** |
| `numBones` | **53** |
| `ofsEnd` | 572,814 (= file size ✓) |

Companion: `_humanoid_academy5/animation.cfg` (assets1.pk3). Same per-map pattern exists for
~30 other SP maps (`_humanoid_academy1…6`, `_humanoid_kor1`, `_humanoid_vjun1`, …).

---

## 3. Academy5 NPC census — `maps/academy5.bsp` (assets0.pk3, no override in assets1–3)

BSP header: ident bytes `RBSP`, version 1, file size 1,601,176 bytes.
Entity lump = lump 0: offset **1,584,832**, length **5,604 bytes** → **48 entities** total.

Classname histogram (all 48): `ref_tag` ×22, `misc_model_static` ×9, `waypoint_navgoal` ×4,
`waypoint` ×3, `target_scriptrunner` ×2, `info_null` ×2, `worldspawn` ×1, `NPC_Luke` ×1,
`NPC_Player` ×1, `NPC_Kyle` ×1, `target_level_change` ×1, `info_player_start` ×1.

### 3.1 NPC entities (classname contains "NPC") — exactly 3

| # | classname | origin | angle | Other keys |
|---|---|---|---|---|
| 32 | `NPC_Luke` | `-1392 -1104 673` | 270 | `npc_targetname npc_luke1`, `spawnflags 224` |
| 33 | `NPC_Player` | `-1408 -1112 673` | 90 | `npc_targetname npc_jaden1`, `spawnflags 240` |
| 34 | `NPC_Kyle` | `-1372 -1112 672` | 90 | `npc_targetname npc_kyle1`, `spawnflags 240` |

Notes:

- **There is no `NPC_spawner`, no `NPC_Reborn`, and no Reborn of any kind in academy5.**
  Reborn are only *mentioned* in the intro dialogue ("Some of Desann's leftover Reborn were
  with her"). If M3 wants a Reborn standing in the world on this map, that is new placement,
  not something the retail map already spawns.
- **There is exactly one Kyle**: entity 34, `NPC_Kyle` → NPC definition `Kyle` in
  `ext_data/npcs/kyle.npc` (assets1.pk3): `playerModel kyle`, health 1000, CLASS_KYLE.
- `NPC_Luke` → `Luke` in `ext_data/npcs/luke.npc`: `playerModel luke`, health 200, CLASS_LUKE.
  Luke's GLM (`models/players/luke/model.glm`, assets1.pk3): 326,516 bytes, 53 bones, 4 LODs,
  80 surfaces; LOD0 2,208 verts / 2,712 tris, bone refs 1–10; default-skin visible LOD0
  2,067 verts / 2,665 tris; skins: default/blue/red/menu.
- `NPC_Player` → `Player` in `ext_data/npcs/player.npc`: `playerModel player`, CLASS_PLAYER.
  **There is no `models/players/player/model.glm` in any pk3** (searched all four archives) —
  this is the Jaden stand-in for the cinematic; in retail SP its appearance comes from the
  player's customised character, not a fixed GLM. An M3 implementation needs its own decision
  here (e.g. a `jedi_*` customisation build or a fixed stand-in model).
- All three NPCs are cinematic actors: `scripts/academy5/intro.ibi` (target_scriptrunner entity 31,
  `usescript academy5/intro`, targetname `t397`, origin `-1544 264 728`) drives
  `npc_kyle1` / `npc_luke1` / `npc_jaden1` through `BOTH_CIN_*` animations (from the §2.2
  cinematic GLA), look-targets and navgoals (`jadenNav0/1`, `lukeNav0/1` — the
  `waypoint`/`waypoint_navgoal` entities at z≈673–674 around the NPC spawns).
  `scripts/academy5/intro_skip.ibi` references the same three npc_targetnames.

### 3.2 Player spawn

| Entity | origin | angle | Other keys |
|---|---|---|---|
| `info_player_start` (#47) | `-1408 272 728` | 270 | `target t397` (fires the intro scriptrunner) |

That is ~1,384 units south (map −Y→+Y: from y −1112 to y +272) and 55 units above the NPC
cinematic group (z 728 vs 672–673) — the player starts in a different room and the intro
cinematic plays around the three NPCs at the north end.

### 3.3 Other character-relevant entities

None beyond §3.1–3.2. The remaining entities are cinematic cameras (`ref_tag` groups
`newcams`/`oldcams`), the second scriptrunner (`academy5/give_neutral_level3`, entity 18),
`target_level_change` to `+saberMenu` (entity 35), and 9 `misc_model_static` MD3 props
(datapad, binoculars, remote, cups, coffee pot) — no other characters, creatures or droids.

---

## 4. Other humanoid player models — cheap additions

Every model below: GLM exists in assets1.pk3, header version 6, `animName` =
`models/players/_humanoid/_humanoid`, `numBones` = 53 — i.e. **all share the one §2.1 GLA**,
so each is a GLM + skins addition only, no new skeleton or animation data.

| Model | GLM size | LODs / surfaces | LOD0 verts/tris | Bone refs | Default-skin visible LOD0 | Skins | Explicit `*off` in default skin |
|---|---|---|---|---|---|---|---|
| jedi | 415,136 | 4 / 84 | 2,680 / 3,361 | 1–10 | 1,997 v / 2,592 t | default, blue, red, j2, master (5) | `headb`, `headb_face`, `headb_eyes_mouth` (the alternate head — the one real skin-off example in this census) |
| stormtrooper | 370,884 | 4 / 81 | 2,841 / 2,921 | 1–**12** (`torso_body`) | 2,660 v / 2,828 t | default, blue, red, officer (4) | `torso_pauldron` |
| luke | 326,516 | 4 / 80 | 2,208 / 2,712 | 1–10 | 2,067 v / 2,665 t | default, blue, red, menu (4) | none |
| jeditrainer | 359,492 | 4 / 82 | 2,414 / 2,940 | 1–9 | — | default, blue, red (3) | — |
| cultist | 266,748 | 3 / 72 | 2,313 / 3,124 | 1–11 | — | default, blue, red, brown (4) | — |
| shadowtrooper | 357,620 | 4 / 78 | 2,542 / 3,012 | 1–10 | — | default, blue, red (3) | — |
| human_merc | 382,428 | 3 / 83 | 3,219 / 3,860 | 1–11 | — | default, blue, red, key_carrier, racto (5) | — |
| rebel | 397,188 | 4 / 85 | 2,765 / 3,219 | 1–10 | — | default, blue, red (3) | — |
| imperial | 338,148 | 4 / 82 | 2,290 / 2,769 | 1–10 | — | default, blue, red, commander, officer (5) | — |
| jan | 514,892 | 4 / 100 | 4,139 / 4,956 | 1–9 | — | default, blue, red, siege (4) | — (heaviest humanoid GLM in the census) |
| rosh_penin | 286,392 | 3 / 76 | 2,410 / 3,150 | 1–10 | — | default, blue, red (3) | — |
| alora | 316,036 | 3 / 76 | 2,842 / 3,030 | 1–9 | — | default, blue, red (3) | — |
| tavion | 330,892 | 4 / 75 | 2,355 / 2,984 | 1–11 | — | default, blue, red (3) | — |
| desann | 387,600 | 4 / 76 | 2,894 / 3,300 | 1–10 | — | default, blue, red (3) | — |

One-line reads: **jedi** — yes, cheapest named addition (two-head model; default skin keeps head A,
`*off`s head B). **stormtrooper** — yes, but note the 12-bone-ref `torso_body` surface, the widest
in the whole census. All others — same pattern: GLM present, 53 bones, shared `_humanoid` GLA.

## Headline numbers for the hardware test card

- Kyle: 53 bones, 4 LODs, 82 surfaces, LOD0 **2,920 verts / 2,948 tris** (visible 2,779 / 2,901), bone refs **1–10**.
- Reborn: 53 bones, 4 LODs, 81 surfaces, LOD0 **2,318 verts / 2,878 tris** (visible 2,177 / 2,831), bone refs **1–10**.
- reborn_new: 53 bones, 3 LODs, 73 surfaces, LOD0 2,240 / 2,986, bone refs 1–10.
  reborn_twin: 53 bones, 3 LODs, 76 surfaces, LOD0 2,472 / 3,226, bone refs 1–**11**.
- Humanoid GLA: **21,376 frames, 53 bones, 11,802,400 bytes**. Academy5 cinematic GLA: **1,111 frames, 53 bones, 572,814 bytes**.
- Academy5 spawns exactly **3 NPCs** (Luke, Player/Jaden, Kyle) and **no Reborn**;
  player start at `-1408 272 728`, angle 270.
