# Jedi Knight II: Jedi Outcast & Jedi Knight: Jedi Academy — New 3DS Port Audit

**Date:** Dec 3, 2026 · **Commissioned by:** Nate (ranked joint-#1 on his future-port list, "i love those the most")
**Standard:** primary sources only (repos, READMEs, licences, commit metadata). VERIFIED = seen at the source. CLAIMED = a project's own statement, not independently confirmed. UNVERIFIED = flagged in §7.
**Target:** New 3DS only — quad ARM11 (ARMv6K, 32-bit, VFP, no NEON) @ 804 MHz, 256 MB FCRAM (124 MB default app / 176 MB max), PICA200 @ 268 MHz (fixed-function, GLES 1.1-class via citro3d, 6 MB VRAM, ~6.4 GB/s shared bandwidth), 400×240 stereo screen. BYO data model, all-GitHub distribution, hardware-verdict testing.

---

## Verdict up front

**The lowest foundation risk of any candidate audited so far — including Serious Sam.** Both games have a complete, official, GPLv2 source release that survived its own takedown, 13 years of continuous community maintenance in OpenJK, shipping ARM ports (Android, including an ARMv7 + GLES build line), and — the decisive fact — **a sibling port of the same engine family (ioQuake3DS) already runs Quake III on Nate's exact target hardware**, with threaded rendering and working online multiplayer. The risks here are ordinary porting risks (renderer translation, RAM budget, Ghoul2 CPU cost), not existential ones. No "does the source exist" question, no "is the claim real" question. After the MC3 decomp collapse, that distinction is the whole ballgame.

**If only one goes first: Jedi Academy** — it is OpenJK's stable flagship (SP *and* MP), its saber combat is the mature version, and its mission structure makes a natural test ladder. Jedi Outcast follows on the proven engine; its campaign is the better story, but OpenJK itself labels JK2 SP "works, needs attention," and JK2 MP is not in OpenJK at all.

---

## 1. Source state

### 1.1 The 2013 release — VERIFIED

- On **April 3, 2013**, the day Disney closed LucasArts, Raven Software released the full source for both games on SourceForge under **GNU GPL-2.0-only**. (Wikipedia, both game articles, "Source-code release" sections.)
- **A few days later the code disappeared.** SourceForge told Kotaku that **Raven itself requested the removal**; Kotaku speculated the cause was licensed code that wasn't meant to ship — Bink Video (RAD Game Tools) was the named suspect. This is the one real legal wrinkle in the foundation, and it has a known shape: the code that survived is the code *with the proprietary parts excised* (see OpenJK below). Nobody has re-litigated it in 13 years of public GitHub hosting since.
- Raw mirrors of the original SourceForge drops survive on GitHub as source-only repos ("Jedi Outcast" mirror, ~327 stars, last pushed 2013-04-04; "Jedi Academy" mirror, ~768 stars). These are frozen 2013 snapshots — reference material, not a build base.
- **What the release includes** (VERIFIED via the OpenJK tree, which is that release, maintained): full engine + full game code for both games, SP and MP; the **Ghoul2** skeletal model/animation system (`.glm`/`.gla`, renderer-side `tr_ghoul2`); the **ICARUS** SP scripting system (two interpreter generations, v1.33 and v1.40, sit side by side in the tree); both renderers' ancestors; and the SDK **tools** (BehavEd/IBIze script compiler, carcass Ghoul2 model compiler, RoQ video compiler) — today maintained separately as **OpenJK-Tools**.
- **What it does NOT include** (VERIFIED by omission + porting credits): any game data/assets (code only — the whole ecosystem is BYO); the **Xbox/GameCube console code** — those ports were by **Vicarious Visions**, a different studio, and their work was never released; the Mac code (Westlake Interactive/Aspyr); and the excised proprietary middleware (Bink et al.).

### 1.2 OpenJK — the build base — VERIFIED

`JACoders/OpenJK`, checked at the repo on Dec 3, 2026:

- Created **2013-04-04** (forked from the release *before* the takedown, "with the problematic code parts already excised" — that excision is why this tree is the legally clean one to build on).
- **4,678 commits, 2,351 stars, 756 forks, GPL-2.0, not archived.** README's stated aims include "Support more hardware (x86_64, **Arm**, Apple Silicon)."
- Support matrix, from the README itself:

  | Game | Single Player | Multi Player |
  |---|---|---|
  | Jedi Academy | ✅ Stable | ✅ Stable |
  | Jedi Outcast | ⚠ Works, needs attention | ❌ Not supported — use JK2MV |

- Build structure (VERIFIED via repo layout + Batocera's source-cited profile): one tree, three engines — `openjk_sp` (JKA SP, from `code/`), `openjk` (JKA MP, from `codemp/`), `openjo_sp` (JK2 SP, same `code/` with JK2 mode). CMake toggles (`BuildSPEngine`, `BuildMPEngine`, `BuildMPDed`, renderer toggles) make SP-only and per-game builds supported configurations, not hacks.
- Maintenance is real but mature-paced: unbaked.games' repo-by-repo check of **2026-11-23** records OpenJK as pushed **Sep 29** (2026), and downstream projects (JKXR, DevoJK) were visibly active in Nov–Dec 2026. My own GitHub API check during this audit was rate-limited, so the exact last-push timestamp is UNVERIFIED (§7) — "actively maintained" is corroborated, the precise date is not.

### 1.3 The other community lines

- **JK2MV** (`mvdevs/jk2mv`, GPLv2) — JK2 **multiplayer only**: one client/server covering game versions 1.02/1.03/1.04, most mods, HTTP fast-download. This is where JK2 MP lives. Caveat: its latest *release* is **1.4.1, dated 2018-02-15**; aggregator claims of 2026 code updates are CLAIMED, not verified at the repo. Relevant only if JK2 MP is ever scoped.
- **EternalJK** (`eternalcodes/EternalJK`, now also `taysta/EternalJK`) — OpenJK-based **JKA MP client**, releases through 1.5.7, the de facto modern MP client; a fork line (JKSunny's) adds a Vulkan renderer. PC-focused; useful as a reference for MP client behaviour, not as a port base.
- **Speed-Academy / Speed-Outcast** (kugelrund) — small SP-focused source ports; evidence the SP codebases are tractable standalone, not a base.
- **JKXR** (Team-Beef-Studios) — OpenJK forked to **Android/OpenXR (arm64)**, shipping, supports both games, BYO data ("this is just an engine port; the apk does not contain any of the game assets"). Proves OpenJK compiles and runs on ARM64 mobile GPUs — hardware far stronger than ARM11, so it proves *code portability*, not 3DS performance.

### 1.4 ARM ports — VERIFIED, and better than expected

- **Android OpenJK builds exist and are rated "Verified Playable"** (droidports.com): "OpenJK Android / JK2 Touch," BYO PC files, Snapdragon 665+ recommended, **touch + gyro** controls. The porter's source is public (`emileb/OpenGames`, OpenJK under its JNI tree).
- **idTech4A++ (glKarin)** ships **OpenJK 1.0.1.1 for both games on Android for arm64 *and* armeabi-v7a**, in a GLES engine collection — i.e., **an ARMv7 + GLES build line of this exact codebase exists**. ARMv7 is one ISA generation above the ARM11's ARMv6K; this doesn't make the 3DS port free, but the "has this code ever run on small ARM with a GLES-class renderer" question is answered *yes*.
- A PS Vita candidate-ports tracker entry for JKA likewise records the Android port as "Has ARMv7 Build: Yes. GLES version: 1" — consistent with a GLES1-class renderer path existing in the Android fork ecosystem. (Upstream OpenJK master's renderer set is rd-vanilla + rd-rend2; whether a GLES renderer was ever *merged upstream* is UNVERIFIED — the GLES work lives in forks.)

### 1.5 Any 3DS attempt? — none found

Searched GitHub (topics/repos), the GameBrew 3DS homebrew lists, GBAtemp, and general web for Jedi Outcast / Jedi Academy / OpenJK on 3DS: **nothing exists publicly.** The Jedi Knight games are unclaimed territory on this hardware. (A private project can never be ruled out — searches performed are stated here so the gap is honest.)

### 1.6 The ioquake3 relationship, and the strongest evidence in this audit

OpenJK is **not** a fork of ioquake3 — it's Raven's own Q3-derived tree, maintained in parallel; the projects share DNA and some fixes (JK2MV's credits list ioq3 for its SDL port and x64 QVM work; OpenJK took the same SDL2 platform path). The relationship that matters for Nate is empirical:

- **masterfeizz/ioQuake3DS** (VERIFIED at GitHub API: GPL-2.0, last pushed 2022-10-30) is a port of **ioQuake3 — this engine family — to the Nintendo 3DS.** v1.2.0 changelog: **multi-threaded rendering (New 3DS only), 800px wide mode, working networking/online multiplayer**, BYO data (game .pk3s copied to SD, CIA installed). GameBrew: "Recommended for New 3DS only."
- The same porter shipped Quake 1 (ctrQuake) and Quake 2 (Quake2CTR) on 3DS.
- **What this proves:** id Tech 3's renderer architecture, BSP/shader-script pipeline, QVM system, and netcode have all already been made to run — playably, with online MP — on the ARM11/PICA200, inside the 3DS's memory model, by one homebrew developer. **What it does not prove:** JK's additions over Q3A — Ghoul2 skeletal animation, ICARUS scripting, NPC AI, much larger SP maps — fit the same envelope. Those are §3 and §5.

---

## 2. Data / BYO model

- **VERIFIED:** The entire OpenJK ecosystem is code-only BYO. OpenJK's README: install into an existing Jedi Academy `GameData/` folder. JKXR: "the apk does not contain any of the game assets… you must purchase it yourself." A 3DS build slots straight into Nate's patch-builder pattern: user supplies their Steam/GOG copy's `base/` folder.
- **What a build needs:** `GameData/base/assets*.pk3` (zip-format archives — the engine's virtual filesystem reads them natively; no conversion required) plus configs. Per-file roles (VERIFIED via source-cited RetroBIOS profile): JKA `assets0.pk3` is mandatory (carries `default.cfg`/`mpdefault.cfg`; the engines `ERR_FATAL` without it), `assets1.pk3` is audio, `assets2.pk3` is video/cinematics. JK2's `assets0.pk3` is likewise the mandatory retail archive.
- **Sizes (VERIFIED from period system requirements / Steam):**
  - **JK2:** 800 MB hard-drive install. Minimum spec: Pentium II 350 MHz, **64 MB RAM**, 16 MB OpenGL card.
  - **JKA:** 1.3 GB hard-drive install. Minimum spec: Pentium III 450 MHz, **128 MB RAM**, 32 MB OpenGL 1.4 card.
  Both are trivial against SD storage and the ~4 GB 3DS title ceiling; both fit the "small CIA + external data folder" pattern with room to spare.
- **Format blockers — none structural:**
  - `.pk3` = zip. Native.
  - **Ghoul2 `.glm`/`.gla`** — loaders ship in the source; no conversion needed or wanted.
  - **RoQ video** — id Tech 3's cinematic codec, decoder in the engine source, designed for 1999 CPUs (software decode on ARM11 is a non-issue). Both games' cinematics are overwhelmingly **in-engine** (ICARUS-scripted); RoQ usage is marginal (JKA's `assets2.pk3` carries the video that exists). A file-by-file RoQ inventory of the retail .pk3s is UNVERIFIED (§7), worst case is a handful of skippable clips.
  - Textures are JPEG/TGA + text shader scripts — all loader-supported in source. Optional build-time downscale/compression is a *performance lever* (§3 RAM/GPU), not a compatibility requirement.
  - Music/voice: MP3-based dynamic music + WAV/MP3 sfx — decode cost addressed in §3 Audio.

---

## 3. Engine fit, per dimension

| Dimension | Verdict |
|---|---|
| CPU (SP, native modules) | **YES** |
| CPU (worst-case Ghoul2/NPC crowds) | **MARGINAL** |
| GPU / renderer retarget | **MARGINAL** |
| RAM | **MARGINAL** (176 MB mode effectively required) |
| Storage / loading | **YES** |
| Audio | **MARGINAL–YES** |
| Input | **YES** |
| Multiplayer (later) | **PLAUSIBLE, out of first scope** |

**CPU.** The games were built for Pentium II/III-class machines (350–450 MHz minimums, above) — the ARM11 at 804 MHz is clock-competitive, and the engine is effectively single-threaded for game logic, so the quad core helps only via threading the renderer/audio (ioQuake3DS did exactly that). The critical architectural fact: **single-player game logic in both games is native code** (the SP game module uses the GetGameAPI DLL interface — there is no QVM in the SP path), so a 3DS SP build compiles the game logic straight to ARM — **zero emulation tax**. The QVM question only exists in MP, and there the engine offers all three modes (`vm_game` 0 = native DLL, 1 = compiled VM, 2 = interpreted QVM; JK2 MP shipped a `jk2mpgame.qvm`, JKA MP commonly runs its native DLL). A 3DS MP build would compile game/cgame/ui **natively** and simply not ship the QVM path for base content — QVM interpreter/JIT remains only as a fallback for unmodified third-party mods, which is a stretch feature, not a requirement. Bot AI (botlib/AAS) is engine-side native C in all cases. What pushes CPU to MARGINAL at the top end is JK's layer *above* Q3: **Ghoul2 bone transforms and per-poly hit detection run on the CPU** in the vanilla pipeline, plus NPC AI and ICARUS — in a crowded saber fight (JK2's Artus/Kejim battles, JKA's larger set-pieces and Siege), that's the frame cost nobody has measured on ARM11. Hence Spike B (§5).

**GPU.** OpenJK has two relevant renderer families. **rd-rend2** (OpenGL 3.2 core, GLSL, FBOs, HDR) is a **NO** on PICA200 — ignore it entirely; it is also MP-first and was long SP-incomplete. **rd-vanilla** (SP and MP variants) is the original **OpenGL 1.x fixed-function** renderer — architecturally the closest stock renderer to the PICA that exists in any of Nate's candidates. The retarget is still real work, not a recompile: vanilla issues GL state through a QGL shim and leans on multitexture, lightmaps, dynamic lights, and the Q3 **shader-script system** (multi-stage texture blends that must be translated into PICA TEV combiner stages — PICA's 6-stage TEV is a good conceptual match for Q3's typically 1–3-stage shaders, but coverage must be measured, not assumed). Two mitigations are already proven: ioQuake3DS did this exact class of translation for Q3A's renderer on this exact GPU, and the Android forks did it for GLES1-class pipelines for *this* codebase. Resolution helps: 400×240 is ~⅓ the pixels of the 800×600 these games targeted. The watch items are overdraw (saber glows, Force effects, weather in JKA SP's enhanced vanilla renderer) against ~6.4 GB/s shared bandwidth, and stereo doubling everything — plan mono-first, stereo as the reward if headroom shows. Verdict MARGINAL: known-shaped work, precedented twice, with bandwidth as the standing risk.

**RAM.** The tightest number in the audit. JK2 shipped for 64 MB *total system* RAM and JKA for 128 MB; engine hunk/zone footprints are in the tens of MB, and BSPs are single-digit-to-low-tens of MB. But modern OpenJK builds assume modern headroom (uncompressed texture uploads, generous caches), and the New 3DS default app budget is **124 MB**. Treat the **176 MB APPMEMTYPE profile as required**, plus build-time texture discipline (halved textures / PICA-native compressed formats) as a standard lever. Nothing here suggests a hard wall — Jak's working set fit at 32 MB scale, and these games are that generation — but it must be *measured on the largest levels*, not extrapolated. Hence Spike C (§5). Verdict MARGINAL.

**Storage / loading.** YES. Whole-level BSP loads, no streaming, ≤1.3 GB of data, SD random access far faster than the era's CDs/HDDs. Loads should beat the original PC experience — one of the "extra good" checkboxes comes free.

**Audio.** MARGINAL–YES. OpenJK plays through SDL2/OpenAL; the 3DS offers neither — the port writes an NDSP backend (24 hardware voices). Content is MP3 dynamic music (explore/combat crossfades = budget 2 decode streams) + WAV/MP3 effects. MP3 decode on one ARM11 core is well-understood and cheap relative to the frame; the work is the mixer/voice mapping, not feasibility. No blocker, real line item.

**Input.** YES, with design work that has already been done three times by others: Vicarious Visions' Xbox/GameCube schemes proved pad-based saber combat for JK2 specifically (Nate's own reference version); Aspyr's Switch/PS4 releases re-proved it in 2019; the Android ports ship **gyro aim** today. Mapping: sticks → movement/camera (C-Stick is the Xbox right stick's job), gyro as an aim assist for the gunplay sections, touch screen for Force-power/weapon selection — a genuine upgrade path, not a compromise. Saber combat is third-person stick-and-buttons and does not depend on mouse precision.

**Multiplayer.** FLAG, don't solve. Q3 netcode is UDP snapshot/delta; the 3DS has sockets and local wireless; ioQuake3DS shipped *working online MP on this hardware*. So transport is not fantasy. But JK MP (duel culture, Siege, bots) is a second project the size of the first — see §4.

---

## 4. SP vs MP scope

- **SP-only is a supported build shape, not an amputation.** OpenJK's CMake already separates the SP engine (`code/`) from the MP engine (`codemp/`); an SP-only 3DS build drops `codemp/` wholesale — no cgame/ui VMs, no bot routing, no netcode in the binary at all.
- **What SP needs from the source:** the native SP game module, Ghoul2, ICARUS, NPC/vehicle systems (JKA), the save system, rdsp-vanilla renderer. All present and, for JKA, ✅-stable upstream.
- **The one asymmetry to plan around:** OpenJK's JK2 SP is the project's acknowledged rough edge ("works, needs attention") while its JKA is the flagship. JK2-first means paying engine-hardening time *inside* the first project; JKA-first means JK2 arrives later onto an engine already proven on hardware.
- **MP later is additive, not a rewrite:** same data, same renderer, second engine binary — with native-compiled game modules (§3 CPU) and local wireless as the realistic target. Internet play against PC servers is *not* promised by anything here (protocol compat is plausible — ioQuake3DS managed online — but JK's MP ecosystem, master servers and mod expectations make it a research item, not a plan).

---

## 5. The hardest three problems, ranked

### #1 — Renderer retarget: rd-vanilla → citro3d/PICA (shader-script → TEV translation)
The long pole. Every visual goes through it; Q3 shader stages, lightmaps, dynamic lights, Ghoul2 model rendering, and JKA SP's weather effects all have to survive translation to a fixed-function TEV pipeline at ~6.4 GB/s.
- **Cheapest spike (Build 1):** minimal citro3d backend behind OpenJK's renderer interface, SP engine, JK2's first level (Kejim Post) as a scripted camera flythrough, mono 400×240, native-res textures. Log: median/1%-low FPS, frame-time split, count of shader scripts parsed vs. degraded.
- **Kill result:** median <20 FPS on that mid-density level with nothing else running, **or** >~20% of base-game shader scripts degrading to visibly wrong output. Either says the translation tax is structural, not tuning.

### #2 — CPU: Ghoul2 + NPC AI + ICARUS in real fights
The unmeasured cost. Q3A-on-3DS proves the *engine*; nothing proves the *Jedi layer* — skeletal animation, per-poly saber hit detection, and scripted NPCs are exactly the parts Q3A doesn't have.
- **Cheapest spike (Build 2):** renderer deliberately capped/simple, scripted worst-case encounter — a 6+ NPC saber fight (JK2 Artus/Kejim battle or JKA Yavin courtyard) with AI, Ghoul2, and ICARUS live. Log: game-logic ms/frame at the engine's tick, separate from render ms.
- **Kill result:** game logic alone >16 ms/frame in that fight (i.e., logic by itself busts a 30 FPS budget before rendering a pixel). That would mean the Jedi layer, not the engine, is the wall — and no renderer work fixes it.

### #3 — RAM ceiling on the largest levels
124 MB default is plausibly too small for unmodified modern OpenJK behaviour; 176 MB mode plus texture discipline is the plan, but plans aren't measurements.
- **Cheapest spike (Build 3):** load the largest JKA SP level (e.g. the late-game Korriban/Vjun-class maps) under the 176 MB profile with full data, then with halved textures. Log: peak hunk/zone/total, load time from SD, any allocation failures.
- **Kill result:** out-of-memory at 176 MB *even after* texture halving, or load times >60 s. OOM-after-halving would mean the engine's memory behaviour needs surgery, repricing the whole project.

*Order note:* Spike C is the cheapest to run and can go first as a smoke test; Spike A is the schedule risk; Spike B is the truth-teller. All three are one-level, log-producing, ~2-minute hardware tests in Nate's house style.

---

## 6. JK2 vs JKA — and vs the rest of the list

**JKA first.** Reasons, in order: (1) **Source completeness in practice** — JKA is OpenJK's ✅/✅ flagship; JK2 SP is ⚠ and JK2 MP isn't in the tree at all (it's JK2MV's separate, staler line). (2) **Saber combat maturity** — JKA is the finished form of the system: three single-saber stances plus dual and staff, built character creation, saber from the first mission (JK2 withholds it for the opening act — the part of JK2 that has aged worst). (3) **Testability** — JKA's ~10 h campaign (HowLongToBeat main-story average) is a ladder of discrete, varied missions: ideal numbered-build test levels. JK2's ~12½ h campaign is the better *story* — linear, Kyle Katarn, stronger level-to-level narrative — and it is the game Nate grew up on via Xbox, which is a real argument; it just isn't an engineering one. The honest framing: **JKA is the shakedown cruise, JK2 is the destination** — and because both games share one engine tree, JKA-first buys JK2 at a discount rather than instead of it.

**Against the other audited candidates:**

| | Foundation | Engine-fit risk on New 3DS | Decisive factor |
|---|---|---|---|
| **Jedi Knight II / Academy** | Official GPLv2 source, maintained 13 yrs (OpenJK), ARM ports exist | **Lowest** — same engine family already runs on the target hardware (ioQuake3DS) | Precedent on the actual silicon |
| **Serious Sam** | Official source release (Serious Engine 1) | Low–moderate — scalable fixed-function-era engine, Xbox console cuts exist; horde CPU load unmeasured; no 3DS-family precedent | Close second; Sam's unknowns are unmeasured, JK's are precedented |
| **Doom 3** | Official GPL source (id Tech 4 / dhewm3) | **Highest of the source-available games** — per-pixel lighting + stencil shadow volumes are architecturally opposed to PICA fixed-function; existing source ports assume programmable GPUs | Renderer mismatch is structural |
| **Jak 1** | Complete decomp (OpenGOAL) | **Highest overall** — no ARM backend exists at all; Nate's own 60 FPS gate on top | A compiler must be *created* before a port can start |

**Overall verdict:** The Jedi Knight games sit **#1 on risk** on Nate's ranked list — the only candidates where every layer of the stack (source, licence, maintenance, ARM precedent, on-hardware engine precedent, BYO data, console-proven controls) is verified at a primary source. It is a happy accident that they're also the games he loves most. Serious Sam remains a strong #2 pending its own audit's measurements; Jak is the moonshot; Doom 3 is the renderer war.

---

## 7. What could not be verified

- **OpenJK's exact last-push date.** GitHub's API rate-limited this audit's direct check. Corroboration for "actively maintained": unbaked.games' 2026-11-23 repo check ("Pushed 29 September"), plus active downstream forks (JKXR, DevoJK) in Nov–Dec 2026. The claim "maintained" is solid; the precise timestamp is not claimed.
- **JK2MV's current activity.** Latest release at its site is 1.4.1 (2018-02-15); aggregator claims of 2026 code updates were not verified at the repo. JK2 MP planning should re-check before relying on it.
- **Whether a GLES renderer was ever merged into upstream OpenJK master.** GLES renderer work verifiably exists in the Android fork ecosystem (Beloko/OpenGames, glKarin's idTech4A++); a 2016 OpenJK changelog mentions modular OpenGL-ES renderer support. Current-master status unverified.
- **File-by-file RoQ inventory** of the retail .pk3s, and **exact peak memory** of the original games on period hardware (period minimum-RAM figures used as the proxy throughout).
- **Any private/unreleased 3DS Jedi Knight project.** Public searching (GitHub, GameBrew, GBAtemp, web) found none; private work is inherently unprovable either way.
- **The precise content of the excised 2013 code.** Kotaku's Bink attribution was speculation at the time and is reported here as such; what is verified is that OpenJK's excised tree has been publicly hosted and built for 13 years without challenge.

## Sources (load-bearing)

- OpenJK repo + README (support matrix, licence, aims): https://github.com/JACoders/OpenJK
- 2013 release & takedown history: https://en.wikipedia.org/wiki/Star_Wars_Jedi_Knight_II:_Jedi_Outcast · https://en.wikipedia.org/wiki/Star_Wars_Jedi_Knight:_Jedi_Academy
- JK2MV: https://jk2mv.org · https://github.com/mvdevs/jk2mv
- EternalJK: https://github.com/eternalcodes/EternalJK
- JKXR (Android/OpenXR, BYO): https://github.com/Team-Beef-Studios/JKXR/blob/main/README.md
- Android ARM/GLES builds: https://droidports.com/port-types/source-port/ · https://github.com/glKarin/com.n0n3m4.diii4a (via glitchmod/abdess profiles)
- ioQuake3DS: https://github.com/masterfeizz/ioQuake3DS · https://www.gamebrew.org/wiki/IoQuake3DS
- Data requirements: https://store.steampowered.com/app/6030/ (JK2: 800 MB, PII-350/64 MB) · JKA period requirements (PIII-450/128 MB, 1.3 GB) via LucasArts demo readme, https://www.3dfxzone.it/download/?object=doc&objid=1190
- .pk3 file roles (source-cited): https://abdess.github.io/retrobios/emulators/openjk/
- Renderer architecture (rd-vanilla vs rd-rend2): https://deepwiki.com/JACoders/OpenJK/3.1-renderer-architecture
- Campaign lengths: HowLongToBeat aggregates (JK2 ~12½ h, JKA ~10 h main story)
- ICARUS in the release: https://www.codearchaeology.dev/languages/icarus/
