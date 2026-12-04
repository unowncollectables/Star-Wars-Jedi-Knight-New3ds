# M2 — Map selection inventory: first real Jedi Academy BSP render

**Lane:** data inventory for M2 (render a real Jedi Academy map on the New 3DS).
**Date:** Dec 3, 2026 (run Dec 4, 01:14 EST session; data as on disk).
**Sources (read-only):** `~/workspace/user-data/jka/base/assets{0,1,2,3}.pk3` listed
directly with python3 `zipfile`, cross-checked against
`~/workspace/jedi-knight-3ds-port/phase0/census-full-base.json` / `census.md`.
No game data was copied into the workspace — this file is inventory text only;
the one extraction made (entity lump) lives in `/tmp/jka-m2/`.

> **Correction to the task brief's format assumption:** retail JKA BSPs are **not**
> `"IBSP"` version 46. Every BSP sampled (smallest handful + recommendation) starts
> with magic **`RBSP`, version 1** — Raven's BSP variant (OpenJK's `RBSP` loader path).
> The lump directory still starts at byte 8 and lump 0 is still Entities, so the
> entity extraction in §4 works exactly as briefed — but the M2 loader must dispatch
> on `RBSP`/v1, not `IBSP`/46, and must use Raven's lump struct sizes (e.g. vertex
> 40 B, texture 72 B), not vanilla Q3's.

## 1. Every `maps/*.bsp`, sorted ascending by uncompressed size

61 entries total: **57 in assets0.pk3 + 4 in assets3.pk3**. assets1.pk3 and
assets2.pk3 contain no BSPs. The 4 assets3 entries are **re-issues of MP CTF maps
that also exist in assets0** (`mp/ctf1`, `ctf2`, `ctf4`, `ctf5`, at different
sizes) — assets3 is the retail patch pk3, so in normal engine load order the
assets3 versions override the assets0 ones. Unique map names: 57.

| # | BSP | Uncompressed bytes | MiB | Source pk3 | Zip compressed bytes |
|---|---|---|---|---|---|
| 1 | `maps/t1_inter.bsp` | 730,168 | 0.70 | assets0.pk3 | 65,284 |
| 2 | `maps/mp/duel4.bsp` | 1,167,576 | 1.11 | assets0.pk3 | 262,884 |
| 3 | `maps/academy5.bsp` | 1,601,176 | 1.53 | assets0.pk3 | 128,874 |
| 4 | `maps/academy3.bsp` | 1,601,976 | 1.53 | assets0.pk3 | 129,957 |
| 5 | `maps/academy2.bsp` | 1,606,072 | 1.53 | assets0.pk3 | 134,574 |
| 6 | `maps/academy4.bsp` | 1,687,236 | 1.61 | assets0.pk3 | 131,788 |
| 7 | `maps/academy1.bsp` | 1,770,292 | 1.69 | assets0.pk3 | 132,680 |
| 8 | `maps/mp/duel3.bsp` | 2,456,616 | 2.34 | assets0.pk3 | 708,048 |
| 9 | `maps/mp/duel7.bsp` | 2,730,040 | 2.60 | assets0.pk3 | 561,681 |
| 10 | `maps/mp/duel1.bsp` | 3,036,068 | 2.90 | assets0.pk3 | 462,418 |
| 11 | `maps/mp/duel10.bsp` | 3,778,576 | 3.60 | assets0.pk3 | 1,229,285 |
| 12 | `maps/academy6.bsp` | 4,098,704 | 3.91 | assets0.pk3 | 403,808 |
| 13 | `maps/mp/ffa1.bsp` | 4,617,652 | 4.40 | assets0.pk3 | 1,337,043 |
| 14 | `maps/mp/duel9.bsp` | 5,004,800 | 4.77 | assets0.pk3 | 1,075,488 |
| 15 | `maps/mp/duel8.bsp` | 5,689,552 | 5.43 | assets0.pk3 | 1,295,285 |
| 16 | `maps/mp/duel2.bsp` | 6,073,332 | 5.79 | assets0.pk3 | 779,899 |
| 17 | `maps/mp/duel5.bsp` | 6,900,108 | 6.58 | assets0.pk3 | 1,161,840 |
| 18 | `maps/mp/ffa4.bsp` | 7,430,960 | 7.09 | assets0.pk3 | 1,917,758 |
| 19 | `maps/mp/ctf4.bsp` | 7,481,568 | 7.13 | assets0.pk3 | 2,479,452 |
| 20 | `maps/mp/ctf4.bsp` | 7,521,088 | 7.17 | assets3.pk3 | 2,497,531 |
| 21 | `maps/mp/ffa3.bsp` | 7,577,200 | 7.23 | assets0.pk3 | 2,114,551 |
| 22 | `maps/mp/duel6.bsp` | 7,619,140 | 7.27 | assets0.pk3 | 1,755,983 |
| 23 | `maps/mp/ctf2.bsp` | 7,863,876 | 7.50 | assets3.pk3 | 2,032,263 |
| 24 | `maps/yavin1.bsp` | 8,153,500 | 7.78 | assets0.pk3 | 1,664,163 |
| 25 | `maps/mp/ffa2.bsp` | 8,168,232 | 7.79 | assets0.pk3 | 2,458,944 |
| 26 | `maps/mp/ctf1.bsp` | 8,269,312 | 7.89 | assets3.pk3 | 1,693,356 |
| 27 | `maps/mp/ctf2.bsp` | 8,343,136 | 7.96 | assets0.pk3 | 2,215,030 |
| 28 | `maps/mp/ctf3.bsp` | 8,488,040 | 8.09 | assets0.pk3 | 2,686,683 |
| 29 | `maps/mp/ffa5.bsp` | 9,402,608 | 8.97 | assets0.pk3 | 2,042,981 |
| 30 | `maps/mp/ctf5.bsp` | 9,502,232 | 9.06 | assets3.pk3 | 1,975,716 |
| 31 | `maps/t1_sour.bsp` | 10,203,160 | 9.73 | assets0.pk3 | 1,582,015 |
| 32 | `maps/t3_hevil.bsp` | 10,431,564 | 9.95 | assets0.pk3 | 2,103,954 |
| 33 | `maps/t1_surprise.bsp` | 10,551,572 | 10.06 | assets0.pk3 | 2,053,598 |
| 34 | `maps/mp/siege_korriban.bsp` | 10,658,028 | 10.16 | assets0.pk3 | 2,274,847 |
| 35 | `maps/t3_byss.bsp` | 10,690,544 | 10.20 | assets0.pk3 | 1,831,005 |
| 36 | `maps/t1_danger.bsp` | 10,833,924 | 10.33 | assets0.pk3 | 1,749,831 |
| 37 | `maps/yavin1b.bsp` | 10,959,860 | 10.45 | assets0.pk3 | 2,952,570 |
| 38 | `maps/mp/siege_desert.bsp` | 11,003,576 | 10.49 | assets0.pk3 | 1,726,817 |
| 39 | `maps/mp/siege_hoth.bsp` | 11,127,580 | 10.61 | assets0.pk3 | 2,763,043 |
| 40 | `maps/mp/ctf5.bsp` | 11,444,984 | 10.91 | assets0.pk3 | 2,727,192 |
| 41 | `maps/mp/ctf1.bsp` | 11,452,192 | 10.92 | assets0.pk3 | 2,841,871 |
| 42 | `maps/kor2.bsp` | 11,963,536 | 11.41 | assets0.pk3 | 2,283,744 |
| 43 | `maps/t2_rogue.bsp` | 12,342,268 | 11.77 | assets0.pk3 | 2,129,752 |
| 44 | `maps/t2_dpred.bsp` | 12,371,844 | 11.80 | assets0.pk3 | 2,317,842 |
| 45 | `maps/kor1.bsp` | 12,565,400 | 11.98 | assets0.pk3 | 2,583,381 |
| 46 | `maps/t3_stamp.bsp` | 12,754,764 | 12.16 | assets0.pk3 | 2,532,807 |
| 47 | `maps/t3_rift.bsp` | 13,029,872 | 12.43 | assets0.pk3 | 3,187,062 |
| 48 | `maps/vjun2.bsp` | 13,339,312 | 12.72 | assets0.pk3 | 3,109,542 |
| 49 | `maps/t1_fatal.bsp` | 13,503,020 | 12.88 | assets0.pk3 | 2,146,270 |
| 50 | `maps/vjun3.bsp` | 13,711,492 | 13.08 | assets0.pk3 | 3,046,915 |
| 51 | `maps/t2_wedge.bsp` | 13,861,188 | 13.22 | assets0.pk3 | 2,234,782 |
| 52 | `maps/hoth3.bsp` | 13,920,700 | 13.28 | assets0.pk3 | 3,105,706 |
| 53 | `maps/hoth2.bsp` | 13,970,616 | 13.32 | assets0.pk3 | 2,842,605 |
| 54 | `maps/t2_trip.bsp` | 14,157,324 | 13.50 | assets0.pk3 | 2,369,271 |
| 55 | `maps/vjun1.bsp` | 14,290,148 | 13.63 | assets0.pk3 | 2,689,080 |
| 56 | `maps/t1_rail.bsp` | 14,293,596 | 13.63 | assets0.pk3 | 1,844,604 |
| 57 | `maps/yavin2.bsp` | 14,463,500 | 13.79 | assets0.pk3 | 2,659,532 |
| 58 | `maps/taspir1.bsp` | 15,512,472 | 14.79 | assets0.pk3 | 3,499,395 |
| 59 | `maps/t3_bounty.bsp` | 15,817,700 | 15.08 | assets0.pk3 | 2,921,924 |
| 60 | `maps/t2_rancor.bsp` | 16,977,060 | 16.19 | assets0.pk3 | 2,549,743 |
| 61 | `maps/taspir2.bsp` | 18,006,316 | 17.17 | assets0.pk3 | 3,190,836 |
### Smallest handful — which are real levels, which are not

| BSP | Verdict | Why |
|---|---|---|
| `maps/t1_inter.bsp` (730,168 B) | **Not a level — exclude** | SP cinematic interlude, not a playable mission: 56 entities dominated by `ref_tag` camera tags (12), `misc_model_static` (24) and scripted NPCs (`NPC_Jedi`/`NPC_Kyle`/`NPC_Rosh_Penin`/`NPC_spawner`), one `trigger_once`, no combat/encounter geometry. It does have an `info_player_start`, but rendering it proves a cutscene room, not a map. Phase 0 census already flagged it "(smallest SP)" separately from the real ladder. |
| `maps/mp/duel4.bsp` (1,167,576 B) | **Real — runner-up** | Genuine standalone MP duel map ("Imperial Control Room"): 1 `info_player_start`, 7 `info_player_deathmatch`, duel spawns, 28 entities. Caveat: lightmap lump is only 98,304 B (2 pages) and it names 43 texture/shaders — more surface variety, less lightmap to prove. |
| `maps/academy5.bsp` (1,601,176 B) | **Real — RECOMMENDED (§2)** | SP Jedi Academy (Yavin) hub variant: walkable/playable in-game, 48 entities, 1 `info_player_start`, only 10 texture/shader names, large lightmap lump. |
| `maps/academy3.bsp` (1,601,976 B) / `academy2.bsp` (1,606,072 B) / `academy4.bsp` (1,687,236 B) / `academy1.bsp` (1,770,292 B) | Real | Same Academy hub family as academy5, near-identical footprint (10–16 texture names, ~1.08–1.18 MB lightmaps). academy1 is the first-played variant; any of them would work, academy5 is simply the smallest of the set. |
| `maps/academy6.bsp` (4,098,704 B) | Real, but not "smallest handful" in practice | Academy variant extended with the hangar section (32 texture names, 1.67 MB lightmaps) — 2.5× academy5 for no extra proof. |

No tiny brush-model/test BSPs were found in the pk3s: every `maps/*.bsp` is a
shipping SP, MP, duel, CTF or siege level except `t1_inter` above. (There is a
Raven test *shader*, `textures/tests/mirror_floor`, noted in the Phase 0 census,
but no test BSP ships.)

SP/MP split (assets0, per Phase 0 census): 33 SP maps (incl. academy1–6) and
24 MP maps under `maps/mp/` (duel*, ffa*, ctf*, siege_*).

## 2. Recommendation: `maps/academy5.bsp` (assets0.pk3)

- **Confirmed present:** `maps/academy5.bsp` in **assets0.pk3** (561,806,019 B on
  disk), uncompressed **1,601,176 B (1.53 MiB)**, zip-compressed 128,874 B,
  `compress_type` **8 (deflated)** — see §3.
- **Header:** `RBSP`, version 1. Lump 0 (Entities) offset 1,584,832, length 5,604 B;
  Lightmaps lump offset 345,560, length **1,081,344 B = exactly 22 lightmap pages**
  (128×128×3) — properly lightmapped, not vertex-lit-only. Vertexes lump
  222,400 B (5,560 verts at Raven's 40 B/vertex), Faces lump 64,528 B,
  Textures lump 720 B = **10 texture/shader names**.
- **Self-contained:** of its 10 surface names, the 4 real images
  (`textures/yavin/temple_basicwall3`, `textures/yavin/door_met02`,
  `textures/yavin/metalstockworn`, `textures/rift/floor1b`) all resolve to `.jpg`
  files under `textures/` in **assets1.pk3**; the other 6 are shader-only/system
  names (`textures/skies/yavin`, `textures/system/caulk|clip|nodraw`,
  `textures/common/dark_dust`, `noshader`), all defined in assets1's shader
  scripts. No model, effect or sound dependency is needed for a static render.
- **Why not duel4 (smaller)?** It is the fallback if a standalone MP arena is
  preferred, but its 43 surface names span imperial/vjun/doomgiver/cairn/mp sets
  and its lightmap lump is only 2 pages — more shader/texture plumbing for less
  lightmap proof. Academy5 gives the M2 renderer the smallest complete pipeline:
  BSP + 4 JPEGs + sky/system shaders + 22 lightmap pages + one spawn anchor.

### Shader scripts and texture folders in the pk3 set

- **`scripts/*.shader`: 0 — in every pk3.** JKA does not put shader scripts under
  `scripts/` (that folder holds Icarus `.ibi` mission scripts: 1,168 entries in
  assets0, 8 in assets2, 3 in assets3). Shader scripts live under **`shaders/`**:
  **68 `.shader` files, all in assets1.pk3** (3,391 shader definitions per the
  Phase 0 census). assets0/2/3 contain zero `.shader` files.
- **`textures/`:** present only in assets1.pk3 — 2,351 entries. **`gfx/`:**
  present only in assets1.pk3 — 1,242 entries. assets0 has neither folder
  (its top level is `sound/`, `scripts/`, `maps/`, `music/`, …); assets2/3 have
  neither either. **Consequence for M2: a map render always needs assets0 (BSP)
  + assets1 (textures/shaders) together — no pk3 is self-contained alone.**

## 3. Toolchain check

**devkitPro portlibs (3DS) — all present.** In `/opt/devkitpro/portlibs/3ds/`:

| Library | Header | Static lib | pkg-config |
|---|---|---|---|
| zlib (libz) | `include/zlib.h` (+ `zconf.h`) | `lib/libz.a` (113,128 B) | `zlib.pc` |
| libpng | `include/png.h` (= `include/libpng16/png.h`) | `lib/libpng.a` / `libpng16.a` (311,964 B) | `libpng.pc`, `libpng16.pc` |
| libjpeg | `include/jpeglib.h` (+ `jconfig.h`, `jerror.h`, `turbojpeg.h`) | `lib/libjpeg.a` (5,454,046 B, jpeg-turbo) + `libturbojpeg.a` | `libjpeg.pc`, `libturbojpeg.pc` |

Also available in the same tree if wanted later: `libminizip.a` (zip reader),
`physfs.h`/`libphysfs.a`, libarchive, SDL_image. **Verdict: pk3 (zip/deflate)
reading and JPEG/PNG texture decoding need no new dependencies — link
`-lz -lpng -ljpeg` from portlibs.** JPEG matters most: JKA's map textures are
predominantly `.jpg` (all 4 of academy5's are).

**Python / pk3 readability:** python3 3.12.3 on this machine opens all four pk3s
as zips and reads their central directories cleanly (assets0: 15,346 entries;
assets1: 8,320; assets2: 62; assets3: 16). **BSP entries are deflated, not
stored:** the recommended map's entry (`maps/academy5.bsp` in assets0) has
`compress_type == 8` (DEFLATED), 1,601,176 B → 128,874 B — and in fact every
one of the 61 BSP entries is deflated. The on-3DS loader therefore needs zlib
inflate in the pk3 path from day one (available, above); there is no
stored-entry shortcut.

## 4. Entity lump extraction — camera anchor for academy5

Extracted **only lump 0** with python3 (`zipfile` → BSP header at byte 8 →
lump 0 offset/length), scratch kept in `/tmp/jka-m2/`
(`academy5.bsp` working copy, `academy5-entities.txt`, 5,604 B, 48 entities).
Nothing was written into the workspace except this inventory.

Spawn entities found in `maps/academy5.bsp`:

- **`info_player_start`: origin `-1408 272 728`, angle `270`** (also carries
  `"target" "t397"`). No `angles` key — facing is the scalar `angle` (yaw 270°).
- `info_player_deathmatch`: **none** — academy5 is SP-only, as expected.
  (For comparison, runner-up `maps/mp/duel4.bsp` has an `info_player_start` at
  `-2496 3232 24`, angle `270`, plus 7 `info_player_deathmatch` spawns, e.g.
  `-2448 2128 88` angle `90`, `-2304 3280 24` angle `270`.)

**Suggested first camera:** position `(-1408, 272, 728)`, yaw 270°, in academy5 —
the exact spot the game spawns the player, so a correct render from there is
directly comparable to the real game.
