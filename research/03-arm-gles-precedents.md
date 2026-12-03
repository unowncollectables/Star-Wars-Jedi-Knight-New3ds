# Research Stream 3 — ARM / GLES Precedents for OpenJK (Jedi Academy / Jedi Outcast) on New 3DS

**Date:** Dec 3, 2026 · **Stream:** 3 of 6 · **Target:** New 3DS — quad ARM11 (ARMv6K, in-order, VFP, **no NEON**) @ 804 MHz, PICA200 fixed-function GLES 1.1-class @ 268 MHz, 6 MB VRAM, ~6.4 GB/s shared bandwidth, 176 MB max app RAM, 400×240 per eye.
**Question:** what has this codebase (or its engine family) actually done on small ARM + GLES-class hardware, with what performance?
**Labelling:** **VERIFIED** = seen at a primary source (repo, README, forum post by the porter, catalogue page). **CLAIMED** = a project's/catalogue's own statement, not independently measured. **UNVERIFIED** = searched, not settled. Engineering inference is quarantined in §6 and labelled as such.
**Audit cross-check:** this stream verifies and *substantially extends* audit §1.3–1.4. Two audit statements need correction/updating — see §0.

---

## 0. Headline findings (read this first)

1. **THE AUDIT'S §1.4/§7 PICTURE IS OUT OF DATE ON VITA — IN OUR FAVOUR.** The audit treated Vita as a *candidate-tracker entry only*. In fact, in **Aug–Oct 2026 two complete, shipping OpenJK ports to PS Vita appeared from a single porter (NDRWhun): JAVITA (Jedi Academy SP *and* MP, v1.1.0, Oct 25 2026) and JK2VITA (Jedi Outcast SP, v1.0.1, Sep 21 2026)** — both with a **native sceGxm renderer backend written from scratch** (explicitly *replacing* an earlier vitaGL build), threaded rendering, GPU skinning, DXT texture caching, and online MP in JKA's case. Vita is now the single closest *shipping* precedent for the 3DS port: a weaker-clocked ARM handheld (Cortex-A9 @ 444 MHz stock) running this exact codebase, SP+MP, at a 60 Hz vsync presentation. (§3)
2. **THE "WAS A GLES RENDERER EVER MERGED UPSTREAM?" QUESTION IS SETTLED: NO.** Direct inspection of a fresh clone of `JACoders/OpenJK` master (Dec 3, 2026): zero GLES/OpenGL-ES references in the root, `code/`, or `codemp/` CMake files; the only renderers in-tree are `rd-vanilla` (desktop GL 1.x) and `rd-rend2` (desktop GL 3.2, MP tree). Every GLES renderer for this codebase lives in a fork: ptitSeb's Pandora GLES1 renderer (2013), Beloko/emileb's Android GLES1 line, glKarin's Q3E-based GLES1.1 build, JKXR's GLES-for-VR build, and now JAVITA/JK2VITA's native-backend rewrite. (§4.3)
3. **THE CLOSEST CPU ANALOGUE EVER SHIPPED IS THE OPENPANDORA (2013).** ptitSeb ported *both* games to a single-core Cortex-A8 @ 600 MHz–1 GHz with a PowerVR SGX530 (GLES 1.1), using a purpose-built GLES1 renderer + NEON optimisations. His own performance verdict, verbatim in substance: playable, but "slow on some areas, mainly large room/open space… and/or when many guys are active (many = more than 5 or 6)," and OpenAL "is eating a lot of perf." That is the audit's Spike-B fear (Ghoul2/NPC crowds) observed in the wild, on hardware whose single-core performance is the nearest neighbour to one ARM11 core — except the Pandora had NEON and the ARM11 does not. (§2.4)
4. **THERE ARE ALMOST NO HARD FPS NUMBERS ANYWHERE.** Across Android, Quest VR, Vita, Pandora and Pi, the entire public record contains **one** set of named-device frame rates (Raspberry Pi 2, forum user report), **one** semi-quantitative Pi 3B+ report, and otherwise only qualitative claims ("Verified Playable," "substantially higher and steadier," "quite playable"). Anyone quoting an Android/Quest fps figure for OpenJK is inventing it. The full harvest — such as it is — is tabled in §5 with provenance.
5. **THE PATTERN EVERY SUCCESSFUL SMALL-ARM PORT CONVERGES ON IS IDENTICAL, AND IT IS THE 3DS PLAN:** (i) throw away the desktop-GL renderer and write/target a native fixed-function-class backend; (ii) thread the renderer onto its own core; (iii) move Ghoul2 skinning off the game thread (worker pool or GPU); (iv) compress/cache textures on first load (DXT on Vita, picmip floor, halved textures on Pi/Pandora); (v) batch the static world into GPU buffers and atlas the lightmaps; (vi) kill or thread the audio mixer (OpenAL cost flagged independently by ptitSeb *and* solved by threading in JAVITA). JAVITA's cvar list reads like the 3DS plan's §3/§6 lever list written by someone else, first. (§3.3)

---

## 1. Downloads & method

Per Nate's Dec 3 authorisation, sources were pulled locally where possible, into `~/workspace/research_notes/jedi-knight-deep/downloads/stream3/`:

| Item | Source | Status |
|---|---|---|
| OpenJK upstream (`openjk-upstream/`) | `git clone --depth 1 https://github.com/JACoders/OpenJK.git` | **Completed.** Grepped directly for GLES/CMake/renderer structure — §4.3 rests on this, not on web views. |
| emileb/OpenGames (`opengames/`) | `git clone --depth 1 https://github.com/emileb/OpenGames.git` | **Incomplete** (shallow clone interrupted; tree not usable). A subsequent execution-risk check on that download barred running git/tooling inside it, so OpenGames findings below rest on web views of the repo + JKHub/Beloko primary pages, and are labelled accordingly. The partial clone should be deleted or re-pulled cleanly by a later pass if code-level gyro inspection is wanted. |
| glKarin idTech4A++, JKXR, JAVITA | github.com repos | **Read via web (full README/repo views), not cloned** — after the execution-risk flag on the OpenGames download, no further clones were executed in this stream. JAVITA/JK2VITA in particular deserve a full local read in a follow-up stream (their `src/rd-gxm/` is the most relevant renderer codebase in existence for this project). |
| Game data (.pk3) | — | **Not fetched, not needed.** No measurement in this stream required commercial assets. |

Searches run (web): glKarin/idTech4A++, OpenGames/Beloko gyro+touch, JKXR renderer/performance, droidports floor, Vita (VitaDB/GameBrew/Brewology/GitHub), Switch homebrew (GBAtemp/GameBrew/GitHub), Raspberry Pi (JKHub, Pi forums), Pandora (Pyra/Pandora boards), upstream GLES (CMake/source + the local clone), Aspyr Switch gyro. Negative results are reported as such in §3.2.

---

## 2. Android OpenJK lines

### 2.1 (a) glKarin — idTech4A++ (`com.n0n3m4.diii4a`)

**VERIFIED** (repo README, raw + mirror, Dec 2026):

- Repo: **https://github.com/glKarin/com.n0n3m4.diii4a** — "idTech4A++ (Harmattan Edition)," forked from n0n3m4's DIII4A, GPLv3, latest release **1.1.0harmattan73, 2026-09-25**, **Arch: arm64 + armv7-a, Android 4.4+**.
- Its support table lists, verbatim: *STAR WARS Jedi Knight — Jedi Academy* — engine **OpenJK, version 1.0.1.1, OpenGL ES version 1.1**, data folder `openja`; *Jedi Outcast* — **OpenJK 1.0.1.1, GLES 1.1**, folder `openjo`. **This confirms the audit §1.4 claim exactly, and pins the two facts the audit left loose: the embedded OpenJK version is 1.0.1.1, and its JK renderer path is GLES 1.1 — not GLES2/3** (the GLES2/3 support in the same app belongs to the id Tech 4 / Doom 3 line, a different engine in the same shell).
- Architecture (RetroBIOS profile of the same repo, source-cited): a Java launcher (Q3E frontend lineage) owns the GL surface, on-screen controls and audio path, and loads one engine library per game. So the JK support is: **upstream-era OpenJK 1.0.1.1 code + the Q3E GLES1.1 renderer/input shell that n0n3m4/glKarin maintain across all their id Tech 3-family games** (ioquake3 1.36 and iortcw ride the same shell). It is *not* a bespoke JK renderer.
- **armeabi-v7a support state: shipped, current, and CI-built.** APKMirror listings for the F-Droid build show `arm64-v8a + armeabi-v7a` in the current (harmattan70, Dec 2025) package; the repo maintains separate arm64 and arm32 "testing" release tracks. ARMv7 is a first-class, still-built target — not a fossil.
- **Performance reports on named devices: NONE FOUND.** No fps figure, device-named review, or benchmark for the JK games under idTech4A++ appears in the repo, F-Droid/APKMirror material, or web search. **UNVERIFIED/absent — stated plainly: this line proves an ARMv7+GLES1.1 build of the exact codebase exists and ships; it says nothing public about how fast it runs.**

### 2.2 (b) emileb/OpenGames — the Beloko line (JK2/JK3 Touch)

**VERIFIED** (Beloko's own game pages; JKHub thread identifying the source):

- This is the original commercial Android port: Beloko's **"Jedi Academy Touch" (JK3 Touch)** and the JK2 equivalent, sold on Google Play from Dec 2013 (v1.0; v1.2.1 Jan 15, 2014), later delisted. JKHub (2018) confirms the GPL source was eventually published as **https://github.com/emileb/OpenGames**, with OpenJK "a bit buried" at `opengames/src/main/jni/OpenJK` — i.e. the engine sits in the JNI tree alongside Beloko's other ports, sharing his touch/gamepad frontend. (Code-level inspection of that tree was not completed in this stream — see §1.)
- **Renderer approach:** Beloko's ports of this era are **GLES1** ports of the vanilla renderer (the Vita candidate tracker, §3.1, independently records this Android line as "GLES version: 1"). No GLES2/rend2 path exists in this line. **CLAIMED→corroborated:** tracker + era + Q3E-family practice agree; the JNI tree itself was not read line-by-line here.
- **Touch controls (VERIFIED from Beloko's own feature list):** fully repositionable/resizable on-screen buttons; analogue move/strafe stick; per-input sensitivity; **"Mouse mode or Joystick mode to turn"** (two distinct look paradigms — drag-look vs virtual-stick look); invert Y; optional double-tap jump/shoot; control transparency; volume keys mappable to any action; weapon wheel; F1–F4 "Quick Keys" for binds; full gamepad support with per-axis sensitivity. Two hard limits Beloko states himself: **multiplayer NOT supported**, and **"'high' texture mode" must not be selected — "it will crash on certain levels otherwise (graphic memory overflow)"** — an early, porter-confirmed sighting of the texture-RAM wall the 3DS plan's Spike C exists to measure.
- Minimum device, in Beloko's own v1.0 notes: **"a powerful device, a dual core device. There will be some slow down areas, but [it should] be well playable."** (2013-era dual-core = Cortex-A9/A15-class ~1.2–1.5 GHz.) No fps numbers were ever published by Beloko.
- **GYRO — the honest answer is that the Beloko-era documentation does not describe a gyro implementation at all.** Beloko's published JK3 Touch feature list contains **no gyro/tilt feature**. The "Gyro" tag attached to OpenJK Android today comes from the **droidports catalogue entry** (§2.4), which describes the *current* community Android offering (the surviving OpenGames-derived builds), not Beloko's 2013 Play-store spec. **How the current Android builds map gyro→look (axes, sensitivity curve, deadzone, toggle) is UNVERIFIED at source level in this stream** — the OpenGames JNI tree is where the answer lives, and it was not code-read (see §1). What *can* be stated: droidports lists the input set as "Touch Pad, Gyro, M+KB," so a gyro path exists in the shipping community build; its tuning parameters are not documented on any public page found. Any gyro design detail beyond that would be fabrication, and none is offered. Transferable gyro knowledge therefore comes from the *other* two precedents — Aspyr's commercial Switch gyro (§3.2) and JAVITA's substitute for gyro, its aim-assist (§3.3) — plus the design synthesis in §7.

### 2.3 (c) JKXR (Team-Beef) — arm64 / OpenXR

**VERIFIED** (repo README + Team Beef release notes):

- Repo: **https://github.com/Team-Beef-Studios/JKXR** — OpenJK forked to **Android/OpenXR, arm64**, targets Meta Quest (Snapdragon XR2 / XR2 Gen 2) and Pico, plus a PCVR build of the same code. BYO data, both games supported in the public release. VR features are extensive and invasive: fully modelled VR weapons, motion-controlled saber with real collision-based blaster deflection, gesture Force powers, weapon/Force wheels, scopes.
- **What it changed in OpenJK for ARM:** the renderer is the **vanilla renderer carried onto mobile GLES inside an OpenXR stereo pipeline** (Team Beef's shared VR framework, also used for their Quake ports) — there is no rend2 in JKXR, and no new shader system; the engine changes are dominated by VR interaction, not by renderer re-architecture. (Renderer-internal detail beyond that is **UNVERIFIED** — the repo's renderer tree was not code-read in this stream.)
- **Performance data:** no benchmark table exists. The one hard, porter-stated number: JKXR added **"the ability to change refresh rate on the fly (default 72 Hz)"** (v1.0.1 EA notes) — i.e. **the port's default presentation target on Quest is 72 fps, stereo, at Quest render resolution (~1832×1920/eye on Quest 2)**, with a PCVR "Performance Update" (1.1.27) whose entire content was fixing frame-timing judder ("should be butter smooth now"). **Interpretation, stated carefully:** a maintained VR port does not default to a refresh it cannot generally hold, so "OpenJK holds ~72 fps stereo on a Snapdragon XR2 (865-class)" is a reasonable **CLAIMED** reading — but it is a refresh-rate default, not a measured fps log, and XR2 is roughly an order of magnitude more GPU and several× the single-core CPU of the target. JKXR proves *code portability to arm64/GLES and to a stereo pipeline* — the audit said exactly this, and nothing found since strengthens it into a performance precedent.

### 2.4 (d) droidports "Verified Playable" — what the floor actually is

**VERIFIED** (droidports.com source-port catalogue + device pages):

- Entry: *"Star Wars Jedi Knight: Jedi Outcast & Academy — OpenJK Android / JK2 Touch — Source Port — **Verified Playable** — PC Files — **Snapdragon 665 or newer** — Touch Pad, Gyro, M+KB — latest, Sep 29."* The same row is cross-listed as tested on Pixel 7 and AYN Odin 2 device pages.
- **What "Snapdragon 665" is:** Kryo 260 — 4× Cortex-A73 @ 2.0 GHz + 4× A53, Adreno 610, 11 nm (2019 budget-midrange). Its big core is an out-of-order A73 at **2.5× the ARM11's clock**, with NEON; the Adreno 610 is a programmable GLES3 GPU with roughly an order of magnitude the PICA200's throughput and bandwidth.
- **What the claim therefore implies scaled down: almost nothing directly.** "Verified Playable" is a catalogue status (it runs, it's completable, controls work), **not an fps figure, a settings profile, or a resolution** — droidports publishes none for this title. The floor tells us the *weakest phone the catalogue editors are comfortable blessing* is still vastly stronger than a New 3DS on every axis. The correct use of this data point is negative: **there is no Android evidence that OpenJK is comfortable on anything remotely 3DS-class. The evidence for 3DS-class comfort comes from Pandora and Vita (§2.5, §3), not from phones.**

### 2.5 Bonus Android-adjacent line the audit missed: ptitSeb's Pandora GLES1 ports (2013)

Strictly a Linux handheld, not Android — but it is the *source ancestor* of the Pi GLES work (§4.2) and the lowest-spec shipping JK port ever, so it belongs here.

**VERIFIED** (ptitSeb's own release threads, Pyra/Pandora boards; his GitHub repo list):

- Repos: `ptitSeb/JediAcademyLinux` and `ptitSeb/JediOutcastLinux` — repo descriptions verbatim: *"Jedi Academy for the OpenPandora, featuring ARM support, GLES renderer"* / *"JediOutcast with support for ARM, GLES renderer."* Built from the 2013 Linux source drops (Jochen Leopold's JediOutcastLinux line for JK2), **not** from OpenJK proper.
- **Renderer: purpose-built OpenGL ES 1.1.** Build 01 notes for both games: *"Adapted to OpenGLES-1"* + *"some NEON optimizations."* Later builds are a litany of GLES-renderer work: Build 06 JK2 — *"Many GLES optimisation, especially in volumetric shadow and 'quicksprite'… Better framerates"*; JKA Build 03 — *"Many GLES optimisation, especially in volumetric shadow"* + GLES fixes for weather and shadows. In other words: even in 2013, the GLES1 translation of the vanilla renderer was a multi-build optimisation programme, and **volumetric/stencil shadows and the sprite/vegetation path were its hot spots** — the same effects family the 3DS plan flags (Spike A DEGRADES/DIES buckets).
- **Hardware:** OpenPandora — TI OMAP3530/DM3730, **single Cortex-A8 @ 600 MHz (CC model) / 1 GHz (1GHz model)**, PowerVR SGX530 @ 110–200 MHz (GLES 1.1/2.0), 256 MB (CC) / 512 MB RAM, 800×480. Per-core, an A8 @ 1 GHz is the closest shipped relative of an ARM11 @ 804 MHz in this entire dossier — with two advantages the ARM11 lacks: **NEON** and an out-of-order-ish… no — the A8 is in-order like the ARM11; its edges are NEON + (on the 1 GHz unit) clock.
- **Porter's performance verdict (VERIFIED, his release text):** *"this game can be slow on some areas, mainly large room/open space with lots of round objects (pipes), and/or when many guys are active (many = more than 5 or 6). 32-bit and 16-bit textures are supported, but not compressed texture. Also, OpenAL is not working perfectly, and is eating a lot of perf."* JKA thread adds OpenAL "eating a lot of perf" as a headline caveat and texture guidance: **CC (256 MB) → "low" texture resolution + 16-bit; Rebirth → medium + 16-bit** — memory discipline dictated by total RAM, exactly the 3DS texture-policy problem at a *larger* RAM budget than the 3DS default profile. A later build note: on a 1 GHz Pandora, medium geometry + medium 32-bit textures + dynamic light + detailed shadows = *"gorgeous… I have stutter when many guys attack, but it's quite playable."*
- **No fps numbers were published by ptitSeb.** "Slow with >5–6 active NPCs" + "stutter when many guys attack" is the hardest crowd-performance evidence in the Android/GLES ecosystem, and it points squarely at the audit's Spike B.

---

## 3. Vita / Switch homebrew

### 3.1 Vita — the story changed completely in 2026

**The pre-2026 record (VERIFIED):** Rinnegatamante's *Android2Vita Candidate Ports List*, issue #108 (Jedi Academy): *"Has ARMv7 Build: Yes. GLES version: 1. Online Features: No"* + a BountySource bounty for an OpenJK Vita port. That tracker entry — the audit's §1.4 Vita citation — was, until 2026, the whole Vita story: a *candidate*, not a port. Separately, `Rinnegatamante/StaticJK` is listed on the vitaGL page as a "Port of Star Wars: Jedi Academy" using vitaGL — **but its own repo README describes an Emscripten/WebAssembly port** (OpenJK compiled to WASM, rendering via Regal's GLES emulation into WebGL, JA SP only, **0 releases**). **Treat the vitaGL listing as misleading for our purposes: StaticJK is a browser port, not a Vita shipping precedent. UNVERIFIED whether a Vita build of it ever existed beyond the listing.**

**The 2026 record (VERIFIED — GameBrew, Brewology, GitHub): two real ports, one porter, both games.**

| | **JAVITA** | **JK2VITA** |
|---|---|---|
| Game | Jedi Academy **SP + MP** (two VPKs: `JAVITA.vpk`, `JAMPVITA.vpk`) | Jedi Outcast **SP only** (`JK2VITA.vpk`) |
| Porter / source | NDRWhun — https://github.com/NDRWhun/JAVITA (GPL-2.0, created 2026-08-11, 346 commits) | NDRWhun (same backend lineage) |
| Releases | v1.0 Aug 2026 → **v1.1.0, Oct 25, 2026** (VitaDB #1481) | v1.0 → **v1.0.1, Sep 21, 2026** |
| Renderer | **Native sceGxm backend** (`src/rd-gxm/`, Cg shaders compiled ahead-of-time into a committed `gxm_shaders.h`) | **Native sceGxm backend** — v1.0 notes: *"Native GXM backend — the game draws through sceGxm directly. **vitaGL is gone, submodule and all**"* (i.e. the playtest builds used vitaGL; the shipping architecture deleted it) |
| Data | BYO `assets0–3.pk3` → `ux0:data/JAVITA/base/` | BYO JK2 1.04 `assets0/1/2/5.pk3` → `ux0:data/JK2VITA/base/` |
| Presentation | **Vsync-locked to the Vita's 60 Hz panel** (`com_maxfps` default 125 sits above the ceiling) | Same |
| Known gaps | Dynamic glow **not implemented**; mirrors/portals draw unclipped (no user clip planes in GXM backend) | Mirrors/portals fixed in 1.0.1; additive effects in fog, texture lifetime bugs etc. fixed post-1.0 |

**Vita hardware, for scaling:** quad Cortex-A9 @ **444 MHz stock** (500 MHz common overclock — JAVITA's own changelog notes its measurements were *"on a 500 MHz-overclocked unit; stock clocks run lower"*), PowerVR SGX543MP4+ (programmable, ~12.8 GFLOPS), 512 MB RAM + 128 MB VRAM, 960×544. Per-core the A9 is out-of-order with NEON but clocked at **0.55× the ARM11's 804 MHz**; the GPU is programmable where PICA200 is fixed-function, but at 960×544 JAVITA pushes **5.4× the pixels** of a 400×240 3DS eye.

### 3.2 Switch homebrew — none; commercial only

**VERIFIED negative:** searches of GBAtemp, GameBrew, GitHub and the web found **no homebrew OpenJK/JK port for Nintendo Switch** — no repo, no release thread, no tracker entry. What exists on Switch is **Aspyr's commercial ports** (JK2: Sep 24, 2019; JKA: early 2020, incl. online MP), which are closed-source and Tegra X1-class (4× Cortex-A57 @ 1.02 GHz + Maxwell GPU) — two hardware generations above the target, useful only for their **input design**: both games shipped with **Joy-Con gyro aiming**, marketed by Lucasfilm/starwars.com as a headline feature ("Gyro Aiming support"), and reviewers singled it out as *"extremely useful for fine-aiming when using a ranged weapon"* (Cubed3 JKA review) and a "godsend… to fine-tune your aim" generally (Heritage Pack retrospective). The same review notes the Switch JKA "runs very well… with only a few FPS stutters during busy action sequences" — qualitative, X1 hardware, not transferable as a number. **Conclusion: Switch contributes a gyro-design precedent (§7) and nothing else.**

### 3.3 What JAVITA/JK2VITA actually did — the technique inventory (VERIFIED, from their READMEs/changelogs)

This is the most actionable section in the stream. Both ports share one backend and one playbook:

- **Threading:** game on core 1, **renderer backend on core 2** (`r_renderThread 1` default), **character skinning on a worker pool on core 0** (+ core 3 if CapUnlocker installed), **audio mixing + music decode on its own thread** (`s_mixThread 1`), async sound-file loading (`s_asyncLoad 1`). Four-way split: logic / render / skinning / audio. The 3DS plan's threaded-renderer assumption has a shipping twin.
- **Ghoul2:** `r_gpuSkin 1` default in MP (skin on GPU from load-time buffers); SP offers `r_g2WorldMerge 1` (skin in world space so same-material character draws merge). JK2VITA keeps Ghoul2 skinning on the render thread and adds **`r_ghoul2CrowdLod`** — above N on-screen characters, extras drop LOD levels (`r_ghoul2CrowdLodStep`, default off) — a named, shipped mitigation for exactly the crowd cost ptitSeb reported in 2013.
- **World rendering:** static world surfaces resident in **GPU buffers** (`r_worldVBO 1`; per-frame vertex upload is the fallback), **lightmaps atlased** into 512×512 pages so world surfaces batch (`r_mergeLightmaps 1`), static props **instanced/batched** (`r_staticBatch 1`), world buffers "packed in material order," vertex uniforms resolved once, 16-bit tessellation indices. An experimental fuller path (`r_nativeWorld`/`r_nativeModels`, default **off**) moves every shader stage/light/fog pass onto the GPU — shipped but not defaulted, i.e. even the porter treats the conservative batching path as the product.
- **Textures:** **on-device DXT1/DXT5 compression with an on-card cache** (`texcache_dxt/`), first visit slow, later loads fast; a PC tool (`tools/texbake`) pre-bakes the cache into one `pack.bin`. **`r_picmip` floor of 1** (textures never ship at full res). Large textures allocated from Vita CDRAM. Old map's textures dropped at load (`r_dropTexturesOnLoad 1`) to cut transition memory peak. JK2VITA changelog: *"Sound pool forced to 64 MB; now the stock 25 MB"* and map-load allocations moved to **reserved regions** to cut peak/fragmentation — RAM discipline applied retroactively, in public.
- **Draw discipline:** `r_distanceCull` (JAVITA default **5000 units**; JK2 default off/engine), `r_forceFog` to hide far geometry, `r_surfaceSprites 0` by default (foliage sprites — ptitSeb's "quicksprite" hot spot — simply **off**), `r_subdivisions 4`, dynamic glow **not implemented at all**.
- **Loads:** JAVITA v1.0 cut the debrief-menu load **~24 s → ~2.5 s**; v1.1.0 headline features are literally "improved booting speed / improved level loading times / pre-built texture cache."
- **Performance statements (the only ones):** JAVITA v1.0 — *"Frame rates are substantially higher and steadier than 0.9.1 (measured on a 500 MHz-overclocked unit; stock clocks run lower)."* **No fps number is published for either Vita port, in any release note, wiki page, or store listing found. CLAIMED qualitative improvement; UNVERIFIED as a number.** The ports present at 60 Hz vsync, are on VitaDB/Brewology with hundreds of downloads, and are described as full SP(+MP) playable — that is the extent of the public performance record.

---

## 4. Raspberry Pi / low-end Linux

### 4.1 What the Pi builds actually are (VERIFIED)

Two distinct Pi lines exist, and conflating them corrupts every number:

- **Line A — desktop-GL upstream OpenJK.** JKHub/Raspberry Pi forum build guides (2016–2018): clone upstream OpenJK, CMake, `openjk_sp.arm`, then **enable the Pi's experimental desktop OpenGL driver** (Mesa/VC4) — because, in the 2016 poster's words, *"up until recently the Raspberry Pi had OpenGL ES support, a limited subset of OpenGL that isn't good enough to run OpenJK."* This line runs rd-vanilla **through a desktop-GL driver on GLES-class silicon** — it is not a GLES build.
- **Line B — the Pandora code on Pi.** Henrik's Pi builds derive from **ptitSeb's Pandora GLES1 ports** (§2.5) recompiled for Pi — hence JK2-only/JKA-SP-only and **no multiplayer** (*"The code I used (the Pandora port by ptitSeb) does not have the multiplayer code"*).

### 4.2 Pi performance reports (VERIFIED as reports; single-user, uninstrumented)

- **Pi 2 (quad Cortex-A7 @ 900 MHz), Line B code, Henrik (Pi forums):** *"Outcast runs at about 60 fps most of the time but it sometimes drops down to 20–30 if there are many enemies. Academy runs much slower at 20–30 most of the time."* Also: the engine *"does most of the work in one thread so it does not benefit much from multi-core,"* and "Geometric Detail" was the setting with most fps influence. This is the **only named-device, fps-quantified OpenJK-family report on sub-1 GHz ARM found anywhere**.
- **Pi 2, Line A (JKHub, 2016):** runs, *"performance wasn't too bad,"* but models/textures best on **low**, and large maps (kor2) can **crash on load** — texture/memory ceiling again. The same user's PiTFT touchscreen experiment ran **2–3 fps** — a broken-driver configuration, reported here only to be excluded: it measures the experimental GL stack on a framebuffer display, not the game.
- **Pi 3B+ (quad Cortex-A53 @ 1.4 GHz), Line A (JKHub, Dec 2018):** works with everything on low; indoor section of JKA level 2 is one of its *"better moments"*; **open areas drop "to the 30's and even the low 20's"**; user correctly diagnoses single-core use (1.4 GHz single thread). A respondent's advice list is itself evidence of the era's levers: 800×600 or smaller, `r_dynamicglow 0`, halve all textures, strip lightmap stages, overclock. Another notes *"opengl2 es2 has issues and isn't implemented properly, thus Raspberry Pis do not technically meet the game's minimum requirements"* (about rend2 on VC4).
- **Pi 4 / Pi Zero / Pi 5: NO OpenJK-specific performance reports found.** Snap packaging (`openjk` snap, last updated Dec 2022) lists Raspberry Pi as an install target with no performance data. **UNVERIFIED/absent — do not cite Pi 4 numbers for OpenJK; none exist publicly.**

### 4.3 Upstream GLES — SETTLED (VERIFIED, local clone)

Fresh clone of `JACoders/OpenJK` master, Dec 3, 2026, inspected directly:

- `grep -ri "gles|opengl.es|OPENGL_ES"` across root/`code`/`codemp` CMake files: **zero hits.** (The only "GLES"-adjacent hits in the tree are false positives inside words like "ANGLES" in Ghoul2 code.)
- Root CMake renderer options are exactly: `BuildMPRdVanilla` (rd-vanilla) and `BuildMPRend2` (rd-rend2). `code/` contains `rd-vanilla` only; `codemp/` contains `rd-vanilla` + `rd-rend2`. Both are desktop-OpenGL (rd-rend2 = GL 3.2 core + GLSL).
- Historical footnote, now resolvable: the Pi forum's 2013 pointer to *"a renderer for the Raspberry Pi for OpenJK"* at `github.com/Razish/OpenJK` refers to an early fork experiment from OpenJK's first year; **whatever it contained was never merged** — the current tree is the proof. Likewise the 2016-era "modular OpenGL-ES renderer support" changelog mention the audit cites did not survive into master's build system.
- **Conclusion: upstream OpenJK, today, does not build against GLES at all. There is no upstream GLES renderer to inherit — on 3DS, as on Vita, the renderer is written, not ported.** The audit's UNVERIFIED is closed, in the negative.

---

## 5. Performance number harvest — the complete table

Every hard or semi-hard number found for OpenJK/JK on ARM or low-end hardware. **If a cell says "none," that is the finding.**

| # | Port / line | Device (CPU / GPU) | Res. | Number | Settings / context | Source |
|---|---|---|---|---|---|---|
| 1 | Pandora GLES1 (ptitSeb, Line B code) on Pi | **Raspberry Pi 2** — 4× Cortex-A7 @ 900 MHz / VideoCore IV | n/s | **JK2: ~60 fps typical, drops to 20–30 with many enemies. JKA: 20–30 fps most of the time** | Single-user forum report; geometric detail = biggest lever; engine ~single-threaded | Pi Forums, "Jedi Knight?" p.3 — https://forums.raspberrypi.com/viewtopic.php?t=50021&start=50 |
| 2 | Upstream OpenJK (desktop GL) | **Raspberry Pi 3B+** — 4× Cortex-A53 @ 1.4 GHz / VideoCore IV | n/s (≤800×600 advised) | **JKA: drops to 30s, low 20s in open areas**; indoor = "better moments" | Everything on low; single core used | JKHub — https://jkhub.org/forums/topic/11031-any-way-to-get-better-frame-rate-on-a-raspberry-pi-3b/ |
| 3 | Pandora GLES1 (ptitSeb) | **OpenPandora 1 GHz** — 1× Cortex-A8 @ 1 GHz / SGX530 | 800×480 | **No fps number.** "Quite playable" at medium geometry, medium 32-bit textures, dynamic light ON, detailed shadows; **stutter when many guys attack**; slow in large open rooms / >5–6 active NPCs | Porter's own release threads | https://pyra-handheld.com/boards/threads/jedi-knight-ii-jedi-outcast.71732/ (+ JKA thread) |
| 4 | Pandora GLES1 | **OpenPandora CC** — A8 @ 600 MHz, 256 MB | 800×480 | No fps number. Porter-mandated: **low textures, 16-bit** (memory constraint) | Porter guidance | Same |
| 5 | JAVITA / JK2VITA (native sceGxm) | **PS Vita** — 4× Cortex-A9 @ 444 MHz stock / **500 MHz OC for porter's measurements** / SGX543MP4+ | 960×544 | **No fps number published.** Presentation vsync-locked @ 60 Hz; v1.0: rates "substantially higher and steadier than 0.9.1" (OC unit; stock lower). Debrief load **~24 s → ~2.5 s** | Shipping defaults §3.3 (picmip 1, VBO world, threaded) | https://github.com/NDRWhun/JAVITA · https://www.gamebrew.org/wiki/JAVITA · https://www.gamebrew.org/wiki/JK2VITA |
| 6 | JKXR (Team-Beef) | **Quest 2** — Snapdragon XR2 (865-class) / Adreno 650 | ~1832×1920/eye stereo | **Default refresh 72 Hz, changeable on the fly.** No measured fps published | VR; refresh default ≠ benchmark | Team Beef v1.0.1 notes (via Patreon mirror) |
| 7 | OpenJK Android (community/Beloko-derived) | **Snapdragon 665 floor** (catalogue) — 4× A73 @ 2.0 GHz / Adreno 610 | n/s | **No fps number.** Status: "Verified Playable" | Catalogue floor, not a benchmark | https://droidports.com/port-types/source-port/ |
| 8 | JK3 Touch (Beloko, 2013) | "Dual core device" (porter's minimum) | n/s | No fps number. "Some slow down areas, but well playable"; **high texture mode crashes (VRAM overflow)** | Commercial-era spec | http://www.beloko.com/?page=game_jk3 |
| 9 | idTech4A++ OpenJK 1.0.1.1 (GLES 1.1) | armv7-a / arm64 Android, unspecified | n/s | **None found — no device-named performance report exists publicly** | Shipping, CI-built for armv7 | https://github.com/glKarin/com.n0n3m4.diii4a |
| 10 | Upstream OpenJK on Pi 2 (desktop GL) | Pi 2 / VC IV | n/s | No fps number. "Wasn't too bad" on low; **large maps (kor2) can crash on load** | Experimental Mesa GL driver | JKHub — https://jkhub.org/profile/1641-brucejohnjenner/content/?type=forums_topic_post |
| 11 | Aspyr Switch (commercial, closed) | Switch — 4× A57 @ 1.02 GHz / Maxwell | n/s | No fps number. Reviewer: "runs very well, few FPS stutters in busy action" | Not homebrew; context only | Cubed3 review |

**Meta-finding:** the ecosystem's performance culture is porter-qualitative. The two quantified datapoints (#1, #2) agree with each other and with the qualitative ones (#3): **JK2 is comfortable at ~60 on ~900 MHz-class ARM in ordinary content; JKA is a 20–30 fps game on the same hardware; crowds and open areas are the cliff in both.** That JK2>JKA gap (JKA's larger levels/effects load) recurs everywhere it is mentioned.

---

## 6. Scaling analysis — from those devices to ARM11 @ 804 MHz + PICA200

> **⚠ ENGINEERING INFERENCE — everything in this section is reasoned extrapolation, NOT measurement. No OpenJK build has ever run on a 3DS. Treat bands as planning priors for the Phase-0 spikes, which exist precisely to replace them.**

### 6.1 The comparator table

| Device | CPU (relevant core) | IPC character | NEON | GPU character | Pixels | RAM |
|---|---|---|---|---|---|---|
| **New 3DS (target)** | ARM11 @ 804 MHz | In-order, single-issue-ish, VFPv2 | **No** | Fixed-function, GLES1.1-class, ~6.4 GB/s shared | 400×240 (×2 stereo) | 176 MB |
| OpenPandora 1 GHz | Cortex-A8 @ 1.0 GHz | In-order, dual-issue | Yes | SGX530, GLES1.1, TBDR | 800×480 = **4.0×** | 512 MB |
| Raspberry Pi 2 | Cortex-A7 @ 900 MHz | In-order, dual-issue | Yes | VideoCore IV (weak, driver-bound) | ~800×600 class | 1 GB |
| PS Vita | Cortex-A9 @ 444–500 MHz | **Out-of-order** | Yes | SGX543MP4+, programmable, TBDR | 960×544 = **5.4×** | 512+128 MB |
| Snapdragon 665 | Cortex-A73 @ 2.0 GHz | Out-of-order, wide | Yes | Adreno 610, programmable | phone-class | 3 GB+ |

### 6.2 What scales, what doesn't

- **CPU single-thread (the binding constraint).** OpenJK's game logic is effectively single-threaded in every port except JAVITA's (which threaded *render, skinning and audio* — never the game logic itself). Per-clock, an ARM11 core is the weakest core in the table: in-order like A7/A8 but narrower, no NEON for Ghoul2 bone maths, VFPv2 only. Against the Pi 2 datapoint (A7 @ 900 MHz → JKA 20–30), the ARM11 @ 804 has ~0.9× the clock and lower IPC — **a naive single-core 3DS build plausibly lands *below* the Pi 2's JKA band in identical content.** The two things that rescue it are both in the plan and both proven by JAVITA: (i) the Pi 2 number was achieved with skinning and rendering *on* the game thread's budget in the old code — moving skinning to a worker core and rendering to a render thread removes whole line items from the critical core; (ii) the 3DS has **four** cores and JAVITA shows the split is worth building (its qualitative jump 0.9.1→1.0 was attributed to exactly this re-architecture + batching). **Inference: locked-30 JKA is a credible target with the full JAVITA playbook applied; locked-30 *without* threading/skinning offload is not, on this evidence.**
- **The crowd cliff is CPU, and it is the #1 risk — confirmed on three independent hardware lines** (Pandora >5–6 NPCs; Pi 2 "many enemies" 60→20–30; Pi 3B+ open-area drops). Ghoul2 + NPC AI + ICARUS do not scale with resolution or GPU. Mitigations with shipping precedent: skinning offload (JAVITA), crowd LOD (JK2VITA's `r_ghoul2CrowdLod`), AI/effects discipline. None of the precedents *eliminated* the cliff; all of them moved it. Spike B remains the truth-teller, and the precedents say to expect it to bind before the renderer does.
- **GPU / fixed-function.** PICA200 is the only fixed-function GPU in the set — every other precedent had at least GLES1.1-with-extensions on a TBDR part, and Vita/Quest had full programmability. But the *work* shrinks faster than the GPU does: 400×240 is **¼ the Pandora's pixels and ~1/5.4 the Vita's**, and the vanilla renderer's shader-script stages (typically 1–3) map onto PICA TEV stages conceptually the same way ptitSeb mapped them onto SGX530 GLES1.1 — his multi-build GLES optimisation history (shadows, sprites, weather) is the best available map of *where* the translation tax concentrates. **Inference: mono GPU load is the *least* worrying axis; stereo doubles draw submission on the weakest per-core CPU in the table, which is a CPU cost wearing a GPU costume — another reason the plan's mono-first/stereo-as-reward ordering is right.**
- **Bandwidth.** ~6.4 GB/s shared is below every comparator. The precedents' universal answers — compressed textures cached (Vita DXT), picmip floor, 16-bit textures (Pandora), atlased lightmaps, resident world VBOs — are all, at bottom, bandwidth/transfer-avoidance measures. On 3DS they are not optimisations; they are the design. Texture policy (Spike C) is therefore also a *frame-rate* spike, not only a RAM spike.
- **RAM.** 176 MB is less than every precedent device (Pandora CC's 256 MB already forced low/16-bit textures; Beloko's high-texture mode OOM-crashed on phones with far more). JAVITA's retrofitted memory discipline (reserved map-load regions, drop-old-textures, stock 25 MB sound pool) shows the shape of the surgery. **Inference: 176 MB mode + halved textures is not a contingency on 3DS, it is the expected shipping configuration; full-res textures (the plan's Spike C PASS line) would make the 3DS port *better-provisioned than every precedent port managed* — treat that PASS band as optimistic and the STOP band as the likely landing zone.**
- **JK2 vs JKA asymmetry scales too.** Every datapoint ranks JK2 faster than JKA on identical hardware (Pi 2: ~60 vs 20–30). The plan's JKA-first order is justified on source-stability grounds, but the precedents say plainly: **JK2 is the easier performance port.** If Phase 0's JKA numbers land in STOP, JK2's numbers on the same build are the natural tiebreaker evidence — its levels are the lighter load.

---

## 7. Gyro + touch learnings that transfer to the 3DS plan

Evidence base, honestly stated: **Beloko's published spec has no gyro; the current Android builds' gyro is catalogue-attested but implementation-undocumented (§2.2); JAVITA has no gyro (Vita's gyro is unused — it substitutes aim assist + rear touch); the only *designed-and-reviewed* gyro in a JK port is Aspyr's commercial Switch implementation.** The learnings below separate what is sourced from what is synthesis.

**Sourced:**

1. **Gyro's proven role in JK is fine-aim for ranged weapons, layered on stick look — not primary look, and not saber.** Aspyr marketed gyro aiming for both Switch games; reviewers: *"extremely useful for fine-aiming when using a ranged weapon"* (Cubed3), *"fine-tune your aim while jumping through the air"* (Heritage retrospective). This validates the 3DS plan's existing shape (gyro active in blaster aim mode, §3.2 of the plan) against a shipped, reviewed implementation of these exact games. No precedent uses gyro for saber control (JKXR's motion saber is a VR-controller feature, a different input class entirely).
2. **Aim assist is the other half of the stick-aim answer, and JAVITA specifies it completely** — the only fully-documented aim-assist in any JK port: on by default (`g_aimAssist 1`); when an enemy is near the crosshair it *pulls the view toward them* (`g_aimAssistPull`, default **3**, tested values 1.5/3/5) and *scales look speed down* near target (`g_aimAssistSpeed`, default **0.5**, tested 0.7/0.5/0.35). Both JK2VITA and JAVITA ship it, JK2VITA initially default-off and **flipped to default-on in v1.0.1** — a porter changing the default after playtesting is the strongest signal in this section: stick-only aim in JK2's blaster opening *needed* it. The 3DS plan's §5.3 blaster-feel checklist should budget for an equivalent assist, tuned on Kejim, whether or not gyro ships.
3. **Touch selection beats touch aiming.** Beloko's durable design (2013, still the Android template): analogue stick to move, *choice* of drag-look ("Mouse mode") or stick-look ("Joystick mode"), everything else as repositionable buttons + a weapon wheel + F-key quick binds. JAVITA independently converged on the same division for the Vita's touch surfaces: **front touch = menus only (drag cursor, tap click); rear touch = four corner zones for *commands*** (zoom, run, secondary Force, and a hold-modifier) — **with a cross-shaped central dead band explicitly to ignore gripping fingers**, and a cvar to disable it all (`vita_rearTouch 0`). Two ports, a decade apart, same conclusion: **touch surfaces are for selection/commands; look stays on sticks (+gyro fine-aim).** This is exactly the 3DS plan's bottom-screen Force-palette design — the precedents endorse it and add one refinement: JAVITA's **hold-modifier combo layer** (rear-top-left + button = second bank of Force powers/inventory) is a proven solution to JK's button-count problem that the 3DS plan currently solves with touch-palette assignment instead; the two compose (palette assigns, modifier fires), and the modifier pattern is worth stealing for the powers that must be *instant* in combat (Push/Pull/Heal/Speed are JAVITA's combo bank — not coincidentally the four reaction powers).
4. **Deadzone/grip rejection is a first-class feature, not polish.** JAVITA's rear-panel dead band exists because a held handheld is gripped across its sensors — the direct analogue for 3DS gyro is **drift/grip-motion rejection**: gyro aim needs a deadzone + recentering story or it will wander in exactly the blaster sections it exists to help. (The deadzone *principle* is sourced from JAVITA's touch design; its application to gyro is synthesis — flagged as such. No JK port documents a gyro deadzone value; none is quoted here.)

**Synthesis for the 3DS scheme (labelled design inference, from the above):** C-Stick coarse look + gyro fine-aim *only while in blaster aim mode* (Aspyr's proven scope), aim assist with JAVITA's two-parameter shape (pull + near-target slowdown) as the always-available stick aid, bottom-screen touch reserved for palette/inventory (Beloko/JAVITA consensus), and a hold-modifier (ZL, already the plan's second Force slot) doubling as the instant-power bank (JAVITA combo pattern). Every element has a shipped precedent in this codebase; the combination is new but no component is speculative.

---

## 8. Corrections & updates to the audit (for the coordinator)

1. **Audit §1.4/§7 (Vita): superseded.** "A PS Vita candidate-ports tracker entry… records the Android port" was the whole Vita evidence at audit time. As of this stream: **JAVITA (JKA SP+MP, v1.1.0) and JK2VITA (JK2 SP, v1.0.1) ship on Vita with a native sceGxm backend** — the strongest small-ARM precedent in the dossier, and a complete worked example of the renderer/threading/texture playbook. The audit's verdict ("lowest foundation risk") is *strengthened*; its §1.4 should be rewritten.
2. **Audit §7 (upstream GLES): settled, negative.** No GLES renderer was ever merged upstream; current master has none (§4.3, local-clone verified). The 2016 changelog mention did not survive into the tree.
3. **Audit §1.4 (idTech4A++): confirmed and pinned.** OpenJK **1.0.1.1**, **GLES 1.1** for both games, armv7-a still CI-built in the current release.
4. **Audit §1.3 (JKXR): confirmed, with the one hard number added** — default 72 Hz refresh on Quest.
5. **New precedent the audit did not cite: ptitSeb's Pandora GLES1 ports (2013)** — the lowest-spec shipping JK ports and the source of the Pi GLES line; their crowd/OpenAL findings independently corroborate the audit's Spike B and audio concerns.
6. **StaticJK caution:** cited in vitaGL's project list as a Vita JK port; its repo is an **Emscripten/WASM** port with no releases. Do not cite it as Vita evidence.

## 9. What remains UNVERIFIED / absent (explicit)

- Any fps number for OpenJK on Android (any line, any device), on Quest/JKXR (measured, as opposed to refresh default), or on Vita (JAVITA/JK2VITA). **None exist publicly as of Dec 3, 2026.**
- Gyro implementation details (mapping, sensitivity, deadzone, toggle) in the current Android OpenJK builds — the code lives in `emileb/OpenGames`' JNI tree; not code-read in this stream (clone incomplete + execution-risk flag, §1). Recommended follow-up: a clean, approved local read of that tree and of JAVITA's `src/rd-gxm/`.
- JKXR renderer internals beyond "vanilla renderer on mobile GLES in OpenXR."
- Any Pi 4 / Pi Zero / Pi 5 OpenJK performance data; any Switch *homebrew* JK port (none found — negative result, searches stated in §1/§3.2).
- Whether Rinnegatamante's StaticJK ever produced a Vita build (repo says browser; listing says Vita).

## Sources (load-bearing)

- glKarin idTech4A++ README (OpenJK 1.0.1.1, GLES 1.1, arm64+armv7-a): https://raw.githubusercontent.com/glKarin/com.n0n3m4.diii4a/master/README.md · repo: https://github.com/glKarin/com.n0n3m4.diii4a
- Beloko JK3 Touch (features, texture crash, dual-core minimum): http://www.beloko.com/?page=game_jk3 · OpenGames source location: https://jkhub.org/forums/topic/10966-android-enhancement/
- JKXR: https://github.com/Team-Beef-Studios/JKXR · 72 Hz default: Team Beef v1.0.1 notes via https://artiststrend.com/post/YzIwMWFiLTE4Mzg1NjU5/patreon/teambeef
- droidports (Verified Playable, Snapdragon 665, Gyro): https://droidports.com/port-types/source-port/
- JAVITA: https://github.com/NDRWhun/JAVITA · https://www.gamebrew.org/wiki/JAVITA · https://store.brewology.com/vita/javita/
- JK2VITA: https://www.gamebrew.org/wiki/JK2VITA
- Vita candidate tracker #108 (ARMv7, GLES 1): https://github.com/Rinnegatamante/Android2Vita-Candidate-Ports-List/issues/108
- StaticJK (Emscripten, Regal/GLES→WebGL): https://github.com/Rinnegatamante/StaticJK
- ptitSeb Pandora JK2/JKA (GLES1, NEON, crowd/OpenAL verdicts): https://pyra-handheld.com/boards/threads/jedi-knight-ii-jedi-outcast.71732/ · https://pyra-handheld.com/boards/posts/1227840/
- Pi 2 fps (Henrik): https://forums.raspberrypi.com/viewtopic.php?t=50021&start=50 · Pi 3B+ fps: https://jkhub.org/forums/topic/11031-any-way-to-get-better-frame-rate-on-a-raspberry-pi-3b/ · Pi desktop-GL build/GLES quote: https://jkhub.org/forums/topic/7520-openjk-on-raspberry-pi/
- Upstream OpenJK (no GLES; rd-vanilla + rd-rend2 only): local clone of https://github.com/JACoders/OpenJK, Dec 3 2026 (see §1)
- Aspyr Switch gyro: https://www.starwars.com/news/jedi-knight-ii-jedi-outcast-and-jedi-knight-jedi-academy-coming-to-nintendo-switch · review: http://www.cubed3.com/review/5870/1/star-wars-jedi-knight-jedi-academy-nintendo-switch.html
