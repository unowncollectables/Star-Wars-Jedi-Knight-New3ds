# M1 — PolygonOffset Impact Assessment: Retail Shader Census + CVar Defaults

Date: 2026-12-03 (research lane, read-only census). Scope: Jedi Academy retail data
(`~/workspace/user-data/jka/base/assets0.pk3` … `assets3.pk3`) and the vendored renderer
(`~/workspace/jedi-knight-3ds-port/phase2/m2/rd-vanilla/`). No pk3 was modified;
archives were read in place with Python `zipfile` (no extraction to disk was needed).

## Headline numbers

| Metric | Count |
|---|---|
| `.shader` files, all pk3s combined | **68** |
| `.shader` files in assets0.pk3 / assets2.pk3 / assets3.pk3 | 0 / 0 / 0 (all 68 are in assets1.pk3) |
| Shader definitions, total occurrences parsed | **3,391** |
| Shader definitions, unique by name | 3,365 (26 names are defined twice; none of the duplicates is a polygonOffset shader) |
| Definitions using `polygonOffset` | **133** |
| Share of all definitions | **3.92 %** (133 / 3,391; 3.95 % on a unique-name basis) |
| `polygonOffset` tokens in comment-stripped shader text | 133 — exactly 1 per flagged definition, no other spelling variants, cross-checks the parser count |
| Files containing ≥1 polygonOffset shader | 21 of 68 |

**Impact read:** polygonOffset is not a niche mark-only feature. Only 23 of the 133 are
runtime impact/saber/burn marks; 100 are static, map-authored level decals and overlays
(decal textures, signs, stripes, symbols, grime, cracks, window/door overlays) that ship
in the BSPs of retail maps, plus 4 shadow shaders, 4 footstep marks and 2 shield shells.
Dropping / stubbing GL_POLYGON_OFFSET_FILL therefore risks z-fighting on coplanar
decal surfaces across essentially every retail level, not just on transient saber marks.

## Method

1. Opened each pk3 with Python `zipfile` (read-only) and listed entries ending in
   `.shader` (case-insensitive). Only assets1.pk3 contains any: 68 files, all under
   `shaders/`. A broader `shader`-substring path scan of the other three pk3s found no
   shader files under any other name/extension.
2. Decoded each file as UTF-8 (errors replaced), stripped `//` comments, then parsed
   top-level definitions: the last token before a depth-0 `{` is the shader name; the
   definition body runs to the matching depth-0 `}` (nested stage braces tracked).
3. A definition counts as using polygonOffset iff its body matches `\bpolygonOffset\b`
   (case-insensitive) — the same keyword `tr_shader.cpp` parses (see CVar section below). Independent
   cross-check: counting raw `polygonOffset` tokens over all comment-stripped shader
   text also yields 133, so no definition carries the keyword twice and none hides in
   a comment.
4. PK3 precedence (assets3 > assets2 > assets1 > assets0): **moot for shaders** — no
   `.shader` path exists in more than one pk3, so there are no file-level overrides.
   Name-level duplicates (26 names defined twice, e.g. within/across files in assets1)
   do not involve any polygonOffset shader, so raw (3,391) and deduplicated counts
   give the same polygonOffset total: 133.

## polygonOffset shaders by file (21 files, 133 definitions)

| .shader file (all in assets1.pk3) | Defs in file | polygonOffset defs |
|---|---:|---:|
| `shaders/desert.shader` | 107 | 29 |
| `shaders/decals.shader` | 27 | 27 |
| `shaders/rift.shader` | 37 | 14 |
| `shaders/rocky_ruin.shader` | 56 | 13 |
| `shaders/danger.shader` | 44 | 7 |
| `shaders/marks.shader` | 6 | 6 |
| `shaders/effects.shader` | 146 | 5 |
| `shaders/gfx.shader` | 79 | 5 |
| `shaders/bespin.shader` | 73 | 4 |
| `shaders/byss.shader` | 51 | 4 |
| `shaders/imperial.shader` | 335 | 3 |
| `shaders/korriban.shader` | 36 | 3 |
| `shaders/bodymarks.shader` | 2 | 2 |
| `shaders/mp.shader` | 49 | 2 |
| `shaders/quicktrip.shader` | 13 | 2 |
| `shaders/shadow.shader` | 3 | 2 |
| `shaders/common.shader` | 64 | 1 |
| `shaders/factory.shader` | 127 | 1 |
| `shaders/gfx2.shader` | 41 | 1 |
| `shaders/vjun.shader` | 63 | 1 |
| `shaders/yavin.shader` | 88 | 1 |
| **Total (21 files)** | — | **133** |

Largest contributors: `shaders/desert.shader` 29, `shaders/decals.shader` 27 (every
definition in that file), `shaders/rift.shader` 14, `shaders/rocky_ruin.shader` 13,
`shaders/danger.shader` 7, `shaders/marks.shader` 6 (every definition in that file).

## polygonOffset shaders by content class

Classification is by shader name/path semantics (the runtime class for the marks
group is the `tr_marks` / damage-mark family; static decals are the map-authored
coplanar overlays). Counts sum to 133.

### Impact / saber / burn marks — runtime marks (23)

- `gfx/damage/bodybigburnmark1`
- `gfx/damage/bodyburnmark1`
- `gfx/damage/burnmark1`
- `gfx/damage/burnmark4`
- `gfx/damage/rivetmark`
- `gfx/damage/saberburnmark`
- `gfx/damage/saberglowmark`
- `gfx/damage/saberglowmark2`
- `gfx/decals/vjun_scorch1`
- `gfx/decals/vjun_scorch2`
- `gfx/decals/vjun_scorch3`
- `gfx/effects/meltMark`
- `gfx/effects/saberDamageGlow`
- `gfx/effects/scorch`
- `gfx/effects/scorch_mp`
- `textures/danger/scorch`
- `textures/decals/burnmark1`
- `textures/decals/burnmark2`
- `textures/decals/burnmark3`
- `textures/decals/burnmark4`
- `textures/decals/burnmark5`
- `textures/decals/floor_scrapes`
- `textures/decals/slashmark1`

### Static level decals & overlays (100)

- `gfx/effects/embers`
- `gfx/effects/waterpuddle`
- `gfx/effects/wookie2`
- `textures/bespin/n_light01`
- `textures/bespin/n_win01`
- `textures/bespin/n_win02`
- `textures/bespin/n_win03`
- `textures/byss/isd_decal1`
- `textures/byss/isd_decal2`
- `textures/byss/isd_decal3`
- `textures/byss/isd_decal4`
- `textures/cairn/dec_oil01`
- `textures/cairn/dec_oil02`
- `textures/cairn/dec_oil03`
- `textures/common/black_trans_blend`
- `textures/danger/light_navigation`
- `textures/danger/light_navigation_blink`
- `textures/danger/numbers`
- `textures/danger/sand_decal`
- `textures/danger/seam_horiz`
- `textures/danger/seam_vert`
- `textures/decals/arrow_decal`
- `textures/decals/barsign`
- `textures/decals/caution_strip`
- `textures/decals/dirt1`
- `textures/decals/mp_b_lstrip`
- `textures/decals/mp_b_lstripcap`
- `textures/decals/mp_b_stripe`
- `textures/decals/mp_imperial_symbol`
- `textures/decals/mp_r_lstrip`
- `textures/decals/mp_r_lstripcap`
- `textures/decals/mp_r_stripe`
- `textures/decals/mp_rebel_symbol`
- `textures/decals/scratch1`
- `textures/decals/scratch2`
- `textures/decals/screen1`
- `textures/decals/sign_decal1`
- `textures/decals/sign_decal2`
- `textures/decals/sign_decal3`
- `textures/desert/bloch1`
- `textures/desert/bloch2`
- `textures/desert/blotch_rust`
- `textures/desert/decal_cracks1`
- `textures/desert/decal_cracks2`
- `textures/desert/decal_psky_detail1_lightmapped`
- `textures/desert/decal_psky_groove_lightmapped`
- `textures/desert/decal_psky_vent2_lightmapped`
- `textures/desert/decal_psky_vent_lightmapped`
- `textures/desert/decal_rancor`
- `textures/desert/decal_s_detail1`
- `textures/desert/decal_s_detail1_lightmapped`
- `textures/desert/decal_stucco_detail1`
- `textures/desert/decal_stucco_detail1_lightmapped`
- `textures/desert/decal_stucco_groove_lightmapped`
- `textures/desert/decal_stucco_vent2`
- `textures/desert/decal_stucco_vent2_lightmapped`
- `textures/desert/door_switch_blue_decal`
- `textures/desert/door_switch_red_decal`
- `textures/desert/door_switch_stucco_decal`
- `textures/desert/moltenmetal`
- `textures/desert/mp_1_circle_decal`
- `textures/desert/mp_2_circle_decal`
- `textures/desert/mp_3_circle_decal`
- `textures/desert/mp_security_station_decal`
- `textures/desert/overhead_door`
- `textures/desert/s_windowfront_decal`
- `textures/desert/s_windowside_decal`
- `textures/desert/sandfloor2old_tread2`
- `textures/factory/env_offset`
- `textures/korriban/cracktext`
- `textures/korriban/cracktext2`
- `textures/korriban/cracktext3`
- `textures/quicktrip/decal_grime_bttm`
- `textures/quicktrip/decal_grime_top`
- `textures/rift/carved_symbol`
- `textures/rift/symbol1`
- `textures/rift/symbol10`
- `textures/rift/symbol11`
- `textures/rift/symbol12`
- `textures/rift/symbol2`
- `textures/rift/symbol3`
- `textures/rift/symbol4`
- `textures/rift/symbol5`
- `textures/rift/symbol6`
- `textures/rift/symbol7`
- `textures/rift/symbol8`
- `textures/rift/symbol9`
- `textures/rocky_ruins/arrow1`
- `textures/rocky_ruins/arrow1_b`
- `textures/rocky_ruins/arrow2`
- `textures/rocky_ruins/arrow2_b`
- `textures/rocky_ruins/arrow3`
- `textures/rocky_ruins/arrow3_b`
- `textures/rocky_ruins/arrow4`
- `textures/rocky_ruins/arrow4_b`
- `textures/rocky_ruins/exit_arrows`
- `textures/rocky_ruins/poster`
- `textures/rocky_ruins/ticket_stubs`
- `textures/vjun/explosive_decal`
- `textures/yavin/ground_plants`

### Shadows (4)

- `markShadow`
- `projectionShadow`
- `textures/shadow/fan`
- `textures/shadow/grate`

### Footstep marks (4)

- `footstep_heavy_l`
- `footstep_heavy_r`
- `footstep_l`
- `footstep_r`

### Shield shells — non-decal outlier (2)

- `halfShieldShell`
- `halfShieldZapShell`

Notes on the classes:

- **Runtime marks (23):** the `gfx/damage/*` family (incl. `saberburnmark`,
  `saberglowmark`, `saberglowmark2`, body burn marks), `gfx/effects/saberDamageGlow`,
  `gfx/effects/scorch` / `scorch_mp` / `meltMark`, `gfx/decals/vjun_scorch1–3`, and the
  `textures/decals/burnmark1–5` + `slashmark1` / `floor_scrapes` set. These are the
  transient marks projected onto surfaces at runtime.
- **Static decals & overlays (100):** the bulk — e.g. all of `textures/desert/decal_*`,
  `textures/byss/isd_decal1–4`, `textures/cairn/dec_oil01–03`, Rift `symbol1–12`, MP
  team stripes/symbols in `decals.shader`, signs/posters/arrows in `rocky_ruin.shader`,
  Bespin window/light overlays. Baked into retail BSPs; always present in-level.
  This bucket also holds three `gfx/effects/*` overlays (`embers`, `waterpuddle`,
  `wookie2`) and `textures/factory/env_offset`.
- **Shadows (4):** `markShadow` and `projectionShadow` (the cheap blob/projection
  shadow shaders in `gfx.shader`) plus `textures/shadow/fan` and `textures/shadow/grate`
  (projected grate/fan shadow overlays).
- **Shield shells (2):** `halfShieldShell`, `halfShieldZapShell` (`mp.shader`) — the
  only non-decal, non-mark users; a gameplay effect shell, included for completeness.

## Full list by file

### `shaders/desert.shader` (29)

- `textures/desert/bloch1`
- `textures/desert/bloch2`
- `textures/desert/blotch_rust`
- `textures/desert/decal_cracks1`
- `textures/desert/decal_cracks2`
- `textures/desert/decal_psky_detail1_lightmapped`
- `textures/desert/decal_psky_groove_lightmapped`
- `textures/desert/decal_psky_vent2_lightmapped`
- `textures/desert/decal_psky_vent_lightmapped`
- `textures/desert/decal_rancor`
- `textures/desert/decal_s_detail1`
- `textures/desert/decal_s_detail1_lightmapped`
- `textures/desert/decal_stucco_detail1`
- `textures/desert/decal_stucco_detail1_lightmapped`
- `textures/desert/decal_stucco_groove_lightmapped`
- `textures/desert/decal_stucco_vent2`
- `textures/desert/decal_stucco_vent2_lightmapped`
- `textures/desert/door_switch_blue_decal`
- `textures/desert/door_switch_red_decal`
- `textures/desert/door_switch_stucco_decal`
- `textures/desert/moltenmetal`
- `textures/desert/mp_1_circle_decal`
- `textures/desert/mp_2_circle_decal`
- `textures/desert/mp_3_circle_decal`
- `textures/desert/mp_security_station_decal`
- `textures/desert/overhead_door`
- `textures/desert/s_windowfront_decal`
- `textures/desert/s_windowside_decal`
- `textures/desert/sandfloor2old_tread2`

### `shaders/decals.shader` (27)

- `footstep_heavy_l`
- `footstep_heavy_r`
- `footstep_l`
- `footstep_r`
- `gfx/effects/waterpuddle`
- `textures/decals/arrow_decal`
- `textures/decals/burnmark1`
- `textures/decals/burnmark2`
- `textures/decals/burnmark3`
- `textures/decals/burnmark4`
- `textures/decals/burnmark5`
- `textures/decals/caution_strip`
- `textures/decals/dirt1`
- `textures/decals/mp_b_lstrip`
- `textures/decals/mp_b_lstripcap`
- `textures/decals/mp_b_stripe`
- `textures/decals/mp_imperial_symbol`
- `textures/decals/mp_r_lstrip`
- `textures/decals/mp_r_lstripcap`
- `textures/decals/mp_r_stripe`
- `textures/decals/mp_rebel_symbol`
- `textures/decals/scratch1`
- `textures/decals/scratch2`
- `textures/decals/sign_decal1`
- `textures/decals/sign_decal2`
- `textures/decals/sign_decal3`
- `textures/decals/slashmark1`

### `shaders/rift.shader` (14)

- `textures/decals/floor_scrapes`
- `textures/rift/carved_symbol`
- `textures/rift/symbol1`
- `textures/rift/symbol10`
- `textures/rift/symbol11`
- `textures/rift/symbol12`
- `textures/rift/symbol2`
- `textures/rift/symbol3`
- `textures/rift/symbol4`
- `textures/rift/symbol5`
- `textures/rift/symbol6`
- `textures/rift/symbol7`
- `textures/rift/symbol8`
- `textures/rift/symbol9`

### `shaders/rocky_ruin.shader` (13)

- `textures/decals/barsign`
- `textures/decals/screen1`
- `textures/rocky_ruins/arrow1`
- `textures/rocky_ruins/arrow1_b`
- `textures/rocky_ruins/arrow2`
- `textures/rocky_ruins/arrow2_b`
- `textures/rocky_ruins/arrow3`
- `textures/rocky_ruins/arrow3_b`
- `textures/rocky_ruins/arrow4`
- `textures/rocky_ruins/arrow4_b`
- `textures/rocky_ruins/exit_arrows`
- `textures/rocky_ruins/poster`
- `textures/rocky_ruins/ticket_stubs`

### `shaders/danger.shader` (7)

- `textures/danger/light_navigation`
- `textures/danger/light_navigation_blink`
- `textures/danger/numbers`
- `textures/danger/sand_decal`
- `textures/danger/scorch`
- `textures/danger/seam_horiz`
- `textures/danger/seam_vert`

### `shaders/marks.shader` (6)

- `gfx/damage/burnmark1`
- `gfx/damage/burnmark4`
- `gfx/damage/rivetmark`
- `gfx/damage/saberburnmark`
- `gfx/damage/saberglowmark`
- `gfx/damage/saberglowmark2`

### `shaders/effects.shader` (5)

- `gfx/effects/embers`
- `gfx/effects/saberDamageGlow`
- `gfx/effects/scorch`
- `gfx/effects/scorch_mp`
- `gfx/effects/wookie2`

### `shaders/gfx.shader` (5)

- `gfx/decals/vjun_scorch1`
- `gfx/decals/vjun_scorch2`
- `gfx/decals/vjun_scorch3`
- `markShadow`
- `projectionShadow`

### `shaders/bespin.shader` (4)

- `textures/bespin/n_light01`
- `textures/bespin/n_win01`
- `textures/bespin/n_win02`
- `textures/bespin/n_win03`

### `shaders/byss.shader` (4)

- `textures/byss/isd_decal1`
- `textures/byss/isd_decal2`
- `textures/byss/isd_decal3`
- `textures/byss/isd_decal4`

### `shaders/imperial.shader` (3)

- `textures/cairn/dec_oil01`
- `textures/cairn/dec_oil02`
- `textures/cairn/dec_oil03`

### `shaders/korriban.shader` (3)

- `textures/korriban/cracktext`
- `textures/korriban/cracktext2`
- `textures/korriban/cracktext3`

### `shaders/bodymarks.shader` (2)

- `gfx/damage/bodybigburnmark1`
- `gfx/damage/bodyburnmark1`

### `shaders/mp.shader` (2)

- `halfShieldShell`
- `halfShieldZapShell`

### `shaders/quicktrip.shader` (2)

- `textures/quicktrip/decal_grime_bttm`
- `textures/quicktrip/decal_grime_top`

### `shaders/shadow.shader` (2)

- `textures/shadow/fan`
- `textures/shadow/grate`

### `shaders/common.shader` (1)

- `textures/common/black_trans_blend`

### `shaders/factory.shader` (1)

- `textures/factory/env_offset`

### `shaders/gfx2.shader` (1)

- `gfx/effects/meltMark`

### `shaders/vjun.shader` (1)

- `textures/vjun/explosive_decal`

### `shaders/yavin.shader` (1)

- `textures/yavin/ground_plants`

## CVar defaults & renderer call context (rd-vanilla)

All citations are to `~/workspace/jedi-knight-3ds-port/phase2/m2/rd-vanilla/`.

### Registration / defaults — `tr_init.cpp`, in `R_Register()` (starts tr_init.cpp:1563)

| CVar (console name) | Default | Flags | Declaration | Registration |
|---|---|---|---|---|
| `r_offsetFactor` (`r_offsetfactor`) | **-1** | `CVAR_CHEAT` | tr_init.cpp:180 (`cvar_t *r_offsetFactor;`); extern tr_local.h:1176 | **tr_init.cpp:1684**: `r_offsetFactor = ri.Cvar_Get( "r_offsetfactor", "-1", CVAR_CHEAT );` |
| `r_offsetUnits` (`r_offsetunits`) | **-2** | `CVAR_CHEAT` | tr_init.cpp:181 (`cvar_t *r_offsetUnits;`); extern tr_local.h:1177 | **tr_init.cpp:1685**: `r_offsetUnits = ri.Cvar_Get( "r_offsetunits", "-2", CVAR_CHEAT );` |

So the effective GL call at default settings is `glPolygonOffset(-1, -2)`
(factor = -1.0, units = -2.0; negative values pull the decal polygon toward the viewer).
Both are cheat-protected cvars, not archived.

### Parse — `tr_shader.cpp`

- tr_shader.cpp:2318-2322 — in shader parsing, token `polygonOffset` (case-insensitive
  `Q_stricmp`) sets `shader.polygonOffset = true;` and continues. It takes **no numeric
  argument in the shader text** — magnitude comes solely from the two cvars above.
- tr_local.h:462 — the field: `bool polygonOffset; // set for decals and other items that must be offset` in `shader_t`.

### Sort assignment — `tr_shader.cpp:2994`

- tr_shader.cpp:2994-2996, in `FinishShader()`:

  ```cpp
  if ( shader.polygonOffset && !shader.sort ) {
      shader.sort = SS_DECAL;
  }
  ```

  i.e. a polygonOffset shader with no explicit `sort` keyword is forced to
  `SS_DECAL` (tr_local.h:144, `SS_DECAL // scorch marks, etc.`, in the sort enum after
  `SS_OPAQUE`). An explicit sort in the shader text wins — the assignment is guarded
  by `!shader.sort`. (The explicit `sort decal` keyword maps to the same value at
  tr_shader.cpp:2022-2023.)

### Use — `tr_shade.cpp`, `RB_StageIteratorGeneric()` (starts tr_shade.cpp:2050)

- tr_shade.cpp:2074-2079 — confirmed exactly as briefed (enable at :2077-2078):

  ```cpp
  // set polygon offset if necessary
  if ( input->shader->polygonOffset )
  {
      qglEnable( GL_POLYGON_OFFSET_FILL );
      qglPolygonOffset( r_offsetFactor->value, r_offsetUnits->value );
  }
  ```

- tr_shade.cpp:2168-2171 — paired teardown at the end of the same function:
  `if ( input->shader->polygonOffset ) { qglDisable( GL_POLYGON_OFFSET_FILL ); }`
  No other renderer path enables `GL_POLYGON_OFFSET_FILL`. (Unrelated: the wireframe/
  show-tris path uses `GL_POLYGON_OFFSET_LINE` with hard-coded `-1, -2` at
  tr_shade.cpp:337-338, disabled at :359 — same magnitudes as the cvar defaults.)

## Bottom line for M1

- 133 / 3,391 retail shader definitions (3.92 %) require polygon offset; 100 of them
  are static level decals present in retail maps, 23 are runtime impact/saber marks,
  4 are shadows, 4 are footsteps, 2 are shield shells.
- Behaviour to reproduce is a single global state: enable `GL_POLYGON_OFFSET_FILL`
  per-shader in `RB_StageIteratorGeneric`, with `glPolygonOffset(-1, -2)` at defaults,
  disable after the shader's stages, and default the shader's sort to `SS_DECAL`
  when no explicit sort is given.
