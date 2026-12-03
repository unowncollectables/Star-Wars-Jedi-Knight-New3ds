# Stream 6 — Plan Stress-Test: Jedi Knight (JK2/JKA) → New 3DS

Adversarial review of `~/workspace/jedi-knight-full-plan.md` against primary
evidence. Verdict-first, per assumption. Verdicts: **CONFIRMED** (survives
attack), **WEAKENED** (direction right, specifics wrong/overstated),
**BROKEN** (assumption is false as stated), **UNTESTED** (no evidence either
way; the test that would settle it is named).

## What I pulled (per Nate's download permission)

- `downloads/stream6/OpenJK/` — `git clone --depth 1 https://github.com/JACoders/OpenJK`
  (HEAD `e0d2d8e` "fixed vehicle scaling bug (#1350)"). Read as text only;
  nothing built or run.
- `downloads/stream6/ioQuake3DS/` — `git clone --depth 1 https://github.com/masterfeizz/ioQuake3DS`
  (includes the SMP/render-thread commit history referenced below).
- No game data was downloaded or needed. Where a measurement genuinely
  requires the retail `.pk3`s, it is flagged UNTESTED rather than fetched.

Sibling chapters 01–05 were not present when this stream ran; every verdict
below stands on evidence gathered in this stream.

---

## 1. The locked-30 product gate (§2.0)

**Verdict: CONFIRMED as the bar — but two of its three supporting legs are
weaker than the plan states, and the tick structure changes what Spike B
must measure (see §7c).**

### 1a. "The console versions Nate grew up on ran ~30 (Xbox JK2)"

**WEAKENED.** No primary source found states an Xbox frame-rate cap or a
locked ~30. What the period record actually shows is *variable and below
PC, with crowd-dependent stutter*:

- TheForce.Net's console review: the console versions "don't come close to
  the original PC release in terms of the frame rate."
  (http://theforce.net/videogames/reviews/outcastconsole.asp)
- Gaming Nexus's Xbox review: graphics "very good with only a minor stutter
  or two when the screen is mobbed with people and projectile shooting."
  (https://www.gamingnexus.com/Article/50/Jedi-Knight-II-Jedi-Outcast)
- GameSpot's preview noted "the frame rate hitches quite a bit" (pre-release
  build, so weak evidence either way).
  (https://www.gamespot.com/articles/jedi-knight-ii-jedi-outcast-preview/1100-2875337/)
- IGN's GameCube review called that version's framerate "erratic and
  constantly alternates between smooth and choppy" — the Xbox version was
  the better of the two, but "better than erratic" is not "locked 30."
  (via Wikipedia's review summary, https://en.wikipedia.org/wiki/Star_Wars_Jedi_Knight_II:_Jedi_Outcast)

Correction: the plan's sentence should read "the Xbox reference ran
*variably, below PC, with stutter under crowds*" — which actually makes the
plan's own argument *stronger* (a locked 30 beats the reference by more
than claimed), but the "~30" figure itself is unproven precision and
should not be cited as a measurement.

### 1b. What the engine family does at 400×240 (ioQuake3DS evidence)

**CONFIRMED, with a scope limit.** ioQuake3DS v1.2.0 shipped multi-threaded
rendering and 800px mode on New 3DS, and player reports describe Q3A as
fluid/impressive in busy fights (GameBrew changelog;
https://www.gamebrew.org/wiki/IoQuake3DS ; GBAtemp release thread,
https://gbatemp.net/threads/release-quake-iii-ioquake3ds.532255/).
That supports "the Q3 renderer family is not the wall at 400×240."
Scope limit: Q3A content has no Ghoul2, no ICARUS, no SP-scale maps — the
plan already says this (§1.2), so the leg holds as far as it reaches.

### 1c. The games' own tick/logic structure — the finding the plan missed

**The plan's framing is incomplete in a way that matters.** In OpenJK SP
source (this stream's clone):

- `code/server/sv_init.cpp:397` — `sv_fps` defaults to **20**.
- `code/server/sv_main.cpp` `SV_Frame()` — game logic runs in fixed chunks:
  `frameMsec = 1000 / sv_fps->integer` (50 ms), accumulated via
  `sv.timeResidual`, and `ge->RunFrame(sv.time)` executes **only in whole
  50 ms steps**, however fast the renderer draws.

Consequences:

1. **Render rate and logic rate are already decoupled in the retail
   design.** Going from 30 → 60 render does not speed up, slow down, or
   re-time game logic at all; it only changes client-side
   interpolation/presentation smoothness. The 30-vs-60 question is
   therefore *purely* a presentation question — which makes locked-30
   *easier* to defend than the plan argues (no feel risk to logic), and
   makes "60 measured, not gated" exactly right.
2. **Logic cost is bursty, not smooth.** At a 30 fps render, a 50 ms tick
   lands on roughly 2 of every 3 frames. Tick frames carry a full
   `RunFrame` (AI + Ghoul2 + ICARUS for the whole level state); non-tick
   frames carry ~none. Any budget or PASS band expressed as "logic ≤ X ms
   per frame *average*" understates the tick-frame cost that actually
   decides whether the lock holds. Spike B's bands (§2.3) do include a
   worst-frame line (≤12 ms) — good — but §6.3's budget table does not
   (see §7c). Spike B's protocol should log **tick-frame logic cost** as
   the headline number, not the per-render-frame average.
3. A known JK-family quirk corroborates that tick rate is gameplay-load-
   bearing and must *not* be "fixed" upward casually: per-tick effects
   (the classic example is Force lightning damage scaling with `sv_fps`)
   are tuned around the 20 Hz step
   (https://my.asutech.io/index.php?rp=/knowledgebase/15/Server-FPS-sv_fps.html).
   The port must keep `sv_fps` at its retail default; the plan never
   mentions `sv_fps` at all. Add it to the feel-parity checklist (§4.6).

**Gate verdict overall: CONFIRMED.** Locked 30 with 60 measured-not-gated
is the right bar — arguably *more* right than the plan knows, because the
20 Hz fixed-step logic means 60 was never buying gameplay fidelity, only
presentation smoothness.

---

## 2. The ≤10% DEGRADES / ≤2% DIES shader bands (§2.2)

**Verdict: WEAKENED — the bands are plausible but currently unfounded, and
the census as designed misses the single most expensive known effect in
the game, which is not a shader script at all.**

What I could test from source (the retail `.shader` files live in the
user's `.pk3`s — game data, out of scope for download; the true
distribution test is Spike A's own census, work item 2.2.2, run against
Nate's copies — **the percentages themselves are UNTESTED until then**):

- **Stage counts:** rd-vanilla caps shaders at `MAX_SHADER_STAGES 8`
  (`code/rd-vanilla/tr_local.h:172`) and *already* collapses/folds stages
  for limited hardware (`tr_shader.cpp` collapse pass, ~lines 2507–2646)
  and multipasses via `RB_IterateStagesGeneric`
  (`code/rd-vanilla/tr_shade.cpp:1801`). A citro3d backend inherits the
  same escape hatch: stages that don't fit one TEV pass can be drawn as a
  second pass. That makes **DIES ≤2% plausible** — but it converts
  "dies" into "costs fill-rate," i.e. the risk migrates from the census
  buckets into the frame-time budget, where §2.2's PASS band doesn't
  price it. The band should carry a companion metric: *multipass
  surfaces per frame / extra fill per frame* on each route.
- **`deformVertexes` do not die on PICA.** They are computed on the CPU in
  the stock renderer (`RB_CalcDeformVertexes`,
  `code/rd-vanilla/tr_shade_calc.cpp:125`; `RB_DeformTessGeometry` in
  `tr_shade.cpp`) — wave/bulge/autosprite survive translation for free
  (at CPU cost Spike B doesn't currently instrument; renderer front-end
  cost, belongs in Spike A's split).
- **The effect that actually breaks the band's framing: dynamic glow.**
  JKA's `r_dynamicglow` is a framebuffer post-process, not a `.shader`
  stage — it will never appear in the shader census, yet period evidence
  says it "slows down both ATi and Nvidia cards tremendously" and turning
  it off makes FPS "jump up nearly double"
  (https://forums.tomshardware.com/threads/can-anyone-help-me.869721/).
  On PICA200 (no cheap framebuffer readback/blur path), glow is the most
  likely *de-facto* DIES in the game and it is a signature look (saber
  glow's big brother). The plan's "signature effect in DIES" tripwire
  names saber blade/glow and Force lightning but not dynamic glow.
  Correction: add dynamic glow to §2.2 as a named, separately-judged item
  with its own approximation design, outside the census percentages.

Net: keep the bands as *aspirational tripwires*, but they are currently
numbers without a distribution behind them. The honest pre-census
statement is: engine structure (8-stage cap, existing collapse/multipass,
CPU-side deforms) makes ≤2% DIES *achievable by construction* if
multipass is allowed — at a fill cost nobody has budgeted.

---

## 3. Spike B's worst case (§2.3): is a 6+ NPC saber fight the CPU worst case?

**Verdict: WEAKENED — it is very likely the Ghoul2 worst case, but it is
not demonstrated to be the whole-frame worst case, and the plan's
candidate framing is saber-only.**

- §2.3.1's survey candidates are all saber fights ("a 6+ NPC saber fight…
  JK2 Artus/Kejim battles as alternates"). The survey *method* (measure on
  PC, pick the measured worst) is sound, but if the candidate list is
  pre-filtered to saber fights, the survey can only ever crown a saber
  fight. The plan itself half-admits this in R2/§4.2.
- Counter-candidates with structural evidence in the source tree:
  - **Vehicle sections.** The vehicle stack is some of the largest game
    code in the tree — `code/game/g_vehicles.cpp` (~95 KB),
    `FighterNPC.cpp` (~55 KB), `SpeederNPC.cpp` (~35 KB),
    `bg_vehicleLoad.cpp` (~66 KB) — with its own physics/AI per frame,
    at swoop/AT-ST speeds that also maximise BSP traversal and streaming
    per second. Nothing in Spike B's instrumentation split names vehicle
    physics.
  - **Weather levels (Vjun-class).** JKA SP's enhanced renderer + weather
    particle systems stress GPU fill and effects CPU, not Ghoul2 traces;
    the plan names weather as a GPU worst case in §4.2 but Spike B's
    "worst case" language doesn't exclude it from the CPU crown — rain +
    a scripted fight is a *combined* worst case no single spike owns.
  - **The Korriban finale (kor2-class).** Scripted waves of Reborn plus
    the finale duel plausibly exceed "6+ NPCs" in concurrent live
    entities + concurrent ICARUS sequences; §4.2 already schedules it as
    a regression re-run, which is an admission the spike encounter may
    not be the max.
  - **Mass non-saber fights** (e.g. JK2's late Yavin courtyard — Jedi +
    Reborn + troopers mixed) combine blaster projectile/trace load with
    Ghoul2 load; per-poly saber traces are not obviously the dominant
    term when dozens of NPCs are pathing and shooting.
- What survives: for the *Ghoul2 bone-transform + per-poly hit-trace*
  line specifically, a dense saber fight is the right stressor — that is
  the component with no precedent on this hardware, and §2.3.2's
  component split means a wrong *encounter* choice degrades the total,
  not the component readings.

Correction: rename Spike B's claim from "the measured worst case" to
"the Ghoul2 worst case," and add two survey candidates to §2.3.1 before
the survey runs: the swoop sequence (vehicle physics) and the Korriban
finale (entity/script peak). The survey then earns the crown instead of
assuming it.

---

## 4. The 170 MB memory table (§6.2) and Spike C's ≤150 MB PASS line (§2.1)

**Verdict: WEAKENED overall; one line is BROKEN as a mechanism.**

### 4a. BROKEN: there is no hunk. The "Hunk 48 MB" line describes a knob that does not exist in this engine.

Q3's fixed hunk arena does not survive into OpenJK SP. In source:

- `code/qcommon/z_memman_pc.cpp:49` — "It is a wrapper around **malloc**
  with a tag id and a magic number"; allocations are individual
  `malloc()`s (line 281) tracked in a tagged block list, with an
  out-of-memory recovery path that dumps cached sounds/images and retries
  (lines ~285–312).
- `code/qcommon/common.cpp:690` `Com_InitHunkMemory()` is a vestige — it
  calls `Hunk_Clear()`, which is just `Z_TagFree(TAG_HUNKALLOC)`.
  `Hunk_Alloc` itself is an inline forwarder to `Z_Malloc`
  (`code/qcommon/qcommon.h:~698`).
- There is **no `com_hunkMegs`** anywhere in the SP tree (grep: zero hits
  in `code/`). The retail-era default of 56 MB that JK guides cite
  (https://jkhub.org/profile/105-pra-viilon/content/?type=cms_records_comment5&change_section=1)
  applies to the *original executables / MP lineage*, not to this SP
  engine.

Consequences, both directions:

- *Good news the plan didn't claim:* no fixed arena means no arena waste
  and no hunk-overflow cliff; memory use is simply total live heap, and
  the engine **already ships per-tag accounting** (`zone_stats` /
  `zone_details` commands, `z_memman_pc.cpp`) — Spike C's instrumentation
  work item (2.1.2) should read tags, which is *less* work than building
  per-system reporting from scratch.
- *Bad news:* §6.2's table implies ceilings that can be *set*. They
  can't — they can only be *observed and then enforced by policy*
  (texture policy, cache caps). And a malloc-based zone makes R4
  (fragmentation over long sessions) *more* real, not less: thousands of
  variably-sized tagged blocks over hours of play is exactly the profile
  that fragments a heap with no compaction. R4's likelihood should rise.

### 4b. Line-by-line sanity

- **Hunk 48 MB / Zone 16 MB:** as *observations* these are also
  suspiciously low against the one on-hardware data point in the family:
  ioQuake3DS's `Sys_CalcMemSizes()` (`code/ctr/ctr_main.c`, this stream's
  clone) allocates, on New 3DS, **hunk 52 MB + zone 26 MB + sound 6 MB =
  84 MB for Q3A** — smaller maps, no Ghoul2 residency, no SP scripts.
  The plan budgets *less* hunk (48) and *less* zone (16) for a heavier
  game. Q3A's numbers are allocations, not measured peaks, so this
  doesn't falsify the plan's lines — but the burden of proof sits on
  Spike C, and the table should not be quoted as if it were derived.
- **Textures resident 40 MB (system RAM):** partially a double-count.
  rd-vanilla frees the CPU-side image after decode/upload
  (`R_Free(pic)` paths in `code/rd-vanilla/tr_image.cpp`, e.g. lines
  1096/1150/1266), so steady-state texture cost is *not* 40 MB of FCRAM —
  it is VRAM + upload transients. Which exposes the real constraint the
  plan defers in a parenthesis: **PICA has 6 MB of VRAM.** citro3d can
  texture from FCRAM at a bandwidth cost, so this is a policy/perf
  question, not a wall — but "Framebuffer/VRAM is budgeted in the
  renderer, not against this table" (§6.2 note) hides the tightest
  texture number in the whole project inside an unbudgeted elsewhere.
  Spike C should report texture *working set per level* alongside RAM.
- **Sound cache 24 MB:** unfounded but harmless-direction. SP sound is
  Raven's own software-mixer lineage (`code/client/snd_dma.cpp`,
  `snd_mem.cpp`, `snd_music.cpp`; OpenAL present but optional —
  `s_UseOpenAL = 0` default, `snd_dma.cpp:238`), with no fixed
  sound-megs pool found in the SP tree. ioQuake3DS runs Q3A in 6 MB.
  24 MB is a guess; Spike C/Phase 1 measurement will replace it.
- **Subtotal 170 MB vs the 176 MB profile:** leaves 6 MB for everything
  the table doesn't itemise (thread stacks, the render-command buffers a
  threaded renderer needs, libc heap overhead, the OS-side cost of the
  profile itself). Thin, and §6.2's own note concedes the table will be
  rewritten from Spike C's log — which is the right posture.

### 4c. The ≤150 MB PASS line itself

**CONFIRMED as a measurement target.** Whatever the line items' flaws,
"both largest levels resident at full policy with total peak ≤150 MB" is
a clean, falsifiable gate, and the malloc-zone architecture (4a) makes
*total peak heap* the correct single number to gate on. Keep the line;
fix the table's framing from "ceilings" to "observed-tag budgets."

---

## 5. "JK2 at roughly a third of JKA" (§5 / §6.7)

**Verdict: WEAKENED — the discount is real for the platform layer and
leaks in at least four places; on the plan's own t-shirt sizes it prices
closer to a half.**

Where it leaks, with evidence:

1. **JK2 is not a mode flag on the JKA game code — it is a second game
   tree.** The cloned OpenJK contains `codeJK2/` (~6.1 MB) with its own
   `game/` (129 files vs JKA's 151 in `code/game/`), its own `cgame/`,
   and its own `icarus/`. The shared engine switches via `JK2_MODE`
   (`code/CMakeLists.txt:451`), but the entire JK2 game module + its
   ICARUS generation must be brought up, and §5.2.4's feel re-validation
   is against *different code*, not re-tuned constants of proven code.
   §5.1's table says "Saber feel checklist + duel rig: proven as a
   method" — true — but understates that everything the method *tests*
   is unproven code.
2. **The "shipping-proven renderer" runs different code paths in JK2
   mode.** `JK2_MODE` appears **376 times** across the tree (this
   stream's count), including in the renderer itself: `G2_misc.cpp` 18
   sites, `tr_ghoul2.cpp` 15, `tr_shade.cpp` 13, `tr_init.cpp` 6,
   `tr_shader.cpp` 3, and `rd-common/tr_font.cpp` 34. Every JK2_MODE
   branch in the TEV translator's input stream is a path Spike A never
   exercised. The translator is inherited; its *validation* is not.
3. **JK2's shader/texture set is unmeasured.** Spike A's census covers
   Kejim Post + one JKA level. JK2's dialect differences (its own
   `.shader` files, its own effects) get no census until Phase 3, yet
   §5.1 asserts JK2's set is "the older, smaller dialect of the same
   system" — plausible, unevidenced, and exactly the kind of claim Spike
   A exists to replace with counts. (JK2 also *is* Kejim's home game —
   the one JK2-flavoured data point in Phase 0 arrives via a JKA-mode
   build, which under JK2_MODE branches is not the same renderer input.)
4. **The ⚠ catalogue's unknown mass is priced by hope.** §5.2.2 carries
   an "allowance L" for hardening whose true size is, by the plan's own
   §5.2.1, unknown until the catalogue is written. A third-of-the-price
   claim that contains an explicitly unpriced L is not a price.
5. **Internal arithmetic.** Phase 1 (XL) + Phase 2 (XL) vs Phase 3
   (L–XL): even taking Phase 3 at L, that is roughly a third of
   *Phases 1+2 combined only if Phase 3 lands at the bottom of its
   range and the catalogue is kind*. At XL it is a half. §6.7's
   "roughly a third" should read "a third to a half, decided by the
   §5.2.1 catalogue."

What genuinely carries over (the discount's honest core): citro3d
backend structure, NDSP backend, controls, texture policy machinery,
packaging/CI, logging/fixtures infrastructure. Those are the expensive
*platform* artefacts and they do transfer wholesale.

---

## 6. Academy-first ordering (§1 / §6)

**Verdict: CONFIRMED — but the steelman for JK2-first is stronger than
the audit allowed, and one of its legs deserves to be on the record.**

Steelman for JK2-first, best form:

- **Smaller game.** JK2's install is 800 MB vs JKA's 1.3 GB (audit §2,
  period specs), designed for 64 MB systems vs JKA's 128 MB — its levels
  should sit further inside the 176 MB profile, de-risking Spike C's
  class of failure for the *first* game shipped.
- **The ⚠ may be mostly cosmetic on current OpenJK.** A full-campaign
  Linux playthrough of JK2 on OpenJK (Luxtorpeda) reports the campaign
  playable end-to-end with issues that are graphical/UX (dark textures,
  transparency artefacts, checkpoint-load bars, choppy mouse), not
  mission-blockers
  (https://www.christopherstanton.net/articles/linux/compatibility/jedi_outcast.php).
  If the ⚠ is that shallow, JK2-first retires the project's biggest
  *unknown* first, while energy is highest.
- **It is Nate's reference game** (Xbox JK2 is the feel benchmark the
  whole plan cites), and its linear campaign is a simpler test ladder
  than JKA's tier system.

Why Academy-first still wins:

- The ⚠-is-cosmetic evidence is *one PC playthrough*. On a new platform,
  "cosmetic on PC" bugs and "engine immaturity" are indistinguishable
  until the engine is proven — which is the plan's §1.4 argument, and it
  survives.
- `codeJK2/` being a *separate, less-touched* game tree (§5, leak 1)
  cuts against JK2-first: the less-maintained game code would be
  debugged simultaneously with an unproven renderer, audio backend, and
  platform layer. JKA-first sequences the unknowns one at a time.
- JKA's mission ladder as test harness is a real structural advantage
  the steelman can't match.

Sub-item **UNTESTED:** the actual size of the JK2 SP ⚠. OpenJK's tracker
carries ~284 open issues repo-wide (https://opensourcedex.com/tool/openjk,
crawl 1 day ago), but no JK2-SP-labelled census was obtainable in this
stream; §5.2.1's catalogue remains the only honest way to price it, and
the plan is right to schedule it before Phase 3 work — it should
arguably be pulled *into Phase 0* as a paper exercise, since it costs no
hardware time and it is the single largest unpriced number in the plan.

---

## 7. Smaller assumptions, one verdict each

### 7a. Threaded renderer assumption (§1.2 / §6.3)

**CONFIRMED as precedent, with a build-cost caveat.** ioQuake3DS's SMP
work is real and in the cloned tree: `GLimp_SpawnRenderThread` creates
the render thread on **core 2** (New 3DS) and the GL1 backend was
restructured around double-buffered `backEndData[SMP_FRAMES]`
(commit `defc4526`, "Reimplement SMP support";
https://github.com/masterfeizz/ioQuake3DS/commit/defc452602f90075649a1440ac2411ca2b174403).
Caveat: that split is Q3's front-end/back-end architecture re-implemented
for ioquake3's renderer; rd-vanilla is a *different* renderer codebase
(Raven's), so the precedent proves the *pattern* fits the hardware, not
that the split exists to borrow. §6.3's "Renderer CPU ≤6 ms" silently
assumes the split is already paid for; it is Phase 1 work (3.1.1 does
carry it — the budget table just shouldn't pre-spend it).

### 7b. The 800px → stereo inference (§1.2.3 / §4.4)

**WEAKENED.** ioQuake3DS's 800px mode is a **mono** wide framebuffer —
one 800×240 image for the 2D display mode. Stereo is a different thing:
two distinct eye renders composited into the interleaved framebuffer
with the parallax barrier active. Wide mode proves the 800-wide
framebuffer plumbing and its bandwidth; it proves *nothing* about
dual-view rendering cost, per-eye culling, or convergence behaviour —
the actual risks in §4.4. Two further dents: in the cloned ioQuake3DS
tree the CTR GL layer explicitly sets `glConfig.stereoEnabled = qfalse`
(`code/ctr/ctr_glimp.c:97`), and the 800px implementation itself lives in
the external picaGL library, **not in the repo the plan lists as the
study artefact** — so even the mono-wide precedent must be studied
partly outside the cited source. §4.4's decision-point structure is
good; its §1.2 justification should be downgraded from "precedes" to
"proves the framebuffer width only."

### 7c. The frame-time budget table (§6.3)

**WEAKENED — the arithmetic is honest, the model isn't.** The lines sum
correctly: 8 + 6 + 14 + 1.5 + 2 = 31.5 ms ≤ 33.3 ms. But per §1c, the
logic line is not a per-frame cost: on non-tick frames logic is ~0 ms
and on tick frames it is a *whole 20 Hz RunFrame*. The table therefore
describes an average frame that never occurs. The frame that breaks the
lock is: **full RunFrame + renderer CPU + GPU + housekeeping, same
frame.** Restated that way, the plan's own numbers give tick-frame
headroom of 33.3 − (RunFrame + 6 + 14 + 2) — i.e. RunFrame must be
≤ ~11 ms on tick frames, which is close to Spike B's worst-frame PASS
line (≤12 ms) but is *not the same number*, and Spike B's average-based
PASS line (≤8 ms) does not imply it. Fix: §6.3 should be published in
two columns (tick frame / non-tick frame), and Spike B's PASS should
gate on the tick-frame total. Also flagged: GPU ≤14 ms mono has no
supporting measurement anywhere in the precedent literature (ioQuake3DS
publishes no frame splits) — it is a placeholder wearing a budget's
clothes until Spike A reports.

### 7d. Music decode on "the second core, off-peak" (§3.4 / R9)

**WEAKENED — close to BROKEN as phrased.** The New 3DS core map leaves
an application with effectively **one** spare full core:

- Core 1 is the syscore — "You are not able to use the system core
  (core1) by default"; an app can buy a *percentage* of it via
  `APT:SetApplicationCpuTimeLimit` (3dbrew, Multi-threading).
- Core 3 is kernel-restricted: for `processorid==3`, a non-BASE process
  gets error `0xD9001BEA` (3dbrew, Multi-threading —
  https://docs.mikage.app/Multi-threading/).
- Core 2 is the one free core — and §7a shows it is already spoken for:
  ioQuake3DS puts its **render thread** there, and this plan's threaded
  renderer (§3.1.1) will too.

So "2 MP3 decode streams on the second core alongside the render thread's
off-peak time" means: during combat music transitions — precisely when
the render backend is busiest — decode shares the render core. There is
no off-peak; there is a priority queue on one core. R9's likelihood
(Medium) is right but its impact framing ("low") leans on the off-peak
fiction. Corrections available: (i) state the contention honestly and
budget decode ms *inside* the core-2 budget; (ii) pre-decode/ring-buffer
aggressively during loads; (iii) note JKA's music is Raven's own dynamic
system (`code/client/snd_music.cpp`) whose state machine the plan
already vows not to touch — the decode *scheduling* is the only free
variable. Also a small factual correction to §3.4's preamble: SP audio
is not "SDL2/OpenAL" by default — OpenJK SP defaults to its own software
mixer (`s_UseOpenAL = 0`, `code/client/snd_dma.cpp:238`); the NDSP
backend replaces the *DMA output layer* of a software mixer, which is a
smaller and better-understood job than replacing OpenAL. That cuts in
the plan's favour and should be claimed.

### 7e. ≤30 s loads (§2.1 PASS band)

**UNTESTED.** No load-time measurement for JKA-scale BSPs from SD-class
storage on ARM11 exists in anything this stream found; the audit's
"SD is faster than era HDD/CD" argument is directionally right and
whole-level (non-streaming) loads bound the problem, but 30 s is a
number without a source. The test already exists — it's Spike C work
item 2.1.4 — so the band can stand as a *target*; it should not be
described as an expectation until 2.1.4 reports. Note the interaction
nobody priced: runtime texture downscale-at-upload (§2.1.3) pays its
cost *inside* load time, so the ≤30 s band and the full-res/half-res
policy decision are the same measurement, not two.

### 7f. Save-fixture test ladder practicality (§3.1.5 / §6.4)

**WEAKENED (one ambiguity that must be resolved in writing).** The plan
never says *where* fixtures are generated. It matters: OpenJK's save
system is a custom C++ serializer (`code/qcommon/ojk_saved_game.cpp` +
field-archiver headers), and JK2 saves are produced by a *different game
tree* (`codeJK2/`) than JKA saves. If fixtures are generated on PC
(x86-64) and expected to load on the ARM32 build, portability of the
format across word size/endianness is **UNTESTED** — nothing in this
stream verified the archivers are width-clean, and a fixture that
silently mis-loads is worse than none (it looks like an engine bug).
If fixtures are generated on-device per build, the ladder is sound but
each game's ladder costs a full campaign playthrough on hardware to
create — a Phase 1/3 cost line that appears nowhere in §6.7. Fix: state
"g fixtures are generated on-device, per game, per save-format version"
and price it, or verify the serializer's portability in Phase 0 (a
PC-save → ARM-load round-trip is a cheap null-renderer-era test, since
Spike C's build already loads real data).

### 7g. RoQ "a handful of marginal clips" (§6.1)

**CONFIRMED — and now quantified for JKA.** JKA's video archive is
tiny: retail `assets2.pk3` is **~1 MB total** (Virtastic's JKA data
docs: assets0 562 MB, assets1 653 MB, **assets2 1 MB**, assets3 9 MB —
https://www.virtastic.app/jka/docs/game-data/ ; corroborated by a Mac
retail file listing showing `assets2.pk3` at 1.1 MB). One megabyte
cannot contain meaningful RoQ runtime at any plausible bitrate — JKA's
RoQ really is logos/stingers, and both games' story cinematics are
in-engine (JKHub filesystem wiki: `video/` "contains .roq cutscenes"
as a directory role, https://www.jkhub.org/wiki/index.php?title=Filesystem).
JK2 has at least a startup logo movie (a full OpenJK JK2 playthrough
notes "the startup movie with the LucasArts logo,"
https://www.christopherstanton.net/articles/linux/compatibility/jedi_outcast.php)
— still marginal. The §6.1 inventory task remains worth its S size
(it also catches localised-version surprises), but R7 can drop to the
bottom of the register: the worst case is now bounded by archive size,
not by imagination.

### 7h. Phase sizes (§6.7) vs comparable real ports' histories

**WEAKENED — Phase 0's L–XL total is the most exposed number in the
plan.** The precedent the plan leans on hardest took far longer than
the plan's shape implies: ioQuake3DS v1.1.0 shipped **September 2019**
(GameBrew), and the two features §1.2 borrows most — threaded rendering
and 800px mode — arrived only in **v1.2.0, October 30, 2022**, roughly
three years of iteration later, for *plain Q3A* (no Ghoul2, no ICARUS,
no SP campaign) by an experienced 3DS porter
(https://www.gamebrew.org/wiki/IoQuake3DS ;
https://github.com/masterfeizz/ioQuake3DS/releases).
Counterweight, honestly stated: Nate's programme works AI-paired at a
pace hobbyist history doesn't predict, and his Pokémon ports shipped
numbered builds at a cadence no precedent here matches. But §6.7 sizes
Spike A alone at L+L+M+S (backend + translator + harness + screenshots)
inside a Phase 0 totalling L–XL, for a renderer retarget whose closest
precedent consumed years of calendar time. The likeliest failure mode
is not technical — it's Phase 0 quietly becoming Phase 0+1. Recommend:
re-price Spike A as XL on its own, or split its PASS gate so the
backend (flythrough) and the translator (census) can pass/fail
independently and Phase 1 can start on a passed backend with the census
still open.

---

## Summary of corrections the plan should absorb

1. **§2.0:** Xbox "~30" → "variable, below PC, stutters when mobbed"
   (the locked-30 argument gets stronger, the citation gets honest).
   Add `sv_fps` = retail 20 Hz fixed-step to the feel-parity list; it
   also *defends* the 30 gate (logic is render-rate-independent).
2. **§2.2 / §2.3:** gate Spike B on **tick-frame** logic cost, not
   per-frame average; add dynamic glow as a named out-of-census item;
   add a multipass-fill metric beside the shader buckets; add swoop +
   Korriban-finale candidates to the worst-case survey.
3. **§6.2:** delete the hunk fiction — the SP engine is a malloc/tag
   zone (`zone_stats` is Spike C's instrumentation, free); reframe
   ceilings as observed-tag budgets; surface the 6 MB VRAM constraint
   in the table instead of a parenthesis; raise R4 (fragmentation).
4. **§3.4 / R9:** there is one spare core, and the render thread owns
   it. Budget MP3 decode inside core 2's budget or pre-decode; drop
   "off-peak." (Also claim the good news: SP audio is a software mixer
   by default, so the NDSP job is smaller than "replace OpenAL" says.)
5. **§5 / §6.7:** "roughly a third" → "a third to a half, decided by
   the §5.2.1 catalogue"; name `codeJK2/` (a second game tree) and the
   376 `JK2_MODE` sites (60+ in renderer/font paths) as the discount's
   leaks; consider pulling the catalogue forward into Phase 0 as a
   paper exercise.
6. **§1.2 / §4.4:** 800px wide mode proves the 800-wide framebuffer
   only — not stereo; and it lives in picaGL, outside the cited repo.
7. **§3.1.5 / §6.4:** state where save fixtures are generated;
   on-device generation is a real, unpriced cost; PC→ARM save
   portability is UNTESTED.
8. **§6.7:** re-price Spike A (XL, or split its gate). Precedent
   history (ioQuake3DS 2019→2022 for the borrowed features) says the
   renderer is the schedule, whatever the t-shirts say.

## What survives intact

The locked-30 gate; Academy-first; Spike C's ≤150 MB PASS line as a
measurement; the RoQ expectation (now archive-size-bounded); the
threaded-renderer *pattern*; the one-repo/one-engine shape; and the
Phase 0 spike structure itself — every correction above is absorbable
inside the plan's own instruments (the census, the survey, the
catalogue, the exit report), which is the strongest thing a stress-test
can say about a plan: its own machinery, honestly re-aimed, catches
most of what this stream found.
