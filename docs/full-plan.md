# Jedi Knight: Jedi Academy + Jedi Outcast — Full Implementation Plan (New 3DS)

Written Dec 3, 2026, at Nate's request ("full full plans" for the top-ranked
candidates). Foundation: `~/workspace/jedi-knight-audit.md` (Dec 3, 2026) —
this plan does not contradict the audit; where the audit said "measure it,"
this plan says exactly how, with what build, and what number decides.
Format and rigour follow `~/workspace/jak-phase0-scope.md`.

**The shape of the whole thing, in one paragraph:** one repo, one engine
(OpenJK, SP tree), one 3DS platform layer (citro3d renderer backend, NDSP
audio backend, input, frontend), **two games shipped in order**: Jedi Academy
first (OpenJK's stable flagship, mature saber system, mission ladder as a
built-in test harness), then Jedi Outcast on the proven engine (its SP is
upstream's acknowledged rough edge, so it inherits a working engine instead
of debugging one). **Single-player is the product.** Multiplayer is assessed
honestly in §4.5 and is not in Phases 0–3.

**Ground rules baked in (Nate's, not re-litigated):**
- **BYO data.** Users supply their own Steam/GOG copies' `base/` folders
  (`.pk3` archives). Nothing copyrighted ships, is committed, or is in a
  release. Patch-builder prepares/installs data in Nate's established
  pattern; GitHub Actions builds releases from tags, identical for everyone;
  the FBI fork updater carries updates.
- **Hardware is the verdict.** Numbered builds, ~2-minute tests on Nate's
  real New 3DS, house-style logs (build number on line 1, distinct-frames
  FPS/AVG/MAX, frame-time breakdown, flush-per-segment so a crash is still
  a measurement). Emulator use is quick and targeted only. Attempt-the-fix
  over caution; everything git-revertible; deliver to hardware first.
- **New 3DS only, 176 MB APPMEMTYPE profile** (the audit's RAM verdict:
  effectively required). 804 MHz + L2 on. The 176 MB profile's HOME-menu
  behaviour is a known cost and is on Nate's decision list (§6.6, D1).
- **Feel is retail.** Gameplay-altering defaults stay as the original games
  shipped them; enhancements live in the settings surface, in the pattern
  of Nate's other ports. Informational bottom-screen features are in;
  gameplay changes are not smuggled in as "port features."

**Labelling:** facts carried from the audit are stated plainly. New
proposals, budgets, and bands are **plan decisions** — they are the numbers
the builds will be judged against, and Phase 0 exists to confirm or destroy
the ones marked as assumptions.

---

## 1. Source & baseline decisions

### 1.1 Fork strategy on OpenJK

- **Base:** `JACoders/OpenJK`, pinned to a specific commit at project start
  (the pin is recorded in the repo; upstream merges are deliberate,
  reviewed events — never a floating `master`). The pin discipline matters
  because OpenJK is mature-paced, not frozen: we want its fixes, on our
  schedule, after our hardware has passed a build without them.
- **Build only from the OpenJK tree — never from the raw 2013 SourceForge
  mirrors.** The mirrors are frozen snapshots of the original drop, which
  was pulled precisely because it contained code that wasn't Raven's to
  release. OpenJK was forked pre-takedown *with the proprietary parts
  already excised*; it is the legally clean tree and the only permitted
  ancestor. This is a hard rule, written into the repo README.
- **SP engine only.** Build `openjk_sp` (JKA mode) from `code/`. The MP
  engine (`codemp/`) is excluded from the build from day one — not
  stubbed, not compiled, not shipped (audit §4: SP-only is a supported
  CMake configuration, not an amputation). JK2 mode (`openjo_sp`) is
  enabled in Phase 3 (§5) in the same tree.
- **What we take / what we leave:**

  | OpenJK component | Decision | Why |
  |---|---|---|
  | SP engine (`code/`), JKA mode | **Take** — the product core | ✅ Stable upstream |
  | SP engine, JK2 mode (`openjo_sp`) | **Take in Phase 3** | Same tree, ⚠ status — hardening scoped in §5 |
  | rd-vanilla renderer (SP variant) | **Take as the translation source** | GL 1.x fixed-function; closest stock renderer to PICA200 of any candidate audited |
  | rd-rend2 (GL 3.2) | **Leave** — dead end | Audit: architecturally impossible on PICA200; also MP-first, SP-incomplete upstream |
  | MP engine (`codemp/`), JK2MV, EternalJK | **Leave** (Phase 4 assessment only, §4.5) | Second project the size of the first |
  | Ghoul2 (`tr_ghoul2`, `.glm`/`.gla`) | **Take** — core | The saber game's animation + per-poly hit system; its CPU cost is Spike B |
  | ICARUS (both interpreter generations) | **Take** — core | All SP scripting/cinematics run on it; both generations ship because JKA and JK2 use different ones |
  | Botlib/AAS | **Take only what SP NPCs use** | SP NPC navigation uses engine AI paths; MP bot routing is out with `codemp/` |
  | OpenAL/SDL2 audio path | **Replace** with NDSP backend (§3.4) | Neither exists on 3DS |
  | SDL2 platform layer | **Replace** with libctru platform layer | Same seam ioQuake3DS already cut on this hardware |
  | Save system | **Take**, retarget paths to SD | Retail save-anywhere behaviour is part of feel |
  | OpenJK-Tools (BehavEd/IBIze, carcass, RoQ compiler) | **Reference only**, PC-side | SP scripts and models ship precompiled inside the user's `.pk3`s; the tools are for verifying script behaviour and the RoQ inventory (§6.1), not build-critical path |

### 1.2 The ioQuake3DS precedent — what to study, what to borrow

masterfeizz's `ioQuake3DS` (GPL-2.0 — licence-compatible with OpenJK's
GPL-2.0; borrowing is legal with credit, recorded in THIRD_PARTY in Nate's
honest-credit pattern) is the only id Tech 3-family code that has ever run
on the target. Study list, in priority order:

1. **Its citro3d renderer backend structure** — how a GL 1.x fixed-function
   call stream is mapped onto citro3d state, how it batches, and how it
   handles Q3 **shader scripts** (the single most transferable artefact in
   existence for Spike A). Where OpenJK's rd-vanilla interfaces align with
   ioquake3's renderer interfaces, code may be adapted; where they diverge
   (Ghoul2 hooks, JKA SP's enhanced effects), ioQuake3DS is a design
   reference, not a donor.
2. **Its threaded-rendering split** — which work runs on which ARM11 core,
   how the command stream crosses cores, what it bought in ms. Our frame
   budget (§6.3) assumes a threaded renderer; this is the precedent that
   assumption stands on.
3. **Its 800px wide mode** — the wide-mono rendering path. Directly
   relevant to the Phase 2 stereo/wide decision point (§4.4): it proves
   the engine family can drive the 800×240 framebuffer arrangement the
   3DS uses for stereo/wide modes.
4. **Its data + packaging pattern** — `.pk3`s on SD, small CIA, the exact
   shape Nate's patch-builder already produces for his other ports.
5. **The wider masterfeizz line** (ctrQuake, Quake2CTR) for 3DS platform
   patterns (audio, input, frontend) where ioQuake3DS itself is thin.

**What ioQuake3DS does *not* give us** (audit §1.6, restated so nobody
over-reads the precedent): Ghoul2, ICARUS, NPC AI, SP map scale. Those are
JK's layer, and they are what Spikes B and C measure.

### 1.3 Native modules — no QVM tax, by construction

- **SP game logic is native code** in both games (GetGameAPI module
  interface; there is no QVM in the SP path — audit §3). The 3DS build
  compiles the game module straight to ARM and links it into the engine
  binary. Zero emulation tax, zero interpreter risk in the product.
- **QVM is not shipped at all in Phases 0–3.** The only place QVM exists
  is MP (`vm_game` modes); since MP is out of scope, the QVM interpreter
  and JIT are excluded from the build. If MP is ever assessed (Phase 4),
  the standing decision is already made: game/cgame/ui compile **natively**
  (`vm_game 0` equivalent), and QVM survives only as a possible fallback
  for unmodified third-party mods — a stretch feature, never a dependency.
- Consequence for the plan: there is no "VM performance" work item
  anywhere in Phases 0–3. CPU risk concentrates exactly where the audit
  put it — Ghoul2, NPC AI, ICARUS — and Spike B measures those.

### 1.4 JK2 SP's "works, needs attention" — where the hardening lives

OpenJK's own matrix marks JK2 SP ⚠ and JKA SP ✅. Plan treatment:

- **JKA first** means the ⚠ is never debugged on an unproven engine. By
  Phase 3, every JK2 SP symptom can be triaged as "JK2-specific" vs
  "engine" in minutes, because the engine half is already hardware-proven.
- **The hardening is catalogued before it is scheduled.** Phase 3 opens
  with a work item (§5.2, item 5.2.1) that enumerates the known JK2 SP
  issues from OpenJK's upstream tracker and from a scripted JK2 SP pass on
  PC OpenJK, and prices them. The audit could not enumerate them; the plan
  does not pretend to. What is known structurally: JK2 SP uses the earlier
  ICARUS generation and the earlier Ghoul2 revision in the shared tree, so
  hardening effort concentrates in script-interpreter edge cases and
  save/load behaviour, not in new systems.
- **JK2 MP is not part of the hardening question at all** — it is not in
  OpenJK (it is JK2MV's separate, staler line) and stays out (§4.5).

### 1.5 Licence obligations (GPL-2.0-only)

- Both games' source is GPL-2.0-only (Raven's 2013 release; OpenJK carries
  it). Shipping binaries means: full corresponding source published (the
  public GitHub repo satisfies this), licence text and copyright notices
  included in every release, no additional restrictions imposed on
  recipients. Nate's all-GitHub model is already shaped like this.
- **No assets, ever.** The repos and releases contain code only. "Star
  Wars," "Jedi Knight," lightsaber™-adjacent branding: the projects are
  named as engine ports in the OpenJK ecosystem's own style, carry a
  not-affiliated-with-Lucasfilm/Disney disclaimer, and use no Lucasfilm
  art or logos. (Naming is Nate's call — §6.6, D8.)
- Borrowed code (ioQuake3DS-lineage or any other) is credited file-level
  in THIRD_PARTY, per Nate's standing honest-credit rule.
- The excised-code rule (§1.1) is also a licence-hygiene rule: building
  exclusively from the excised OpenJK tree keeps the shipped source free
  of the middleware that caused the 2013 takedown.

### 1.6 Repo layout — one repo, one engine, two game builds

**Decision: one repository.** Layout:

```
jedi-knight-3ds/            (working title; naming is D8)
  engine/        OpenJK SP tree (pinned subtree), JK2 mode enabled in Ph.3
  platform3ds/   the 3DS platform layer — shared, game-agnostic:
                   renderer backend (citro3d), NDSP audio backend,
                   input, frontend/menus glue, logging, settings store
  games/
    jka/         JKA build config, RSF (176 MB profile), banner/icon,
                 patch-builder game entry, FBI updater registration
    jk2/         JK2 build config (Phase 3), same pattern
  tools/         PC-side: pk3/RoQ inventory checker, texture-policy tool,
                 log tooling — no game data, ever
  .github/       Actions: tag jka-v* → JKA CIA; tag jk2-v* → JK2 CIA
```

Justification: (a) OpenJK itself is one tree with per-game build toggles —
two repos would fork a shared upstream for no structural reason; (b) the
platform layer is the expensive part of this project and it is
game-agnostic — two repos guarantee it drifts into two dialects, against
Nate's cross-port uniformity rule (a fix that works in one place gets
applied everywhere it applies); (c) JK2's "discount" in Phase 3 *is* this
layout — it is only cheap because the engine, renderer, audio, controls,
and packaging it inherits are the same artefacts JKA shipped. Two CIAs,
two title IDs, two user data folders (`base/` per game, supplied by the
user per game), one codebase.

---

## 2. Phase 0 — the three spikes, expanded

Phase 0 answers the audit's three open measurements before any "port" is
attempted. Each spike is a numbered build, a ~2-minute hardware test, and
a log. **Spike C runs first** (it is the cheapest and it smoke-tests the
entire toolchain + data path); **Spikes A and B then run in parallel**
(B deliberately uses a capped/simple renderer, so it does not wait for A).

### 2.0 Shared foundation + the frame-rate gate structure

| # | Work item | Size |
|---|---|---|
| 2.0.1 | **P0 skeleton.** One devkitARM/libctru/citro3d app from the §1.6 repo: New-3DS RSF (804 MHz, L2, **176 MB profile**), SD data loading from a user-supplied `base/` folder, house log format (build number line 1, flush-per-segment, crash marker file), bottom-screen stats readout, settings-store stub. GitHub Actions builds from tag. Nothing game-specific yet. | M |
| 2.0.2 | **Null-renderer engine boot.** OpenJK SP engine (JKA mode) compiling for ARM with the renderer stubbed to a no-op backend: the engine boots, reads the user's real `.pk3`s, loads a level's data structures, and reports — without drawing a pixel. This is the vehicle for Spike C and the earliest possible proof that the whole stack (compiler, engine, VFS, data) lives on the hardware. | M |

**The frame-rate gate structure (plan decision, proposed for Nate's
ratification — §6.6, D2).** The originals are 60-capable PC games; the
console versions Nate grew up on ran ~30 (Xbox JK2). The New 3DS renders
400×240 — roughly a third of the pixels of the 800×600 these games
targeted — but pays Ghoul2 CPU and, if stereo ships, a second eye. The
honest product bar is therefore:

- **Product PASS bar: a locked 30** — ≥99% of frames ≤33.3 ms
  (distinct-frames accounting), AVG frame time ≤28 ms on representative
  content, worst setpiece segment bounded per §2.x bands. A *locked* 30
  with even pacing beats the Xbox reference version's variable ~30 on
  Nate's own "extra good" terms.
- **60 is measured, not gated.** Every log records how much of the route
  would have fit a 16.7 ms budget. If Phase 0 numbers embarrass the
  30-assumption (Spike A's PASS band leaves this door open explicitly),
  the gate conversation reopens with evidence in hand — it is not
  pre-decided against 60, it is pre-decided against *guessing*.
- **STOP-AND-DECIDE:** content runs but misses the lock in bounded ways
  (90–99% of frames in budget, or the lock holds except in named
  setpieces). Nate decides: accept a tuning programme, accept the dips,
  or re-scope. The spike's job in this band is evidence, not verdict.
- **FAIL:** the audit's kill lines (§2.1–2.3 per spike). A FAIL in any
  spike stops the project at Phase 0 prices.

### 2.1 Spike C — RAM ceiling on the largest JKA levels (runs first)

**Question, precisely:** under the 176 MB profile, with the user's real
data, do JKA's largest levels load and sit resident — and at what texture
policy?

| # | Work item | Size |
|---|---|---|
| 2.1.1 | **Largest-level selection, by measurement.** On PC OpenJK, load the late-game candidates (the Vjun / Korriban-class maps the audit named, plus the Hoth and Chandrila-class maps) and record peak memory per level. The two largest by measured peak become the spike levels — chosen by data, not reputation. | S |
| 2.1.2 | **Memory instrumentation.** Engine-side reporting of hunk, zone, BSP+collision, texture residency, Ghoul2 model/animation residency, and sound cache, plus libctru heap totals, emitted to the log at load-complete and at a scripted in-level walk. (The walk runs under the null renderer — this spike measures memory, not frames.) | M |
| 2.1.3 | **Texture policy implementation (runtime form).** Load-time texture controls: full-res, halved (½ per axis = ¼ bytes), and quartered policies, selectable by config file on SD — one build, three policies, no reinstall between Nate's tests. Policy mechanics: downscale at upload + mip bias; originals in the `.pk3`s are never modified. | M |
| 2.1.4 | **Load timing.** SD load time per level per policy, cold and warm, in the log. | S |

**Test protocol (Nate, ~2 min):** install the numbered build, put his own
`base/` in place, boot, pick Spike Level 1 from the boot menu, wait for
"LOADED" on the bottom screen, press A (scripted 30-second in-level walk),
exit; repeat for Level 2 only if asked. Log: `jkp0-c-log.txt` — build
number, level, policy, peak per-system MB, total peak, load seconds,
allocation failures (count + which system).

**Bands:**
- **PASS:** both levels resident at **full-res textures** with total peak
  **≤150 MB** (≥26 MB left for fragmentation, saves, and Phase 1 growth),
  loads ≤30 s.
- **STOP-AND-DECIDE:** fits only at the halved policy, or peak lands
  150–168 MB, or loads 30–60 s. The texture policy then becomes a product
  decision with the numbers on the table (§6.6, D7).
- **FAIL (audit kill line):** OOM at 176 MB *even after* texture halving,
  or any load >60 s. FAIL here means engine memory surgery, which reprices
  the entire project — Phase 0 stops and reports.

### 2.2 Spike A — Renderer retarget: rd-vanilla → citro3d (shader → TEV)

**Question, precisely:** can Q3 shader scripts, lightmaps, dynamic lights,
and Ghoul2 model rendering be translated onto PICA200's fixed-function
TEV pipeline at 400×240, inside the frame budget, with a bounded visual
degradation budget?

**Translation strategy (the design the spike tests):**
- The backend sits behind rd-vanilla's renderer interface; rd-vanilla's
  GL state stream is intercepted at its QGL shim seam and re-expressed as
  citro3d state — the same seam ioQuake3DS cut (§1.2), adapted to
  OpenJK's interfaces.
- **Shader scripts** (the `.shader` text files in the user's data) are
  parsed by the engine as today; each *stage* is classified at load into
  one of three buckets, and the classification counts are a log output:
  - **MAPS** — the stage's blend function, tcMod, rgbGen/alphaGen, and
    texture transforms are expressible in PICA TEV stages (≤6 stages
    available; Q3 shaders in these games typically use 1–3) plus the
    vertex-shader transform. Expected: the large majority.
  - **DEGRADES** — expressible with a visible approximation: e.g.
    multi-stage effects collapsed to fewer stages, `tcGen environment`
    approximated, animated stages losing a layer, additive glows at
    reduced precision. Degradation must be *named per shader* in the log,
    not silent.
  - **DIES** — no honest fixed-function expression (effects depending on
    framebuffer reads / destination blends PICA can't do, exotic
    deformVertexes). Substituted with the nearest flat material and
    logged by name. Force-lightning / saber-glow class effects are the
    expected residents here and get individual scrutiny — they are the
    game's visual signature.
- **Lightmaps** map to a TEV stage (texture × lightmap × vertex colour is
  the canonical Q3 combine and fits the stage budget); **dynamic lights**
  are capped at a config-set count with nearest-first selection (PICA has
  no per-pixel dynamic lighting of the GL kind; the spike measures how
  many the test content actually uses concurrently).
- **Textures:** uploaded in PICA-native tiled layout, ETC1/ETC1A4 where
  the source format allows, under Spike C's chosen policy; conversion at
  load for the spike (install-time conversion is a Phase 1 optimisation
  decision, §6.1).
- **Ghoul2 rendering** goes through the same backend (models are drawn by
  the renderer, animated by the CPU — the CPU half is Spike B's subject;
  Spike A draws static-posed models so renderer cost is isolated).

| # | Work item | Size |
|---|---|---|
| 2.2.1 | **Backend skeleton.** citro3d backend behind the renderer interface: BSP world rendering, lightmaps, skybox, static-posed Ghoul2 models, sprites. Mono 400×240. Threaded-rendering split per the ioQuake3DS precedent (render thread on a second core). | L |
| 2.2.2 | **Shader classifier + TEV translator.** The three-bucket classification above, with per-shader logging. Includes the effects census: every distinct shader in the test content, bucketed. | L |
| 2.2.3 | **Scripted flythrough harness.** Kejim Post (JK2's first level — the audit's chosen test level: mid-density, indoor/outdoor mix, early Ghoul2 content) as a recorded camera path, plus one JKA level (Tatooine/Mos Eisley exterior — wide-open, sky, long sightlines) as the overdraw counterweight. Same route every build. | M |
| 2.2.4 | **Screenshot capture.** Dev-build top-screen framebuffer dumps at scripted route points, written to SD — the degradation budget is judged on pictures, not adjectives (Nate's periodic-screenshot habit, mechanised). | S |

**Test protocol (Nate, ~2 min):** boot the numbered build, press A,
watch (or don't) the two flythroughs (~40 s each), DONE on the bottom
screen. Log: `jkp0-a-log.txt` — build number, per route: distinct-frames
FPS / AVG ms / MAX ms, frame-time split (CPU submit / GPU / vsync wait),
triangles and draw calls per frame, shader census (total / MAPS /
DEGRADES / DIES with names), dynamic-light peak, plus the screenshot set.

**Bands:**
- **PASS:** median frame ≤25 ms on both routes (leaving ~8 ms of the
  33.3 ms frame for the logic Spike B measures), **and** ≤10% of
  exercised shaders in DEGRADES, ≤2% in DIES with none of the DIES being
  a signature effect (saber blade/glow, Force lightning), **and** the
  route's 60-fit percentage is reported (if median lands ≤16.7 ms, the
  §2.0 gate conversation reopens — that is a PASS with a flag, the best
  outcome Phase 0 can produce).
- **STOP-AND-DECIDE:** median 25–33.3 ms, or DEGRADES 10–20%, or a
  signature effect in DIES with a credible approximation design not yet
  built. Nate decides whether the tuning/approximation programme is
  priced in.
- **FAIL (audit kill lines):** median <20 FPS on Kejim Post with nothing
  else running, **or** >20% of base-game shader scripts visibly
  degrading. Either says the translation tax is structural.

### 2.3 Spike B — CPU: Ghoul2 + NPC AI + ICARUS in a real saber fight

**Question, precisely:** what does the *Jedi layer* — the part Q3A never
had — cost per frame on one ARM11 core, separated into its components?

| # | Work item | Size |
|---|---|---|
| 2.3.1 | **Encounter selection, by PC survey.** Profile candidate worst cases on PC OpenJK with entity/script counts visible: a 6+ NPC saber fight (JKA Yavin courtyard-class fight; JK2 Artus/Kejim battles as alternates). The spike encounter is the measured worst, not a guessed one; the survey numbers (NPC count, concurrent ICARUS scripts, Ghoul2 models live) are recorded in the spike report. | S |
| 2.3.2 | **Component instrumentation.** Separate timers, logged per frame-bucket: Ghoul2 bone transforms; Ghoul2 per-poly hit traces (saber collisions); NPC AI think (including navigation queries); ICARUS interpreter; physics/collision; everything else (residual). If it isn't separated, it isn't measured — a single "logic ms" number cannot price mitigations. | M |
| 2.3.3 | **Capped-renderer encounter build.** The spike encounter playable (scripted player surrogate or Nate free-playing — see protocol) with the renderer deliberately simple (Spike A's backend in whatever state, or flat-shaded stub) so logic cost is isolated from render cost. AI, Ghoul2, ICARUS fully live. | M |

**Test protocol (Nate, ~2 min):** boot, load the encounter fixture save,
**play the fight** (this spike wants a human swinging — AI behaviour
under a scripted player is not the worst case; Nate fighting six Reborn
is), ~90 seconds, HOME out. Log: `jkp0-b-log.txt` — build number,
per-component ms (avg + worst-frame), entity/script peaks, distinct-
frames FPS for reference, and the encounter's PC-survey header for
comparison.

**Bands (against the 33.3 ms frame):**
- **PASS:** total game logic ≤8 ms/frame average in the fight, worst
  frame ≤12 ms — logic takes ≤¼ of the frame, leaving the renderer its
  Spike-A-measured share with margin.
- **STOP-AND-DECIDE:** logic 8–16 ms. The mitigation menu is priced in
  the exit report: AI think-rate throttling for distant NPCs, Ghoul2
  hit-trace simplification options (with feel consequences stated —
  saber hit detection *is* the combat feel, so any simplification here
  is Nate's call, §6.6), ICARUS script audit for pathological scripts.
- **FAIL (audit kill line):** game logic alone >16 ms/frame — logic by
  itself busts half the frame before a pixel is drawn. No renderer work
  fixes that; the Jedi layer would be the wall.

### 2.4 Phase 0 exit report

One document, verdict-first, in the Jak scope's format: per-spike band
achieved with headline numbers; the hardware logs and Spike A's
screenshot set as evidence; the fidelity ledger (every degradation in
force, its cost in pictures, its gain in ms, whether later phases can
reverse it); Phase 1 repriced from measurements; open debts listed
(audio untouched by Phase 0, stereo unmeasured, JK2 unmeasured); and the
decision asked plainly: **GO / REDEFINE (the §2.0 gate) / PARK.**

---

## 3. Phase 1 — Vertical slice: JKA's opening, fully playable

**Slice definition (what "done" means):** from a cold boot on Nate's
3DS — character creation, the Yavin IV opening (crash, Academy intro,
saber training), mission select, and **the two first-tier Tatooine
missions (Merchant Rescue and Droid Recovery) playable end-to-end**:
saber combat against melee NPCs, blaster combat, Force powers as the
game grants them at that tier, ICARUS-scripted sequences running,
saving/loading working, mission completion returning to the Academy
hub and the next tier unlocking. Tatooine is the proving set on purpose:
an exterior town (Mos Eisley — Spike A's overdraw counterweight, now
with a game attached), a sandcrawler interior, Tusken melee + rifle
NPCs, friendly NPCs to protect (an escort-fail state is a real gameplay
system, not a cutscene), and both of the game's combat modes in the
first hour.

### 3.1 Work items

| # | Work item | Size |
|---|---|---|
| 3.1.1 | **Full engine bring-up.** Spike A's backend promoted from flythrough to game renderer (dynamic entities, effects, weather hooks stubbed to their Phase 2 state), Spike C's texture policy as the shipping default, threaded renderer in its shipping shape. | L |
| 3.1.2 | **Controls — full scheme implemented** (§3.2), config-file remappable, with the Xbox pad scheme as the default's ancestor. | M |
| 3.1.3 | **Saber feel validation rig** (§3.3): duel-arena test fixture + the feel checklist as numbered hardware builds from the *first* playable build, not after content is done. | M |
| 3.1.4 | **NDSP audio backend** (§3.4) in shipping shape. | L |
| 3.1.5 | **Saves.** Retail save-anywhere + mission checkpoints retargeted to SD; save fixtures (per-mission start saves) generated as the standing test ladder. Corrupt-save behaviour tested deliberately (Nate's save-protection standard from the Pokémon ports applies). | M |
| 3.1.6 | **Menus + mission select.** PC menus reworked for 400×240 + touch; the mission-select screen is the game's own UI, and doubles as the dev test ladder (every unlocked mission is one tap from a test). Character creation fully functional (species/gender/outfit/saber hilt + colour — all data-driven from the user's `.pk3`s). | M |
| 3.1.7 | **Bottom screen, v1** (§3.5): Force palette + inventory + vitals. | M |
| 3.1.8 | **Cinematic path.** In-engine ICARUS cinematics playing (letterboxed, skippable, retail behaviour); RoQ clips per the §6.1 inventory result. | M |

### 3.2 Controls — solving the button budget explicitly

JKA's PC input list is large: move, look, jump, crouch, primary attack,
alt attack, use, saber on/off, saber style cycle, weapon prev/next, up
to eight selectable Force powers, inventory items, walk toggle, quick
save/load. The 3DS offers: Circle Pad, C-Stick, D-pad, A/B/X/Y, L/R,
ZL/ZR, Start, Select, touchscreen, gyro. The scheme below accounts for
**every** retail input; anything not on a button is on the touch
palette, by design, not by omission.

| Input (retail function) | 3DS mapping | Notes |
|---|---|---|
| Move | Circle Pad | Analog magnitude preserved (walk/run by tilt) |
| Look / camera | C-Stick | Third-person saber camera + first-person blaster aim |
| Primary attack (swing / fire) | **R** | The Xbox scheme's trigger lineage |
| Alt attack (saber throw / alt fire) | **ZR** | |
| Selected Force power (quick slot 1) | **L** | Hold-to-channel powers (Grip, Lightning, Drain) work on hold |
| Quick Force power (quick slot 2) | **ZL** | Two slots + palette covers 8 powers without a menu dive |
| Aim mode (blaster zoom + gyro fine aim) | **ZL hold while a blaster is out** | Contextual: ZL is slot 2 with saber out, aim with blaster out — the held weapon decides; shown on the bottom screen so it is never a guess |
| Jump (hold = Force jump) | **A** | Retail hold-to-charge behaviour unchanged |
| Crouch | **B** | Toggle in settings (retail default behaviour preserved) |
| Use / interact | **X** | |
| Saber style cycle (fast/medium/strong; dual↔single, staff) | **D-pad ↑** | In-combat reachable — style switching mid-fight is core JKA play |
| Saber on/off + weapon draw | **D-pad ↓** | Retail toggle semantics |
| Weapon prev / next | **D-pad ← / →** | |
| Force power selection (all powers) | **Touch palette** (bottom screen) | Tap a power → assigns to L; long-press → assigns to ZL. Also usable as direct-cast for non-combat powers (Heal, Sense) |
| Inventory (bacta, binoculars, sentry, seeker…) | **Touch icons** | Tap-to-use, retail counts/effects |
| Walk toggle | **Select** | |
| Menu / pause | **Start** | |
| Quick save / quick load | **Touch buttons in pause + settings-mapped combo** (default: Select+↑ / Select+↓) | Retail quicksave exists; it gets a physical path, not just a menu |
| Gyro aim | Active in aim mode; subtle camera assist optional | Default OFF for saber, ON-in-aim-mode for blasters is the proposed default — Nate's call (§6.6, D3) |

Design rules: nothing gameplay-critical lives *only* on touch (touch
is selection and convenience; the fight is on physical controls); the
scheme is remappable via the settings store; and the whole scheme is
validated in §3.3's feel rig, not on paper.

### 3.3 Saber combat feel — validated first, on hardware, repeatedly

The saber system is the game. If it feels wrong, nothing else in this
plan matters — so feel validation is a Phase 1 work item with its own
fixtures, not a Phase 2 polish hope.

- **Duel fixture:** a dev-menu-reachable arena (Yavin courtyard geometry)
  spawning a configurable opponent set (1 training remote → 1 Reborn →
  3 Reborn), retail AI and retail saber physics. Nate reaches it in
  under 30 seconds from boot. This is also Spike B's encounter, grown
  up — the CPU numbers and the feel verdict come from the same room.
- **The feel checklist** (each item is a pass/fail on hardware, judged by
  Nate, iterated per numbered build):
  1. Input-to-swing latency: a swing starts the frame the button lands —
     no perceptible lag at 30 fps locked.
  2. Swing arcs register where the blade visually is: Ghoul2 per-poly
     traces hitting on contact, sparks/sound on the contact point.
  3. Blocking feels automatic and fair (retail behaviour: block when
     saber is out and not attacking) — no "I was holding block" deaths
     that PC doesn't produce.
  4. Camera: third-person camera never loses the opponent in a duel,
     never clips inside geometry in the arena or Mos Eisley's alleys.
  5. Style switching mid-combo (D-pad ↑) lands without dropping inputs.
  6. Saber throw (ZR) tracks and returns retail-true.
- **Hit detection integrity rule:** the per-poly Ghoul2 trace is not
  simplified to bounding boxes to buy CPU time without Nate's explicit
  sign-off (§6.6, D5) — that trade changes what the game *is*. If Spike
  B says we need the ms, the mitigation order is: AI throttling first,
  effects second, hit model last and only by decision.
- **Dismemberment:** ships at **retail defaults** (the PC game's own
  cvar defaults — limited dismemberment as Raven shipped it). The
  fuller dismemberment cvars are exposed in the settings menu (a
  settings surface is Nate's house pattern; changing the *default* is
  not). Taste call is Nate's (§6.6, D4).

### 3.4 Audio — OpenAL → NDSP backend design

OpenJK's audio path (SDL2/OpenAL) is replaced wholesale; neither library
exists on the 3DS. Design:

- **Voice model:** NDSP's 24 hardware voices behind an allocator with
  retail-shaped priorities: player saber hum/swing > NPC saber >
  blasters/impacts > voiceover > ambient loops > UI. Voice stealing is
  lowest-priority-first with a minimum-age guard (no stealing a sound
  younger than ~100 ms — prevents saber-hum churn in big fights).
- **Budgets (plan numbers, measured in Phase 1):** ≤20 voices in
  gameplay use, 4 reserved (voiceover + UI + music ducking headroom);
  sound cache (decoded PCM for WAV-class effects) ≤24 MB of the §6.2
  budget; MP3-class effects decoded at load into the cache.
- **Music:** JKA's dynamic music (explore/combat crossfading MP3
  streams) = **2 concurrent decode streams**, decoded on the second
  core alongside the render thread's off-peak time, ring-buffered.
  Crossfade timing is retail (the music system is part of feel; its
  state machine is untouched, only its output device changes).
- **Voiceover:** streamed MP3 with top steal-priority after the player —
  mission dialogue must never be the voice that gets stolen.
- **Latency rule:** saber swing/clash sounds are triggered from the
  game-logic frame that detects the hit, not polled — audio lag on a
  clash is a feel bug and is checked in §3.3's rig.

### 3.5 Bottom screen — the Force palette screen

Role (informational + selection, per Nate's rules — no new gameplay
information the PC player doesn't have, no gameplay mechanics added):

- **Force palette grid:** all learned powers with level pips; tap =
  assign to L, long-press = assign to ZL; current L/ZL assignments
  always visible (this is what makes the §3.2 two-slot scheme honest).
- **Inventory strip:** item icons with counts, tap-to-use.
- **Vitals mirror:** health / shields / Force meter — the same numbers
  the top-screen HUD shows, bigger and touch-adjacent.
- **Context panel:** current mission objective text (from the game's
  own objective data) — genuinely useful in missions like Droid
  Recovery, and it's the game's own text, not an added guide.
- In menus, the bottom screen carries descriptions/details while the
  top carries the list (mission select: mission briefing text below,
  tier map above).

### 3.6 Phase 1 exit gate

The slice is done when, on Nate's hardware: the §3 slice content plays
end-to-end from cold boot with no mission-blocking defect; the §2.0
product gate holds across the slice's own content (locked 30, Tatooine
exteriors included); §3.3's feel checklist is signed off by Nate; saves
survive a deliberate mid-write power-cut test; and the log set (per-
mission FPS/AVG/MAX + memory) is on file as the Phase 2 baseline. **If
the feel checklist can't pass, Phase 2 does not start** — content
volume on top of wrong-feeling saber combat is waste.

---

## 4. Phase 2 — Full Jedi Academy

### 4.1 Content completion, on the mission ladder

JKA's structure is the test plan: tiers unlock in groups, every mission
is a discrete numbered-build test with its start-save fixture (§3.1.5).
Completion proceeds tier by tier; a mission is "in" when it plays
start-to-finish on hardware at the product gate with its scripted
sequences, NPCs, and fail states working. The full SP campaign: the
Yavin opening, three mission tiers (Tatooine, Corellia, Blenjeel,
Bakura, Hoth, Zonju V, Ord Mantell, Chandrila, Byss-class stops), the
mid-game setpieces, and the Korriban finale — all of it, no mission
skipped or stubbed.

### 4.2 The setpieces get named attention

- **Vehicles:** the swoop-bike section, the AT-ST walker section, the
  tauntaun ride — each is a different control/physics mode and each gets
  its own numbered build + hardware verdict (vehicle handling is feel,
  and feel is not extrapolated from the duel rig).
- **Weather and the enhanced SP renderer:** JKA SP's vanilla renderer
  carries weather (rain on Vjun-class levels) and heavier effects than
  JK2's — overdraw against ~6.4 GB/s is the audit's standing GPU risk,
  and weather levels are where it will show. They are tested as worst
  cases, not averages.
- **The biggest fights:** late-game multi-NPC encounters re-run the
  Spike B protocol as a regression (same instrumentation, shipped
  content) — if a finale fight exceeds Spike B's encounter, Spike B's
  bands are re-judged against the real worst case before sign-off.
- **The finale duel** (Korriban): the feel checklist (§3.3) re-run
  against the game's actual final opponents.

### 4.3 Performance pass — from measurements, not vibes

Per-mission logs (the §3.6 baseline, extended across all missions)
drive a targeted pass: worst missions first, each fix measured on the
mission it claims to fix, uniformity rule applied (a fix that works in
one mission is checked everywhere it applies). Levers, in the order
they're spent: texture policy per level class, dynamic-light caps,
effects stage reductions from Spike A's DEGRADES list, AI think-rate
distance throttling. The hit model is not a lever (§3.3 rule).

### 4.4 Stereo — implementation and its decision point

Stereo is the extra-good ambition for this project: first-person
blaster sections and third-person saber combat in real depth is the
thing no other version of these games has ever offered.

- **Implementation:** dual-eye rendering through citro3d's stereo path
  (the 800px framebuffer arrangement ioQuake3DS's wide mode precedes),
  depth slider honoured, interaxial/convergence tuned for a third-
  person camera (the duel camera distance is the tuning reference).
- **Cost:** a second render pass over the scene. GPU and submission
  costs roughly double for the render share; logic does not change.
- **Decision point (hard gate, mid-Phase 2, before polish):** stereo is
  judged on the slice's worst content (Tatooine exterior + a 3-NPC
  duel) with the product gate applied *in stereo*: **locked 30 in
  stereo → stereo ships, default ON** (Nate's call, §6.6 D6). **Stereo
  reaches only STOP band →** Nate decides: stereo default OFF (present
  for those who want it), stereo in blaster sections only, or mono-only
  with the "extra good" debt paid elsewhere (loads, pacing, bottom
  screen). **Stereo below STOP →** mono ships; the attempt is
  documented, not shipped broken.
- 2D/3D slider behaviour is the hardware's own (slider off = mono
  render, and the mono path must be the same build, not a fallback
  build).

### 4.5 Multiplayer — the honest assessment

**Out of Phases 0–3. SP is the product.** The full picture, so the
decision is informed rather than defaulted:

- JKA MP *exists* in OpenJK ✅-stable, and EternalJK is the living
  client lineage — the source situation is good. Transport is not
  fantasy either: ioQuake3DS shipped working online UDP multiplayer on
  this exact hardware, and 3DS local wireless exists.
- Against: `codemp/` is a second engine the size of the first (its own
  game/cgame/ui modules, botlib/AAS in full, its own renderer needs);
  MP saber combat's feel bar is set by a duel culture built on mouse
  precision and high frame rates; and JK2 MP isn't in this tree at all
  (JK2MV, last release 2018). Local-wireless-only MP (the realistic 3DS
  target) is a different, smaller thing than the PC MP ecosystem and
  would need its own design pass, its own Phase 0 (native modules,
  §1.3's standing decision, applies), and its own feel verdict.
- **Standing recommendation:** a **Phase 4 assessment spike** (one
  build: JKA MP engine, one duel map, two 3DS units on local wireless,
  Nate duels a second player or a bot) is scoped *after both SP games
  ship*, and only if Nate asks. Nothing in Phases 0–3 is designed
  against it (native modules, shared renderer — MP inherits whatever SP
  proves, if it ever happens).

### 4.6 Polish and feel parity

- Settings surface in Nate's house style (L+R+Y-class in-game settings
  where the platform pattern applies; config store shared with his
  other ports' conventions): texture policy override, gyro toggles,
  dismemberment cvars (§3.3), stereo default, subtitle/UI options —
  retail defaults everywhere, changes are the user's.
- Feel parity checklist against PC OpenJK and the Xbox reference:
  movement speeds, saber damage behaviour, Force costs, enemy accuracy
  — all retail constants, verified by the fact that the game code is
  unmodified; any platform-forced deviation is listed in release notes,
  not hidden.
- Release candidate process: full-campaign hardware playthrough on
  numbered RC builds, screenshot log across the campaign, then the
  §5.4 packaging path.

### 4.7 Phase 2 exit gate

Full JKA campaign completable on hardware at the product gate; stereo
decision (§4.4) executed and documented; §4.3's worst-mission list
cleared or explicitly accepted by Nate; release candidate shipped via
§5.4's packaging (JKA's own release does not wait for JK2).

---

## 5. Phase 3 — Jedi Outcast on the proven engine

### 5.1 What carries over for free (the discount, itemised)

| Artefact | State on arrival in Phase 3 |
|---|---|
| citro3d renderer backend incl. shader→TEV translator | Shipping-proven in JKA; JK2's shader set is the older, smaller dialect of the same system |
| NDSP audio backend + voice allocator + music streams | Shipping-proven; JK2's content is the same formats |
| Controls scheme + touch palette + remapping | Proven; JK2 has *fewer* inputs (no dual/staff styles, fewer powers) — the scheme shrinks, it doesn't change |
| Texture policy, memory discipline, 176 MB profile | Proven; re-measured per §5.2.3 |
| Data pipeline, patch-builder entry pattern, FBI registration, Actions release flow | Proven; JK2 is a second game entry (§5.4) |
| Logging/test infrastructure, save fixtures pattern, screenshot habit | Proven |
| Saber feel checklist + duel rig | Proven as a *method*; re-run, not assumed (§5.2.4) |

### 5.2 What is JK2-specific

| # | Work item | Size |
|---|---|---|
| 5.2.1 | **SP hardening catalogue.** Enumerate the ⚠: OpenJK's upstream JK2 SP issue list + a full PC OpenJK JK2 SP pass with every divergence from retail behaviour noted; each item priced and classified (script edge case / save behaviour / Ghoul2 revision difference / other). This catalogue *is* the Phase 3 scope — it is written before engine work starts, so JK2's price is known before it's paid. | M |
| 5.2.2 | **Hardening fixes**, per the catalogue. Expected centre of mass: the earlier ICARUS generation's edge cases and JK2-revision Ghoul2 behaviour. Sized after 5.2.1 — plan allowance L, re-priced by the catalogue. | L |
| 5.2.3 | **RAM/level re-measurement.** Spike C's protocol re-run against JK2's largest levels (the late-game Yavin / Doomgiver-class maps and Nar Shaddaa's vertical sprawl are the candidates; selection by PC measurement, as before). JK2 shipped for 64 MB systems — the expectation is *more* headroom than JKA, but it is measured, not assumed. | S |
| 5.2.4 | **Saber feel, re-validated for JK2's system.** JK2's saber is the pre-Academy form: three stances unlocked progressively through the campaign, no dual/staff, different tuning constants and a different throw. §3.3's checklist re-run in a JK2 duel fixture (Desann-class opponent behaviour is JK2's own). JKA's sign-off does not transfer — the constants differ, so the verdict must too. | M |
| 5.2.5 | **The no-saber opening validation** (§5.3). | M |
| 5.2.6 | **JK2 campaign completion ladder.** JK2 is linear (no mission select), so the test ladder is start-of-level save fixtures for every level, generated on the proven engine — the same fixture discipline, a different index. Full-campaign hardware playthrough before RC. | M |

### 5.3 The no-saber opening — a named validation problem

JK2 withholds the lightsaber for its opening hours: Kejim Post and the
Artus missions are **blaster-only** (Bryar pistol, E-11, bowcaster as
it comes), and the campaign's first impression — for a returning player
and for this port's reputation — is a shooter, not a saber game. Risks
specific to the port: if blaster feel is off (aim, hit feedback, enemy
accuracy), the port reads as broken *before it ever shows its best
system*. Validation plan:

- **Blaster feel checklist** (hardware, numbered builds, Kejim Post
  fixture): E-11 spread/accuracy matches retail behaviour (verified
  against PC, not memory); hit feedback (impact effects, sounds via
  §3.4's latency rule) lands on the shot frame; gyro aim (§3.2) earns
  its place here specifically — the opening is where fine aim matters
  most and where the C-Stick alone is most likely to feel thin.
- **The full Kejim + Artus run** as one hardware test (the audit chose
  Kejim Post as Spike A's level for a reason — by Phase 3 it is the
  most-measured level in the project, and the opening verdict rides on
  the best-instrumented content we have).
- **The Yavin trial / saber acquisition** is the phase's feel gate:
  the moment the saber arrives must land with §5.2.4's checklist green,
  because the contrast *is* the game's design.

### 5.4 Release packaging — both games

- **Patch-builder:** two game entries (JKA, JK2), each: locate the
  user's own install (Steam/GOG `GameData/base/`), verify the required
  `.pk3`s by name + checksum against the known retail set (a wrong or
  incomplete data set fails loudly at build time, not on the 3DS),
  apply the §6.1 texture policy if install-time conversion is in force,
  emit the SD data folder. No game data passes through GitHub or the
  release artefacts — the builder runs on the user's machine against
  the user's files, exactly as Nate's ROM ports do.
- **FBI fork updater:** both titles registered for update delivery,
  same as Nate's other ports.
- **GitHub Actions:** tag-driven (`jka-v*`, `jk2-v*`), clean-room build
  of the CIA from the public repo, identical artefact for every user
  including Nate. Build number self-reports in-game and in every log
  (house rule).
- **Release notes** carry: the platform-forced deviations list (§4.6),
  the fidelity ledger summary, and the data requirements (which retail
  version, how big, where it goes) in plain language.

### 5.5 Phase 3 exit gate

JK2 campaign completable on hardware at the product gate; §5.2.1's
catalogue cleared or explicitly accepted item-by-item by Nate; §5.3's
opening verdict green; JK2 shipped via §5.4. At that point the project
is two shipped games on one engine, and §4.5's Phase 4 question is the
only thing left on the table.

---

## 6. Cross-cutting

### 6.1 Data pipeline

- **Runtime truth:** `.pk3` is zip; the engine's VFS reads the user's
  archives natively. **No conversion is required to run** — this is the
  audit's cleanest finding and the pipeline is built to preserve it:
  the default install is "copy `base/` to the SD folder, done."
- **Texture policy has two possible homes, decided by Spike C:**
  (a) *runtime policy* (default assumption): downscale-at-upload per
  §2.1.3, zero install-time work, cost paid in load time; (b)
  *install-time conversion*: patch-builder pre-converts textures into a
  supplementary override `.pk3` (same VFS, higher priority) with
  pre-scaled, PICA-friendly formats — faster loads, a bigger builder.
  Spike C's load-time numbers choose; if (a) holds loads ≤30 s at the
  chosen policy, (b) is never built.
- **First-load cache (either home):** converted textures may be cached
  to SD after first load (keyed by data checksum) so the conversion
  cost is paid once per level, ever. The cache is user data on the
  user's card, regenerable, never shipped.
- **RoQ verification — an early, explicit task** (the audit flagged the
  file-by-file RoQ inventory as UNVERIFIED): a PC-side tool in `tools/`
  inventories the retail `.pk3`s (both games) for `.roq` files — count,
  total seconds, which are mission-critical vs logos/stingers. Runs in
  Phase 0 alongside Spike C (it needs no hardware). Expected outcome
  per the audit: a handful of marginal clips, with the in-engine RoQ
  decoder (1999-CPU-class software decode) simply carried over. Worst
  case is bounded and known in advance of Phase 1: if a clip matters
  and decode cost surprises, install-time transcoding is the named
  fallback — decided from the inventory, not discovered mid-Phase 1.
- **Integrity:** the builder verifies required archives by checksum
  (§5.4); a mismatched data set (modded `.pk3`s, wrong game version)
  produces a named error, because "crashes on level 3" is not an
  acceptable diagnostic for a data problem.

### 6.2 Memory budget (176 MB profile — plan ceilings, Spike C verifies)

| Consumer | Ceiling | Notes |
|---|---|---|
| Engine core + platform layer resident | 20 MB | Code, static data, frontend |
| Hunk (level BSP, collision, shaders, entities) | 48 MB | Per-level, cleared on load — the Spike C per-system log verifies the real split |
| Zone / dynamic game state | 16 MB | NPCs, ICARUS state, Ghoul2 instances |
| Textures resident | 40 MB | At the Spike-C-chosen policy; the policy exists to defend this line |
| Ghoul2 models + animations | 16 MB | All NPC/player models in a level's set |
| Sound cache (decoded PCM) | 24 MB | §3.4's budget |
| Music stream buffers + misc I/O | 4 MB | 2 decode streams, ring buffers |
| Save scratch + screenshot/log buffers | 2 MB | |
| **Subtotal** | **170 MB** | |
| Fragmentation / growth reserve | 6 MB + whatever Spike C's ≤150 MB PASS line leaves | Spike C's PASS demands peak ≤150 MB on the largest levels at full policy — if reality beats the table, the table is rewritten from the log, not defended |

(Framebuffer/VRAM is PICA-side (6 MB VRAM) and budgeted in the renderer,
not against this table; the 800×240 stereo arrangement's VRAM cost is a
§4.4 measurement.)

### 6.3 Frame-time budget (33.3 ms @ locked 30 — plan allocations)

| Consumer | Budget | Measured by |
|---|---|---|
| Game logic: NPC AI + physics + ICARUS | ≤8 ms | Spike B PASS line |
| Ghoul2 animation + hit traces | (inside logic line; separately instrumented — Spike B reports it as its own number and Phase 1 re-budgets if it dominates) | Spike B |
| Renderer CPU (traversal + submission) | ≤6 ms | Spike A frame split |
| GPU render (mono) | ≤14 ms | Spike A frame split |
| Audio (amortised; decode on second core) | ≤1.5 ms main-core equivalent | Phase 1 audio milestone |
| Engine housekeeping, input, saves amortised | ≤2 ms | Phase 1 slice logs |
| **Total allocated** | **≤31.5 ms** | ≥1.8 ms sync margin inside the 33.3 ms frame |
| *Aspirational column (not a gate): the same table at 16.7 ms* | logic ≤4, GPU ≤7 | Reported per §2.0 — evidence for a future gate conversation, not a promise |

### 6.4 Testing & logging infrastructure

- **Numbered builds, always** — the build number is in the CIA, on the
  bottom screen at boot, and on line 1 of every log. Nate never has to
  caption a log; the log captions itself.
- **House log format** for every test build: distinct-frames
  FPS/AVG/MAX, frame-time split (logic components / CPU submit / GPU /
  vsync wait), memory peaks where relevant, flush-per-segment, crash
  marker + partial log preserved (a crash is a measurement).
- **Save fixtures as the test ladder:** per-mission (JKA) and
  per-level (JK2) start saves, generated once, kept pristine, copied
  out for tests — Nate's established fixture discipline from the
  Pokémon ports.
- **Screenshot log:** dev builds dump scripted-point screenshots
  (Spike A onward); release-candidate builds get a campaign-wide
  screenshot pass — Nate's periodic-screenshot habit, so he can *see*
  the port's state without watching a screen for hours.
- **Emulator:** quick, targeted checks only (a script fires, a menu
  renders); no verdict ever rests on it. Hardware logs beat emulator
  impressions, in that order, always.

### 6.5 Risk register

| # | Risk | Phase | Likelihood / impact | Mitigation in this plan |
|---|---|---|---|---|
| R1 | Shader→TEV translation long tail: the last 10% of shaders eat half the renderer schedule | 0–2 | Medium / high | Spike A's census makes the tail *countable* before Phase 1; DEGRADES/DIES are named per shader, so the tail is a list, not a fog |
| R2 | A late-game setpiece exceeds Spike B's encounter (Spike B measured the wrong worst case) | 2 | Medium / high | §4.2 re-runs the Spike B protocol on shipped setpieces as regression; encounter selection was by PC survey, and the survey method re-runs cheaply |
| R3 | ICARUS edge case soft-locks a mission mid-campaign | 1–3 | Medium / high (per incident) | Mission ladder + start-save fixtures localise any lock to one mission; scripts are data (user's), so a lock is an interpreter bug with a reproducible fixture, not a content mystery |
| R4 | RAM fragmentation over long sessions (hours-long play vs spike-length tests) | 2 | Medium / medium | §6.2 reserve + a Phase 2 soak test (campaign-length session, memory logged hourly) before RC |
| R5 | Stereo cost kills the 30-lock | 2 | Medium / medium | §4.4 decision point is *before* polish, with pre-agreed outcomes for every band — stereo failing is a decision, not a crisis |
| R6 | JK2 SP's ⚠ is worse than the label (catalogue comes back heavy) | 3 | Low–Medium / medium | §5.2.1 prices it before work starts, on a proven engine; worst case JK2 slips, JKA is already shipped and unaffected |
| R7 | RoQ inventory surprise (more/longer clips than expected) | 0–1 | Low / low | §6.1 verification is a Phase 0 task with a bounded worst case and a named fallback |
| R8 | Upstream OpenJK drift makes the pin stale / a needed fix lands upstream mid-project | all | Low / low | Pin discipline (§1.1): merges are deliberate events after a hardware-passed build |
| R9 | Music decode + render thread contend on the second core during combat transitions | 1 | Medium / low | §3.4 budgets decode as off-peak second-core work; the duel rig (§3.3) tests exactly the transition case |
| R10 | Trademark/naming complaint against the release presentation | release | Low / medium | §1.5 naming discipline (engine-port naming, disclaimer, no Lucasfilm art) from the first public artefact, not retrofitted |
| R11 | Scope creep toward MP mid-project ("while we're in there…") | 2–3 | Medium / medium | §4.5 is written down: MP is a Phase 4 *question*, and Phases 0–3 contain no MP-shaped work to "just finish" |

### 6.6 Decisions only Nate can answer

| # | Decision | When it's needed | Plan's proposal |
|---|---|---|---|
| D1 | Accept the **176 MB profile** (and its HOME-menu behaviour) as the shipping profile | Phase 0 start | Accept — the audit says 124 MB is not a plan |
| D2 | Ratify the **frame-rate gate**: locked-30 PASS / 60 measured-not-gated (§2.0) | Phase 0 exit at the latest | As proposed; reopen only on Spike A evidence |
| D3 | **Gyro aim default**: off / blasters-aim-mode only / always-on assist | Phase 1 controls milestone | Aim-mode-only default, off for saber |
| D4 | **Dismemberment**: retail defaults + settings-exposed cvars | Phase 1 | As proposed in §3.3 |
| D5 | Any **hit-model simplification** if Spike B demands the ms | Only if Spike B lands STOP | Default answer is *no*; mitigations in the §2.3 order first |
| D6 | **Stereo default** if it passes its gate (ON vs OFF), and the STOP-band stereo outcome | §4.4 decision point | Default ON if it passes locked; STOP outcome is his taste call |
| D7 | **Texture policy** if Spike C lands STOP (halved as standard vs full-res with longer loads) | Phase 0 exit | Evidence first; this row exists so the choice is his, not the plan's |
| D8 | **Project/release naming** (trademark care, §1.5) | Before anything public | Engine-port-style naming + disclaimer |
| D9 | **Phase 4 (MP assessment)** — ever, and only after both SP games ship | Post-Phase 3 | Recommendation: ask then, not now (§4.5) |
| D10 | **JK2 catalogue acceptance** — any ⚠ items left unfixed at JK2 RC | Phase 3 exit | Item-by-item, from §5.2.1's catalogue |

### 6.7 Effort summary (t-shirt sizes, relative only)

S ≈ a focused day or two · M ≈ several days · L ≈ one-to-two weeks of
focused work · XL ≈ a month-class item. Plan judgement throughout —
these size the work against Nate's other port projects and are
explicitly not a schedule.

| Phase | Shape | Contents in brief |
|---|---|---|
| Phase 0 | **L–XL** | Skeleton + null-renderer boot (2× M); Spike C (S+M+M+S); Spike A (L+L+M+S); Spike B (S+M+M); RoQ inventory (S); exit report (S) |
| Phase 1 | **XL** | Engine bring-up (L), audio backend (L), controls (M), feel rig (M), saves (M), menus (M), bottom screen (M), cinematics (M) |
| Phase 2 | **XL** | Tier-by-tier completion, setpiece builds, perf pass, stereo implementation + decision, soak test, RC process |
| Phase 3 | **L–XL** | Catalogue (M) + hardening (L, re-priced by catalogue) + re-measurement (S) + feel re-validation (M) + opening validation (M) + ladder (M) + packaging (S–M, pattern proven) |
| Cross-cutting infra | **M–L**, mostly inside Phase 0–1 | Logging/fixtures/screenshot tooling, data-pipeline tooling |

**Whole project: two games, one engine — the second game is priced at
roughly a third of the first**, which is the entire argument for the
Academy-first order: every expensive artefact (renderer, audio,
controls, pipeline) is built once, judged once, and inherited once.

---

## Sources / basis

- Foundation audit (all source-state, fit, and precedent claims):
  `~/workspace/jedi-knight-audit.md` — OpenJK repo + README, ioQuake3DS,
  JK2MV, EternalJK, JKXR, Android ARM/GLES build lines, period system
  requirements, .pk3 data roles (URLs in the audit's source list).
- House format, gate structure, and test-protocol standard:
  `~/workspace/jak-phase0-scope.md`.
- Nate's ranked list and project context: `~/workspace/port-ideas.md`.
