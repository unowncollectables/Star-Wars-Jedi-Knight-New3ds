# Star Wars Jedi Knight for New 3DS

A native New Nintendo 3DS port of **Star Wars Jedi Knight: Jedi Academy**,
with **Jedi Knight II: Jedi Outcast** to follow on the proven engine.
One engine, one 3DS platform layer, two games shipped in that order.
Single-player is the product; multiplayer is not in the current phases.

## BYO data — no game data in this repo, ever

This repository contains **code and documents only**. No game data is
committed, shipped, or distributed here — no `.pk3` archives, no maps, no
models, no assets, nothing from the games themselves.

To play, you supply the `base/` folder (the `assets*.pk3` files) from
**your own legally obtained copy** of Jedi Academy (Steam or GOG). Jedi
Outcast support will likewise use the `base/` folder from your own copy of
that game.

## Status: Phase 0 groundwork (Dec 3, 2026)

- **Desktop build proven.** OpenJK (Jedi Academy SP line) builds clean from
  a fresh checkout with zero source changes, and with real retail data
  staged it boots to the game's main menu (23,744 files read across the
  four `.pk3`s). Record: `phase0/desktop-build.md`.
- **Shader census measured on real data.** All 3,391 shaders in the retail
  data were classified against the 3DS's fixed-function GPU: 1,608 map
  cleanly (47.4%), 1,782 degrade to approximations (52.6%), and **0 die
  outright**. The one watch item is dynamic glow (659 shaders). Tool and
  outputs: `research/round2/shader_census.py`, `phase0/census.md`.
- **Content inventory done.** All 57 maps sized (largest: taspir2 at
  17.17 MiB, t2_rancor at 16.19 MiB — the ceiling pair for the hardware
  spikes), and all 127 `.glm` character models parsed (typical humanoid:
  53 bones, ~3,000 verts at LOD0 for planning).
- **Save format rung 1 proven.** The desktop build loaded a retail level,
  wrote a genuine OpenJK-format save, and a separate run loaded it back
  clean. Fixture documentation: `phase0/fixtures/MANIFEST.md` (the save
  file itself is generated from retail data and is deliberately not in
  this repo).
- **Next:** the hardware spikes (renderer flythrough, crowd-cost, and
  memory-profile tests on a real New 3DS), specified against the fixtures
  and ceilings above.

## Status: Phase 1 first hardware builds (Dec 3, 2026)

- **Build 1 — platform probe.** The 178 MB memory profile, SD data mount
  (`sdmc:/jka/base/`), and HOME/suspend protocol, in the established
  probe pattern. **Hardware verdict: PERFECT** — profile matched, all
  four retail `.pk3`s found, clean suspend/exit
  (`phase1/hardware-verdict-builds1-2.md`).
- **Build 2 — Ghoul2 skinning benchmark.** CPU-only, no renderer: times
  skeleton compose + render skinning + the collision re-transform (the
  hidden second skinning pass) for crowds of 1/4/6/8 NPCs, using real
  character-model data extracted from retail `.glm` files by
  `phase1/tools/extract_benchdata.py` (the extractor ships; the
  extracted data does not — it is generated from your own game files).
  This prices the port's #1 risk, the crowd cliff, on hardware.
  **Hardware result: ~6.5 ms/NPC** — followed by a full audit (below).
- **Analysis pass — the 6.5 ms, reconciled.** Three audit lanes
  (bench forensics, engine path, GPU feasibility) established that the
  bench's per-weight cost is honest (~540 cycles of scalar VFP — the
  earlier ~50-cycle model was the error) but its work definition was
  ~2.4× heavier than the game's: only 19 of Kyle's 82 surfaces are
  ever transformed, the engine's render math is lighter, and the
  collision pass is event-gated at the lowest LOD, not a per-frame
  tax. **Realistic steady-state: ≈2.7 ms/NPC**; the crowd cliff is
  real (≈21.6 ms at 8 NPCs, unmitigated) and now sized. Full record:
  `phase1/skinbench-reconciliation.md`.
- **Skinning architecture: hybrid.** Optimised CPU loop first, then
  GPU render-skinning behind the Ghoul2 seam — feasible on PICA200 in
  per-surface-subset form (attribute-driven palette fetch exists;
  ~30 bones/draw fits the 96-uniform budget, and JK surfaces
  reference only 1–10 bones each), gated on a small hardware
  micro-test; collision stays on CPU. Decision + arithmetic:
  `phase1/skinning-architecture.md`, feasibility audit:
  `phase1/audit-lane-c-gpu-skinning.md`.
- **Build 3 — skinbench v2.** Re-measures the realistic case
  (ON-surface data at all LODs, engine math shape, event-priced
  collision), calibrates the VFP cost model, and prices the optimised
  asm skinning loop, self-checked on-device. Source in
  `phase1/skinbench3/`, data extractor
  `phase1/tools/extract_benchdata2.py`, card
  `phase1/test-card-build3.md`. Awaiting its hardware run.
- **Renderer route settled.** The picaGL GL implementation used by the
  closest 3DS engine precedent is unlicensed (all rights reserved).
  Asking its author for a licence was considered and declined — the
  renderer will be a **clean-room GL-subset layer under rd-vanilla**,
  written for this project at the `qgl.h` seam (91 entry points,
  measured). Its design may study precedents at the idea level; no
  third-party GL code is used. The full plan: `phase1/spike-a-gl-scope.md`.
  Decision record: `phase0/picaGL-decision.md`.

## What's here

- `docs/full-plan.md` — the full implementation plan (Academy first,
  Outcast in Phase 3 at roughly half the cost).
- `docs/audit.md` — the foundation audit.
- `research/` — two rounds of deep-research dossiers (source deep-dive,
  engine precedents on ARM, the ioQuake3DS teardown, the Ghoul2 crowd-cost
  model, save/tick analysis, and the shader census tool).
- `phase0/` — the desktop build record, the census write-up and its
  machine-readable outputs, and the save-fixture documentation.
- `phase1/` — the first two hardware builds' source (platform probe,
  Ghoul2 skinning benchmark), their test cards, the `.glm` bench-data
  extractor, the work log, and the Spike A clean-room renderer plan.

## Upstream

The engine is not vendored in this repo. The port builds on OpenJK, the
community continuation of Raven Software's GPL-2.0 source release:

- [JACoders/OpenJK](https://github.com/JACoders/OpenJK)
- Closest 3DS engine-family precedent (different renderer route — see the
  research): [masterfeizz/ioQuake3DS](https://github.com/masterfeizz/ioQuake3DS)

## Licence

GPL-2.0, inherited from the upstream OpenJK / Raven source release this
port derives from. See `LICENSE`. The GPL covers code — it grants no
rights to Star Wars game data, which remains its owners' and is never
distributed here.
