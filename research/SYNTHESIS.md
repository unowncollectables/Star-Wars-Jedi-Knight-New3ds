# Jedi Knight on New 3DS — Deep-Research Synthesis

**For Nate, waking up. Dec 3, 2026.**
Foundation documents: `~/workspace/jedi-knight-audit.md`, `~/workspace/jedi-knight-full-plan.md` (neither edited — this dossier corrects them from outside, with evidence).
Full dossier: this folder, chapters 01–06 (see INDEX.md).

---

## The verdict, first

**The plan stands.** Its structure survived an adversarial stress-test with no kill-shot: one repo / one engine, Academy first, single-player only, locked-30 gate, three Phase-0 spikes, JK2 second on the proven engine. The stress-test chapter's own conclusion is that the plan's instruments (census, survey, catalogue, exit report) can absorb every correction the research found.

**But the plan's evidence base changed underneath it in four material ways**, and two of its numbers are wrong:

1. **The precedent story is different from what we believed.** ioQuake3DS is *not* a citro3d/TEV renderer port — it is ioquake3's stock GL1 renderer running on **picaGL**, a separate OpenGL-1.x implementation for the PICA200. There is no shader→TEV translation work in it to copy, its "800px mode" is wide **mono** (mutually exclusive with stereo), and **no performance numbers for it exist anywhere**. Meanwhile a much better precedent appeared that the audit missed: **JAVITA / JK2VITA (Aug–Oct 2026)** — both games on PS Vita with a from-scratch native renderer, threaded rendering, GPU skinning, texture discipline and Ghoul2 crowd-LOD. That is now the playbook.
2. **The memory profile is 178 MB, not 176** (APPMEMTYPE 7, RSF `SystemModeExt: 178MB`, verified at 3dbrew and in ioQuake3DS's shipping RSF). The plan's 170 MB budget table must be re-based — it now leaves ~8 MB, not the implied comfort margin.
3. **"JK2 at a third of JKA" is weakened to roughly a half.** JK2's game layer is a separate partial tree (`codeJK2/`, own game/cgame/ICARUS generation), and 376 `JK2_MODE` sites — 60+ of them in renderer/font paths — mean the "proven" renderer runs unexercised code in JK2 mode.
4. **The crowd cliff is real and corroborated on three independent hardware lines** (OpenPandora, Raspberry Pi 2, Pi 3B+): this engine gets slow with **more than ~5–6 active NPCs**. That makes Spike B (Ghoul2 + NPC CPU) the single most important measurement in the project — more than the renderer.

Everything below is the detail behind those four, plus what Phase 0 should now look like.

---

## Biggest new facts

**About the source (ch. 01, read as code at HEAD e0d2d8e, Dec 1 2026):**
- **There is no QGL shim seam in rd-vanilla.** `qgl.h` is macros expanding straight to desktop `gl*` calls. The renderer decision is therefore binary: (a) a GL-compatibility layer under an essentially unmodified rd-vanilla — the picaGL shape — or (b) replacing the whole `GetRefAPI` interface (v18, ~130 functions, ~75 of them Ghoul2 `G2API_*`), which means re-implementing Ghoul2 *rendering* too. The plan assumed a third option that doesn't exist.
- rd-vanilla's verified GL profile is small and friendly: 2-unit ARB multitexture, GL_MODULATE/GL_ADD combines, and **the engine already has its own collapse+multipass machinery** for shaders that exceed the hardware. Dynamic lights are *not* GL lights — they're per-vertex dlight bitmasks (MAX_DLIGHTS 32). Immediate mode is really used (shadows); stencil projection shadows exist in the renderer.
- **Shader outlook is better than feared, differently shaped.** The parser-complete keyword inventory (from `tr_shader.cpp`, read in full) contains **no keyword that is architecturally impossible on PICA200**. With 3 texture units per draw + PICA's complete blend unit, multi-stage shaders decompose into multiple draws — destination blends do *not* land in DIES. DEGRADES concentrates in three named places: `tcGen environment`, `tcMod turb`, `alphaGen portal` (plus `surfaceSprites` cost). The one real shadow: **dynamic glow is a framebuffer post-process, not a shader script** — it escapes the plan's census entirely, period evidence says it nearly halved desktop FPS, and the plan never names it. It is the likeliest de-facto DIES.
- **Ghoul2 is format-bounded and friendlier than assumed:** ≤4 weights/vertex, ≤32 bone refs/surface, compressed quaternion bone pool, in-file LODs — and its collision API already ships retail knobs (`useLod`, `fRadius`) that are *not* the same thing as simplifying the trace type, which refines the plan's hit-model decision (D5). One cost centre the plan never names: **ragdoll/IK**.
- **SP audio is not OpenAL by default.** Default is Raven's 32-channel software DMA mixer drained through an SDL callback; OpenAL+EAX only ever compiled on 32-bit MSVC, and there is no EFX anywhere. The NDSP job shrinks to "replace the drain, keep the mixer" — the plan's 24-voice NDSP allocator partly re-invents what the engine already does. (ioQuake3DS independently uses the same shape: one NDSP channel as a dumb pipe under a software mixer.) Bonus find: each of the 32 channels carries a 50 KB MP3 sliding buffer — 1.6 MB of BSS a 3DS build can reclaim.
- **ICARUS's two generations differ in kind, not version:** JK2 = v1.33 block runtime; JKA = a C++ reimplementation with a hard **100 KB save-state buffer**. Fixes do not transfer between games — relevant to JK2 pricing.
- **OpenJK SP has no hunk arena and no `com_hunkMegs`.** Memory is a malloc-wrapper zone allocator with tags, and it ships with `zone_stats` built in. The plan's §6.2 ceilings can't be *set*, only *observed* — Spike C's instrumentation is partly free, but fragmentation risk (plan R4) rises. Calibration point: ioQuake3DS sizes plain Q3A at 52 MB hunk + 26 MB zone on this hardware.

**About the platform (ch. 05, primary sources):**
- **178 MB profile mechanics:** SYSTEM region shrinks 100→46 MB; HOME still works; browser-class applets alongside the game are the casualty; no reboot penalty on New 3DS.
- **Core allocation:** a game gets core 0 + core 2 (RSF-gated) + an APT *timeshare* of syscore 1. Core 2 is the only true spare core and the render thread owns it — so the plan's "music decode on the second core, off-peak" (§3.4/R9) is **near-broken as written**: there is no off-peak. Decode belongs on the core-1 timeshare.
- **VRAM is a non-issue, closed by arithmetic:** full stereo framebuffers ≈ 1.76 MiB of 6 MiB. Stereo's cost is purely time — and on the plan's own mono GPU budget (14 ms), stereo locked-30 needs mono GPU ≲7 ms. **No published stereo-vs-mono measurement exists for any 3DS homebrew** — the literature is empty; Spike A must produce the first one.
- **C-Stick analogue input comes via IRRST, not HID** — a HID-only port silently ships a digital C-Stick. Gyro is calibrated and usable, but libctru issue #491 (swapped accel/gyro axes) demands a hardware axis check. The "~6.4 GB/s bandwidth" figure used across the audit/plan is **unverified** — no primary source exists; DMP's published fill (~800 Mpixel/s @ 200 MHz) suggests plain fill is rarely the wall; stacked additive effects + stereo are.
- **Loads will be won or lost in CPU, not card speed:** no primary published SD-throughput figure exists; zip decompression + texture conversion (ETC1 encode/mips/swizzle) is the real load-time cost. Spike C should log load time split by phase.

**About precedents and performance (ch. 02, 03):**
- **JAVITA is the worked example of the entire 3DS playbook** — native renderer written from scratch (its author deleted vitaGL), threaded game/render/skinning/audio, GPU skinning, DXT texture cache with a PC pre-bake tool, lightmap atlasing, world VBOs, a picmip floor, and crowd-LOD for Ghoul2. Its aim-assist defaults (flipped to ON after playtesting) and touch design also feed the controls plan. Vita is stronger hardware (Cortex-A9 @ 444 MHz, 960×544) — it's a playbook, not a performance promise.
- **Upstream OpenJK has no GLES renderer — settled.** Fresh clone, grepped: zero GLES references in any CMake file; rd-vanilla (desktop GL1) + rd-rend2 (GL 3.2) only. Every GLES/native renderer in this ecosystem lives in a fork. On 3DS, as on Vita, **the renderer is written, not ported.**
- **Hard performance numbers barely exist — and we did not invent any.** The entire public record: Raspberry Pi 2 (Cortex-A7 @ 900 MHz) — JK2 ~60 fps typical, 20–30 with many enemies; JKA 20–30 most of the time. Pi 3B+ — JKA drops to 30s/low-20s in open areas. OpenPandora (single Cortex-A8, GLES 1.1 + NEON) — playable, slow in large open areas and past ~5–6 NPCs, 256 MB model forced to low/16-bit textures. **No fps number exists for Android, JKXR, Vita, or ioQuake3DS.** Any number in our documents citing those is unsourced and should be treated as such.
- **Scaling inference (labelled inference, ch. 03 §6):** a naive single-core ARM11 build plausibly lands *below* the Pi 2's JKA band. Locked-30 JKA is credible **only with the full JAVITA playbook applied** (threading, skinning offload where legal, texture discipline, crowd LOD). JK2 is measurably the lighter game on every datapoint that exists.

**About the content (ch. 04, verified data):**
- **Retail archive sizes, checksum-verified** (Debian game-data-packager inventories + SteamDB): JKA — assets0 561.8 MB, assets1 652.8 MB, assets2 **1.1 MB**, assets3 9.3 MB (~1.22 GB total). JK2 — assets0 535.0 MB, assets1 87.0 MB, assets2 3.8 MB, assets5 0.55 MB (~627 MB total). **Correction to the audit:** its per-archive role table doesn't survive these sizes — JKA's assets2 cannot be "the video archive" at 1 MB, and JK2's assets2 is a patch archive.
- **RoQ is settled: carry the decoder, no transcode, no skip.** Six clips are named in source/logs (logos, the crawl, a few in-game); the decoder's residency measured from `cl_cin.cpp` is ~3 MB. One honest gap: an unknown number of ICARUS-triggered clips are named only inside retail `.ibi` scripts — bounded by the archive sizes, not enumerable from public sources.
- **Biggest fights, counted:** the plan's "6+ NPC" Spike B is right as *live saber NPCs in the area* (Korriban's kor1 tunnel-end fight is walkthrough-enumerated at 2 Jedi + 4 Reborn = 6; kor2's valley plausibly exceeds it, unquantified publicly) but an overestimate as *hostiles on the player* (retail peak found: 3 Shadowtroopers, JK2 yavin_courtyard). Recommended fixture: **8 saber NPCs (6 hostile + 2 allied)**, or the extracted kor1 fight. Also corrected: **Kejim/Artus have no saber NPCs at all** (blaster-only) — fine for Spike A's flythrough, wrong as a saber-fight fixture.
- **Two plan content errors:** Merchant Rescue is **Blenjeel (`t1_danger`)**, not Tatooine — the Tatooine pair is `t1_sour` + `t1_surprise`; and **"JKA Yavin courtyard" doesn't exist** — `yavin_courtyard` is JK2's map. Full 26-map JKA ladder and 24-map JK2 ladder with per-mission risk notes are in ch. 04 §6, ready for Phase 2/3.
- **Saves, from source:** chunk-based binary format, write-to-"current"-then-rename (crash-safe — matches Nate's save-protection standard), ICARUS + Ghoul2 + timers + objectives all serialised. PC→ARM save portability is **untested** — the plan's save-fixture ladder never said where fixtures get generated; on-device generation is an unpriced campaign playthrough per game unless portability is proven early.

**The JK2 hardening catalogue now exists (ch. 01 §8)** — 10 sourced items replacing the plan's placeholder: #1275 (retail-exe JK2 saves lose Bespin updrafts/Cairn lasers in OpenJK — **don't promise retail-save import**), #1104 (weather + save/load clipping), #597 (Bespin crash, **untested since 2014** — its state decides real money), #897 (JK2 intro RoQ audio distortion — a PC-path bug the NDSP backend bypasses anyway), #273 (string-system divergence), the recurring triggers-dead-after-reload ICARUS chain (#889), an NPC_stats assert on save load, per-game retail shader-hash hacks sitting in `tr_shader.cpp`, and JK2's CMake options defaulting OFF. Verdict: the plan's **L allowance holds IF the Bespin crash is dead and retail-save import isn't promised; L–XL otherwise.** Caveat: the catalogue is everything public search surfaced, not a proven-complete tracker sweep (that needs a dedicated GitHub API pass).

**One more structural find (ch. 06):** OpenJK SP logic runs at a **fixed 20 Hz step** (`sv_fps` default 20; `RunFrame` executes in whole 50 ms chunks). Render and logic are already decoupled — locked-30 is *easier* to defend than the plan argues — but logic cost arrives in bursts on tick frames, so **Spike B and the §6.3 budget must gate on tick-frame cost, not per-frame averages**. `sv_fps` also belongs on the feel-parity list (Force lightning-class effects are tick-tuned). And the Xbox "~30 fps" citation behind the gate is **weakened** (no source supports the precise figure; period reviews describe variable, below-PC rates with crowd stutter) — which, honestly, strengthens the locked-30 argument while removing its fake citation.

---

## Risks: confirmed, repriced, killed

**Confirmed / upgraded:**
- **Crowd CPU (Spike B) is the project's #1 risk** — corroborated on Pandora, Pi 2, and Pi 3B+ independently. If the Jedi layer busts the tick budget, no renderer work saves it, exactly as the audit feared.
- **Renderer is a write, not a port** — confirmed from three directions (no upstream GLES, no QGL seam, JAVITA wrote its own). Spike A should be **re-priced XL or split-gated** (calibration: ioQuake3DS took ~3 years of one dev's spare time to reach threaded + wide mode for *plain Q3A*).
- **Memory fragmentation (R4)** — upgraded: with a malloc zone allocator and no arena to reset, long-session behaviour is a real unknown; the Phase 2 soak test matters more than the plan weights it.

**Repriced / corrected:**
- JK2: **~a half of JKA, not a third.** Academy-first is still CONFIRMED (the steelman for JK2-first — smaller game, 64 MB-era, ⚠ looking largely cosmetic on PC — was genuinely argued and still lost on engine-proving grounds).
- Locked-30 gate: **CONFIRMED**, reframed on the 20 Hz logic step; add a tick-frame logic gate beside it.
- Shader bands (§2.2's ≤10% DEGRADES / ≤2% DIES): **UNTESTED, not wrong** — they cannot be tested until the census runs on Nate's own .pk3s. Structure says DIES ≈ 0 is plausible *via multipass*, with the cost moved into fill-rate — which is unbudgeted and must be watched. The percentages should be treated as placeholders until the census replaces them.
- Audio design (§3.4): **simplify.** Keep Raven's software mixer; NDSP is the drain. Music decode moves to the core-1 timeshare. The 24 MB sound cache is oversized (~6 min of PCM16 effects); DSP-ADPCM conversion could hand 10+ MB back to textures.
- Spike B's worst case: **broadened** — saber fights are the Ghoul2 worst case, but the vehicle stack is some of the largest game code in the tree (g_vehicles.cpp ~95 KB); the swoop sequence and the Korriban finale belong in the survey candidates.
- 800px→stereo inference: **WEAKENED to near-zero as stereo evidence.** It proves framebuffer width handling in an external library, nothing about a second eye.

**Killed:**
- RoQ as a risk (R7): settled, bounded, decoder carries over. Effectively closed.
- VRAM pressure as a concern: closed by arithmetic.
- "Does a GLES/native renderer path exist to borrow?" — closed: no. (picaGL may still be borrowable as the GL layer — see below.)
- Retail-save import as an implicit expectation: killed deliberately — JK2's #1275 makes it a promise we should not make.

---

## What Phase 0 should now be (revised)

The three spikes survive. Around and inside them, the research changes the following:

**New Step 0 — paper-and-bench items, all cheap, all before hardware builds:**
1. **picaGL: verify licence and internals.** This is the #1 follow-up in the whole dossier. If picaGL is GPL-compatible and covers rd-vanilla's verified GL profile (2-unit multitexture, immediate mode, stencil), Spike A's route is "picaGL-class layer under rd-vanilla" and the spike shrinks enormously. If not, Spike A is a from-scratch backend behind `GetRefAPI` including Ghoul2 rendering — a different price. (Ch. 02 could not verify it: one-line README, source not pageable in that pass.)
2. **Run the shader census on Nate's own .pk3s** (the plan's §6.1 inventory tool, promoted into Phase 0). This replaces the UNVERIFIED §2.2 percentages with counted MAPS/DEGRADES/DIES for both games, and inventories dynamic-glow usage so it stops escaping the census.
3. **Per-BSP inventory from Nate's own assets0.pk3** — settles Spike C's level selection by measurement (public sources have names, not sizes; ch. 04's proxy ranking is the fallback: JKA kor1 > vjun1 > hoth2 > t3_rift > taspir1; JK2 ns_streets > yavin_courtyard > Doomgiver > Cairn).
4. **Adopt the JK2 hardening catalogue as a Phase-0 paper exercise** (ch. 01 §8 is the draft) and resolve its two price-moving unknowns on PC: is #597 (Bespin crash) alive, and the #889 triggers-after-reload chain's current state.
5. **PC→ARM save-serializer portability check** — a paper/code read now, so the fixture ladder's generation cost is known before Phase 1 prices it.

**Spike A (renderer) — re-aimed and re-priced XL:** route decided by Step 0 item 1. Add: a **dynamic-glow disposition** (implement cheaply, degrade, or die — decided by name, not discovered in Phase 2) and a **stereo variant of the flythrough** — the first stereo-cost measurement this engine family will ever have on the hardware. Keep Kejim Post (renderer flythrough) + Tatooine exterior routes; keep the census-driven degradation budget, with counted numbers from Step 0 item 2.

**Spike B (CPU) — now the lead spike in importance:** fixture = extracted kor1 fight or synthetic **8 saber NPCs**; instrumentation must report **tick-frame** cost (20 Hz logic step), per component as planned; survey extended to the swoop sequence and Korriban finale; ragdoll/IK instrumented as its own line. The kill line stands (>16 ms logic), now applied to tick frames.

**Spike C (RAM) — re-based on 178 MB:** PASS line re-derived against the real profile; instrumentation via the engine's own `zone_stats` plus per-system residency; **load time logged split by phase** (zip decompress / texture convert / other) because conversion CPU, not SD throughput, is the expected cost; the 1.6 MB MP3-buffer reclaim and ADPCM sound-cache shrink are named levers if the number is tight.

**Plan edits implied (for Nate to approve — this programme did not edit the plan):** §1.2 (ioQuake3DS precedent rewritten: picaGL + platform files + packaging, not a renderer donor; JAVITA added as the renderer playbook), §2.0 (gate reframed on 20 Hz logic + tick-frame gating; Xbox citation dropped), §2.2 (route decision + glow + stereo variant), §3.1.1/§4.1 (Blenjeel/Tatooine and Yavin-courtyard corrections), §3.4 (mixer-kept audio design; decode on core-1 timeshare), §5.1/§6.7 (JK2 repriced to ~½), §6.2 (178 MB re-base; VRAM given its own line; sound cache reduced), §6.6 (new decision: retail-save import — proposed answer *no promise*).

---

## What we could NOT verify (honest list)

- **picaGL's licence and internals** — the single most consequential open item; gates Spike A's route.
- **Any performance number for ioQuake3DS, Android OpenJK, JKXR, or the Vita ports** — none are published. The Pi 2 / Pi 3B+ / Pandora figures in ch. 03 are the whole quantitative record outside our own future spikes.
- **The counted shader census** (real MAPS/DEGRADES/DIES percentages) — needs Nate's .pk3s; the parser inventory is complete, the census is not.
- **Per-BSP byte sizes / per-level texture totals** — no public table exists; needs Nate's assets0.pk3 listing (Step 0 item 3).
- **ICARUS-triggered RoQ clip count** — names live in retail .ibi scripts.
- **Music/voice/sfx split inside JKA's assets1.pk3, JK2's music file count, MP3 bitrates** — unpublished; same zip-listing remedy.
- **MP3 decode cost on ARM11** — no published figure; ctrmus proves 1 stream works, the plan's 2 streams remain an estimate for the R9 measurement.
- **New 3DS SD read throughput** — no primary published figure found.
- **JK2 catalogue completeness** — search-surfaced, not a full GitHub API sweep; and JKA's ICARUS version number (claimed 1.40) sits in a file not read.
- **Android gyro implementation details** (OpenGames) — its clone was incomplete and hit an execution-risk flag, so the gyro code was not code-read; Aspyr's Switch gyro (reviewed, shipped) is the documented precedent instead. Follow-up: a clean approved read of OpenGames' JNI tree and JAVITA's `src/rd-gxm/`.
- **Stereo cost on this engine family** — unmeasured by anyone, anywhere. Spike A produces the first number.

## Downloads & method

Per Nate's permission, streams cloned and read source locally (OpenJK ×3, ioQuake3DS, libctru, citro3d, picasso, 3ds-examples, Debian game-data-packager) — provenance per chapter, stored under `downloads/`. Clones were read as text; nothing was built or executed. **No game data was downloaded.** The two measurements that need it are Phase-0 bench tasks against Nate's own copies, listed above.
