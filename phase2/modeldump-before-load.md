# MODELDUMP: drop the creation residency before the map loads

**Status:** proposal + code, untested (no devkitARM in the cloud session).
**Change:** `phase2/m4/rd-vanilla/tr_model.cpp`, `RE_RegisterMedia_LevelLoadBegin`.
**Opt-out:** build with `-DJK_NO_MODELDUMP_ON_MAPCHANGE`.

## The finding

Stock JKA frees unused model binaries only in `RE_RegisterMedia_LevelLoadEnd`,
which runs **after** a load completes. On the menu-first path that means the whole
character-creation residency (MODEL_GLM ≈11 MB + MODEL_GLA ≈14.2 MB,
`load-phase-budget.md` Phase 2) rides through the entire yavin1 load as early,
scattered libc pins. (`.glm`/`.gla` reads are pin-class, so FSSLOT refuses them and
they land on libc.)

The evidence:
- M5B17, M5B18 and M5B19 died on the same 65,581 B TAG_FILESYS request, with the
  96 MiB extent pinned and 4.1 MB free in about 7,800 fragments.
- M5B18's boundary census left the creation tags alone ("MODEL_GLM is the
  renderer's session cache"), and so did every container rung since.
- The only loads on record that reached MAP REACHED (M5B4/M5B5 gate autoexec
  `map` loads) never carried this residency.

The Z_Malloc failure ladder does call `RegisterModels_LevelLoadEnd(qtrue)`. But it
only fires at the failure point, after the pins have already shaped the heap, and it
is skipped entirely while `gbInsideRegisterModel` is set.

## The fix

On every change of map name, `RE_RegisterModels_DeleteAll()` runs at
LevelLoadBegin. This is the engine's own `eForceReload_MODELS` path, the
`devmapmdl` console command. In the same `SV_SpawnServer`, `Hunk_Clear` calls
`R_ClearStuffToStopGhoul2CrashingThings` (`memset(&tr, 0, ...)`), so no `model_t`
keeps pointing at freed binaries. The models the map needs, the player GLM and
`_humanoid.gla`, are re-read during the load. `_humanoid.gla` re-serves into
BIGSLOT, and its release path already exists.

Same-map reloads are untouched. Explicit `devmapmdl`/`devmapall` behave as before.

## Receipt

One line at BEGIN:

    JK MODELDUMP map=yavin1 prev=(menu) models=N bytes before=B after=0 freed=B

Expect `freed` around 24–25 MB. The boundary census that follows should show
`uordblks` lower by roughly that amount.

## Falsifier

The proposal is wrong if the MODELDUMP line prints `freed` ≥ 20 MB and yavin1
still dies on a TAG_FILESYS request with the arena at its ceiling. In that case the
residency was not the margin, and the extent re-price (M5B19 gate, closing item 2)
becomes the next structural step.

## Costs and risks

- Costs: a few seconds of extra SD reads at each map change, to re-read the
  player GLM and humanoid GLA.
- Risk: something touches a ghoul2 instance between LevelLoadBegin and
  Hunk_Clear. Nothing renders Ghoul2 there; the core-2 skinning worker only runs
  inside render frames. This is the same window that `devmapmdl` uses.

## M5B20 private test (Dec 8, Azahar, M5B17 base by mistake)

The first build of this fix was made on M5B17, because M5B18 and M5B19 had not
been pushed yet. Receipts:

- `JK MODELDUMP map=yavin1 prev=(menu) models=9 bytes before=19848006 after=0 freed=19848006`
- `BSPSLOT init FAILED (backing 18874368)`: the M5B17 deferred-carve defect that M5B18 fixed.
- Death: `Z_Malloc 331,925 B TAG_FILESYS`, `M5ZMALLINFO arena=100601856 uordblks=91778504 fordblks=8823352 ordblks=8929`.
  Compared with M5B19, `uordblks` is 4.7 MB lower and `fordblks` is 4.7 MB higher at the death.
- At the death, MODEL_GLA (14.2 MB) and MODEL_GLM (9.18 MB) had been re-registered
  by yavin1 itself. The net saving is the gap between creation residency and map
  residency, not the full 19.8 MB.

## M5B21 = M5B19 + MODELDUMP

`phase2/build-m5-21.sh` sets TAG M5B21 and VER 26624 (26.0.0). That version clears
the private M5B20 test CIA (25.0.0).
