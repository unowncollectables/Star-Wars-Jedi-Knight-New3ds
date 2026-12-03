# Stream 2 — The ioQuake3DS Teardown

**Subject:** `masterfeizz/ioQuake3DS` — the only id Tech 3-family engine ever shipped on the
New 3DS, and the key precedent for a Jedi Academy / Jedi Outcast (OpenJK) port.
**Method:** the actual repository was cloned and its 3DS-specific code read file by file
(see `downloads/stream2/SOURCES.md`). OpenJK's SP renderer-interface header was read in
full for the §6 comparison. Performance claims were hunted across the repo, the GitHub
release pages, GameBrew, and the GBAtemp release threads.
**Labels:** VERIFIED = seen in code or at the primary source. CLAIMED = someone's
statement, not independently confirmed. UNVERIFIED = could not be established.

---

## 0. The headline correction to the plan

The full plan (§1.2) hopes to study ioQuake3DS's *"citro3d renderer backend structure —
how a GL 1.x fixed-function call stream is mapped onto citro3d state."* **That artefact
does not exist.** VERIFIED from the code:

- ioQuake3DS contains **no citro3d renderer backend at all**. Its renderer is ioquake3's
  stock `renderergl1`, essentially unmodified in structure (same files, same front/back-end
  split, same shader-stage machinery).
- What masterfeizz actually built is one layer lower: **picaGL**, a separate library
  (his own repo, `masterfeizz/picaGL`) that implements the OpenGL 1.x API itself on top
  of the PICA200, plus a thin 3DS platform layer (`code/ctr/`) inside ioQuake3DS that
  implements ioquake3's existing `GLimp_*` platform seam.
- The build links it directly: `Makefile` has `LIBS := … -lpicaGL -lctru -lm` and
  `LIBDIRS := $(CTRULIB) $(DEVKITPRO)/portlibs/3ds $(DEVKITPRO)/picaGL`.

So the transferable artefact is not "a renderer backend to adapt" — it is **a GL
implementation that lets an unmodified GL1 renderer run**, plus the platform glue around
it. That is simultaneously *less* than the plan hoped (no worked example of rd-vanilla →
citro3d/TEV translation to copy) and *more* (if picaGL is good enough for OpenJK's
rd-vanilla, the Spike A translation problem largely evaporates and is replaced by a
"does picaGL cover rd-vanilla's GL usage, and how fast is it" problem — a much cheaper
question). §6 prices both readings.

A second correction: the plan describes ioQuake3DS's threaded rendering as a design to
study for "which work runs on which core, how the command stream crosses cores." In fact
the split is **ioquake3's own stock SMP design** (front end builds a render-command
buffer; back end executes it), dating to the original Q3 engine. masterfeizz's
contribution is only the ~80 lines of libctru glue that spawn the thread and pass the
buffer across cores (§2). The design precedent is id's, the 3DS mechanics are his.

---

## 1. Renderer retarget

### 1.1 The stack, as built (VERIFIED)

```
OpenJK-analogue layer:   ioquake3 renderergl1  (tr_*.c, unmodified architecture)
                              │  qgl* calls (GL 1.x + ARB_multitexture)
Platform seam:           code/ctr/ctr_glimp.c  (GLimp_Init / EndFrame / SMP glue)
                              │  #include <GL/picaGL.h>; pglInitEx(), pglSwapBuffersEx()
GL implementation:       picaGL (external lib, masterfeizz)  →  citro3d / PICA200
```

- `code/ctr/ctr_glimp.c` `GLimp_Init()` calls `pglInitEx(0x040000, 0x100000)` (command-
  buffer / linear-heap sizes for picaGL) and then hard-codes the GL configuration the
  renderer is allowed to believe in (see §1.3).
- `GLimp_EndFrame()` is a single call: `pglSwapBuffersEx(true, false)`.
- The renderer itself was **not** retargeted file-by-file. Files read in full or in part
  for this chapter (`tr_init.c`, `tr_cmds.c`, `tr_backend.c`, `tr_shade.c`, `tr_image.c`)
  are the stock ioquake3 GL1 renderer, including its two-texture-unit multitexture path
  (`GL_SelectTexture()` in `tr_backend.c` hard-errors on any unit > 1 — Q3's renderer
  never uses more than texture + lightmap).

### 1.2 How GL state and Q3 shader scripts reach the PICA200 (VERIFIED at the ioQuake3DS level; picaGL internals UNVERIFIED)

Because the renderer is untouched, **all** of the translation lives inside picaGL:

- Q3 **shader scripts** are parsed and staged by the stock renderer exactly as on PC
  (`tr_shader.c`, `tr_shade.c`): each shader stage becomes a sequence of GL state —
  bind texture (TMU 0 or 1), set `glTexEnv` combine mode, blend function, tcMod/tcGen
  transforms, rgbGen/alphaGen vertex-colour computation done on the CPU in
  `tr_shade_calc.c`. Nothing in ioQuake3DS classifies, collapses, or degrades a shader
  stage. If a stage works, it works because picaGL implements the GL state it uses.
- **Multitexture / lightmaps:** the canonical Q3 world pass (texture × lightmap) is
  expressed by the stock backend as two TMUs with `GL_MODULATE`-family texenv combines
  (`GL_SetDefaultState()` in `tr_init.c` sets unit 1 to `GL_MODULATE`;
  `GL_BindMultitexture()` binds both units). picaGL must therefore map GL texenv
  combines onto the PICA200's TEV combiner stages — that mapping is the entire
  "shader → TEV translation" of this port, and it is *generic GL semantics*, not
  Q3-specific work.
- **Dynamic lights:** handled the stock Q3 way, entirely inside the renderer —
  `tr_light.c` projects dynamic lights onto world/entity geometry and the back end
  draws them as additional additive textured passes (the light is baked into vertex
  data / a projected dlight texture per surface, not hardware per-pixel lighting).
  `r_dynamiclight` defaults to 1 (`tr_init.c`). There is no PICA-lighting-unit usage
  and no dynamic-light cap added by the port; the cost model is "extra draw passes,"
  which is exactly the model that transfers to JK.
- **What picaGL does internally** (how it batches GL begin/end vertex streams, how it
  programmes TEV stages, whether it uses citro3d or raw GPU commands): **UNVERIFIED**
  in this pass. Its repo (`github.com/masterfeizz/picaGL`, created 2019-02-25, 27
  commits) has a one-line README ("# picaGL"), and its source files could not be paged
  through the web view available here. Community characterisation (GBAtemp, secondary):
  "based on GL 1.1 core; a few functions missing but available as ARB extensions;
  missing glIsList and VBOs" — CLAIMED, from a ScummVM-thread discussion, not from the
  source. **This is the single most valuable follow-up read in this stream**: picaGL's
  texenv/vertex-submission code is where Spike A's real precedent lives.

### 1.3 What was cut, stubbed, or capped vs stock Quake III (VERIFIED, all in code)

The cuts are concentrated in `GLimp_Init()`'s hard-coded `glConfig` and a handful of
platform stubs — the renderer *believes* a much smaller machine:

| Item | Stock ioquake3 / Q3 | ioQuake3DS | Source |
|---|---|---|---|
| Resolution | mode table up to 2048×1536 | **400×240 fixed** (`vidWidth/vidHeight` hard-coded; the `r_mode` table is dead code) | `ctr_glimp.c` |
| Max texture size | driver-reported (≥1024 typical) | **256** — every texture is resampled/mipped down to ≤256² at upload | `ctr_glimp.c` |
| Texture compression | S3TC when available | **`TC_NONE`** — textures upload uncompressed (RGBA/RGB per `tr_image.c` internal formats) | `ctr_glimp.c` |
| Stereo (GL) | `glConfig.stereoEnabled` possible | **false, always** — no GL stereo path; see §3 for what "wide" actually is | `ctr_glimp.c` |
| Hardware gamma | supported | **stubbed**: `GLimp_SetGamma()` is an empty function; `deviceSupportsGamma = qfalse` (software gamma tables only) | `code/ctr/ctr_gamma.c` |
| Framebuffer readback | `glReadPixels` used for screenshots/video | **commented out** in `RB_ReadPixels()` and `RB_TakeVideoFrameCmd()` — screenshots/AVI capture produce empty/garbage data; the feature is silently broken, not removed | `tr_init.c` |
| Flares | `r_flares` default 1 in vanilla Q3 lineage | default **0** | `tr_init.c` `R_Register()` |
| Draw sun | — | `r_drawSun` default **0** | `tr_init.c` |
| VM | x86 JIT available upstream | **`-DNO_VM_COMPILED`** — QVM bytecode runs **interpreted only** (`vm_interpreted.c` is the only VM backend in the Makefile's COMMON_SOURCES); native DLL loading is unimplemented (`Sys_LoadDll`/`Sys_LoadGameDll` print "not implemented" and return NULL) | `Makefile`; `code/ctr/ctr_main.c` |
| IPv6 / multicast | supported upstream | IPv4 only in practice; `NET_JoinMulticast6`/`NET_LeaveMulticast6` are stubs marked `//STUBBED` | `code/ctr/ctr_net.c` |
| Dynamic linking of renderer/game | optional upstream | none — everything is statically linked into one binary | `Makefile` source lists |

Notably **not** cut: the full shader-script system, lightmaps, dynamic lights, fog,
skybox, curves (Bézier patches), MD3 + IQM models, marks, shadows (blob/stencil paths
present in `tr_shadows.c`), the console, demos, and the full netcode with online play
(§5). The port's strategy is visible in the table: **keep the renderer whole, shrink
what it's told about the machine.** Texture discipline is enforced by exactly two
numbers — 256 max dimension and `r_picmip` default 1 (halving) — not by any format
conversion. There is **no ETC1 or any PICA-native compressed-format path anywhere** in
the port (VERIFIED by `TC_NONE` + the stock `tr_image.c` upload path).

### 1.4 Memory shape the renderer runs in (VERIFIED)

- RSF (`cia.rsf`): New 3DS `SystemModeExt: 178MB`, `CpuSpeed: 804MHz`,
  `EnableL2Cache: true`, `CanAccessCore2: true`, Old-3DS `SystemMode: 80MB`.
  (Note for the plan: the RSF value is **178 MB**, not the 176 MB figure used in the
  plan's §6.2 — same APPMEMTYPE family, different rounding in the RSF template.)
- `code/ctr/ctr_heap.c` overrides libctru's heap setup: app heap capped at 96 MB,
  linear heap 8 MB if >80 MB remains (else 4 MB), remainder to linear.
- `Sys_CalcMemSizes()` (`ctr_main.c`) sizes the engine from the actual heap:
  heap >88 MB → **hunk 52 MB, zone 26 MB, sound 6 MB**; mid tier 50/24/4; low tier
  26/10/4. These are the real, shipped Q3-on-New-3DS memory numbers — a useful
  calibration point for Spike C: Q3A's biggest levels live in a 52 MB hunk.

---

## 2. Threading model (VERIFIED from code)

- **Split:** ioquake3's stock SMP renderer design. The front end (main thread) builds a
  render-command list into a double-buffered `backEndData[2]` (`tr.smpFrame`);
  `R_IssueRenderCommands()` (`tr_cmds.c`) appends `RC_END_OF_LIST`, then either
  executes inline or hands the buffer to the render thread via `GLimp_WakeRenderer()`.
  `RB_RenderThread()` (stock) loops on `GLimp_RendererSleep()`, executes the command
  list (all actual GL/picaGL calls), and sleeps again.
- **3DS mechanics** (`ctr_glimp.c`, the whole SMP section is ~80 lines): two
  `LightEvent`s (`renderCommandsEvent`, `renderActiveEvent`, both `RESET_ONESHOT`).
  `GLimp_WakeRenderer(data)` stores the pointer in a static, signals Commands, and
  **waits on Active** — i.e. the hand-off is a rendezvous: the front end blocks until
  the render thread has *picked up* the buffer (not until it has finished it).
  Completion-waiting is effectively elided: `GLimp_FrontEndSleep()`'s body is
  **commented out** (the `renderCompletedEvent` and its wait/signal are all in
  comments), so frame pacing/sync falls out of the double-buffer structure and
  `pglSwapBuffersEx(true, …)` vsync rather than an explicit completion event. This is
  a racier, simpler sync scheme than stock ioquake3's SDL version — worth knowing
  before copying it.
- **Placement:** `threadCreate(…, priority 0x18, isN3DS ? 2 : 1, …)` — the render
  thread is created on **core 2 on New 3DS** (core 1 otherwise), stack 2 MB
  (3 MB for the OpenArena build). `GLimp_SpawnRenderThread()` returns `qfalse` on
  Old 3DS, so **SMP is New-3DS-only in practice** (matches the v1.2.0 changelog),
  and `r_smp` defaults to 1 (`tr_init.c`).
- **Everything else stays on the main core:** game logic, cgame, sound mixing (§5),
  networking, file I/O. There is no audio thread, no streaming thread. The quad core
  is used as: core 0 = everything, core 2 = renderer back end, cores 1/3 = idle
  (core 1 gets the render thread only in the Old-3DS fallback that then refuses to
  spawn it).
- **What it bought:** **no numbers exist** — not in code comments, not in the README,
  not in the release notes. The v1.2.0 notes say only "Multi-threaded rendering
  (N3DS only)"; masterfeizz's GBAtemp announcement says "Basically runs and looks
  better now" (CLAIMED, qualitative). Any ms figure for the JK plan's frame budget
  that cites ioQuake3DS as its source is unsupported; the split's value for JK is
  *existence proof + working glue code*, not a measured delta. (See §4.)

---

## 3. 800px wide mode (VERIFIED from code; cost UNMEASURED)

- Implementation is three lines of substance: in `main()` (`ctr_main.c`),
  `if (isN3DS) { gfxInit(GSP_BGR8_OES, GSP_RGB565_OES, false); gfxSetWide(true); }`.
  `gfxSetWide(true)` is the libctru call that puts the top screen into the 800×240
  framebuffer arrangement. There is **no renderer-side wide code at all** — no
  viewport change, no second view, no interaxial anything. `glConfig` still reports
  400×240 and `stereoEnabled = qfalse`.
- What the player gets is therefore **wide mono**: the GPU renders the same 400×240
  image and the wide framebuffer presents it across the panel's full 800-pixel width
  (the standard 3DS "wide mode" — 2× horizontal pixel density for the *display*, used
  by several ports to soften the image / use the panel fully), **not** a stereoscopic
  pair and not an 800-wide render.
- **Relevance to JK, stated plainly:** the plan (§1.2, item 3) says wide mode "proves
  the engine family can drive the 800×240 framebuffer arrangement the 3DS uses for
  stereo/wide modes." Half of that survives scrutiny: it proves the *framebuffer can
  be put in 800-wide arrangement under this engine with no renderer changes*. It
  proves **nothing about stereo cost or stereo rendering** — ioQuake3DS never renders
  a second eye, never sets a stereo separation, and its GL config explicitly disables
  stereo. Spike/Phase-2 stereo planning (§4.4 of the plan) gets **zero** cost evidence
  from this port. Cost of wide mode itself: UNMEASURED anywhere (no fps delta
  published; §4).

---

## 4. Measured performance — the honest inventory

**Bottom line first: there are no published FPS or frame-time numbers for ioQuake3DS.
None.** Searched: the repo README and full tree (no benchmark figures; the README in
the repo is the *upstream ioquake3 README*, which contains no 3DS-specific text at
all — VERIFIED by reading it), the GitHub release pages (v1.2.0 notes quoted in full
below), the GameBrew page (full text), the GBAtemp release thread, and targeted web
searches for fps/benchmark/timedemo figures. What exists is:

| Source | What it actually says | Class |
|---|---|---|
| GitHub release v1.2.0 (2022-10-30) | "Multi-threaded rendering (N3DS only) · 800px (Wide) mode support (N3DS only)" + O3DS warning. No numbers. | VERIFIED (as the complete release text) |
| GameBrew changelog | Same two bullets for v1.2.0; v1.1.0: OpenArena support, CirclePad input, ghost-audio fix; v1.0.0: "Fixed networking; online multiplayer should now work." No numbers anywhere on the page. | VERIFIED |
| GBAtemp release thread, masterfeizz announcing v1.2.0 | "This update brings threaded rendering and 800px wide mode support (both N3DS only). Basically runs and looks better now." | CLAIMED (developer's own qualitative claim) |
| GBAtemp user reports (v1.x) | "running so fluidly"; "the frame rate was quite impressive bearing in mind how much was going on" (Temple of Retribution FFA, 5 bots mentioned in another post); "This runs so much better than expected." No poster gives a number, a map+settings pair, or a timedemo result. | CLAIMED (anecdote) |
| Code | `r_speeds` / performance counters exist (stock), and `Sys_LowPhysicalMemory()` is hard-coded `qtrue` with a `//TODO` — no benchmark harness, no logged figures in the tree. | VERIFIED |

**Consequence for the JK plan:** any sentence of the form "ioQuake3DS runs Q3A at
X fps on New 3DS" is currently unsourced, including in our own audit's softer phrasing
("playably"). The defensible statement is: *the port is complete, maintained through
three releases over 2019–2022, plays full online matches per multiple independent user
reports, and its developer considered threaded rendering + wide mode worth shipping as
the headline of its final release.* The JK project's own Spike A remains the first
actual measurement of this engine family on this hardware that anyone will have
published. Plan budgets (§6.3) must not cite ioQuake3DS for any ms figure.

(One adjacent hard number does exist in the family: ctrQuake v0.6's changelog credits
"small performance increase (3-5 FPS on O3DS)" — a delta with no baseline, for Quake 1,
software-rendered. §7.)

---

## 5. Input, audio, data, frontend (VERIFIED from code unless noted)

### Input (`code/ctr/ctr_input.c`)

- **Circle Pad** and **C-Stick** are both read every frame (`hidCircleRead`,
  `hidCstickRead`), run through a shared radial dead-zone/rescale (`RescaleAnalog`,
  dead zone 25, max 180), and injected as Q3 joystick-axis events. Which stick is
  "move" and which is "look" is **swappable via the stock `in_joystick` cvar**: with
  joystick input on, Circle Pad → axes 2/3 and C-Stick → axes 0/1; with it off they
  exchange roles (this is the "CirclePad aiming can be toggled by disabling joystick
  input" feature in the v1.1.0 changelog). In menus, the Circle Pad emulates the
  mouse.
- **Buttons:** a fixed 14-entry table maps 3DS buttons to Q3 `K_AUX*` keys
  (A/B/X/Y → AUX1–4, L/R → AUX5/6, ZL/ZR → AUX7/8, D-pad → arrows, Select → Escape,
  Start → Enter); actual game actions are then bound to those AUX keys in the user's
  Q3 config, as on PC.
- **Touch:** the bottom screen shows a bitmap overlay (`touchOverlay.bin`, drawn by
  `DrawSubscreen()` into the bottom framebuffer). The top strip (y 1–42) is three
  80px-wide touch buttons (AUX9+); touch-drag elsewhere emits relative mouse movement;
  tapping the centre-bottom zone toggles a full **on-screen QWERTY keyboard**
  (`keyboardOverlay.bin`) for console/chat text entry. This — not a frontend menu —
  is the port's entire touch story.
- **Gyro: none.** No gyro/motion API is called anywhere in the input code (VERIFIED
  by reading `ctr_input.c` in full; there is no `hidGyroRead` or equivalent). The
  plan's gyro-aim design for JK has no precedent in this port — its precedent remains
  the Android ports, as the audit already had it.

### Audio (`code/ctr/ctr_snd.c`) — the plan should note this carefully

- The backend is Q3's **software mixer** (`snd_dma.c`/`snd_mix.c`, stock) writing into
  **one single NDSP channel** (channel 0): stereo PCM16 at **22,050 Hz**, one looping
  wave buffer of 4,096 samples, `NDSP_INTERP_LINEAR`. `SNDDMA_Submit()` just flushes
  the data cache; NDSP is used as a dumb DMA pipe.
- So: **no per-voice NDSP allocation, no hardware voice management, no separate music
  path.** All Q3 sounds + music are mixed on the main CPU core by the engine's own
  mixer into that one stream. Music is Ogg Vorbis (`USE_CODEC_VORBIS`, linked against
  Tremor `-lvorbisidec` per the Makefile) decoded by the stock codec layer into the
  same mix.
- **Transfer value for JK:** this *validates the cheap option*. The JK plan (§3.4)
  designs a 24-voice NDSP allocator; ioQuake3DS proves the opposite design — one
  channel + the engine's existing software mixer — was sufficient for a shipping,
  well-regarded port of a same-family engine, at a 6 MB sound-memory budget
  (§1.4). OpenJK's SP audio is OpenAL-shaped rather than Q3-DMA-shaped, so the cheap
  option isn't free for JK either; but "NDSP voice allocation is required" is a claim
  this precedent does *not* support. The honest statement: both shapes are unproven
  for JK's MP3-music + voiceover load; ioQuake3DS proves the single-stream shape for
  Q3-class loads.

### Data & packaging (VERIFIED)

- Install (v1.2.0 release text): "Extract `quake3_data.zip` to the root of your SD
  card. Install `Quake3DS.cia` and launch it." OpenArena is a second, parallel CIA
  (`Makefile.oa`, `cia_oa.rsf`, `banner_oa.bnr`) with its own data zip — the
  two-games/two-CIAs/one-codebase pattern the JK plan wants, already executed here.
- In code: `DEFAULT_BASEDIR` is compiled in as **`sdmc:/ioq3`** (Makefile), the
  binary creates that directory at boot, and the stock Q3 VFS reads the user's
  `.pk3`s from it (baseq3 / missionpack layout inside). Configs, saves, screenshots
  and `crashlog.txt` all live under that same SD tree via the stock fs_homepath
  mechanics. GameBrew lists the licence as "Mixed" (the tree mixes GPL engine code
  with id's QIIIA-source-licence game code — see §6).
- CIA identity: title "Quake3DS", product code `CTR-P-QUAKE3`, unique ID `0xFF126`
  (`cia.rsf`). No RomFS payload — the CIA is code-only; all data is external on SD.
  This is exactly Nate's patch-builder shape.

### Frontend

- There is **no custom frontend**: no launcher, no game-select menu, no settings UI
  beyond Q3's own menus (rendered by the engine onto the top screen, mouse-emulated
  by Circle Pad / touch). Boot goes straight into the engine; errors drop to a
  bottom-screen console + "press Start" (`Sys_Error()` in `ctr_main.c`). The bottom
  screen in normal play is the touch overlay (§5 Input), not a HUD/status display.

---

## 6. Reusability verdict for a JK port

### 6.1 Licence (VERIFIED)

- ioQuake3DS ships `COPYING.txt` = **GPL-2.0** (read in full), inherited from
  ioquake3/Q3. OpenJK is **GPL-2.0** (GitHub repo metadata + its `LICENSE.txt`;
  README: "licensed under GPLv2"). The two are licence-compatible; borrowing
  ioQuake3DS code into an OpenJK-based port is legal with the usual GPL source +
  notice obligations. GameBrew's "Mixed" label refers to the Q3 *game-module* code's
  dual-licence history inside the tree, not to the 3DS platform code, which carries
  the standard id GPL header in every `code/ctr/*.c` file read.
- **picaGL's licence: UNVERIFIED** in this pass (its repo has no licence file visible
  in the root listing read — root contains only `Makefile`, `README.md`, `.gitignore`,
  `include/`, `source/`). This must be checked before any JK build links it: if
  picaGL is unlicensed, "all rights reserved" is the default and the JK port could
  not redistribute it. **Flagged as a gating check, not a detail.**

### 6.2 The interface comparison (VERIFIED — both headers read in full)

| | ioquake3 (`code/renderercommon/tr_public.h`) | OpenJK SP (`code/rd-common/tr_public.h`) |
|---|---|---|
| `REF_API_VERSION` | **8** | **18** |
| Language at the seam | pure C structs | **C++**: `refexport_t` contains C++ class references (`IGhoul2InfoArray &`, `CGhoul2Info_v &` parameters) |
| `refexport_t` size | ~35 entries | **~150+ entries** |
| Scene core | `ClearScene/AddRefEntityToScene/AddPolyToScene/AddLightToScene/RenderScene` — present in both, near-identical signatures | same core, plus JK additions (below) |
| Ghoul2 | **absent entirely** | **~80 `G2API_*` entries inside `refexport_t` itself** (AddBolt, SetBoneAnim, CollisionDetect, ragdoll, gore hooks), plus `TheGhoul2InfoArray()` |
| Weather/world FX | absent | present in the interface: `GetWindVector`, `IsOutside`, `AddWeatherZone`, `GetChanceOfSaberFizz`, fog setters, `WorldEffectCommand` |
| Other JK-only exports | — | `RegisterMedia_LevelLoadEnd`, `GetAnimationCFG`, `DrawRotatePic(2)`, dissolve in/out, distortion pointers, font metrics/draw functions, `GetScreenShot` (save-game thumbnails), `R_ClearStuffToStopGhoul2CrashingThings` |
| `refimport_t` divergences | Cvar/FS/Hunk in Q3 shapes | adds **`SV_Trace` with Ghoul2 collision types**, `GetG2VertSpaceServer`, a saved-game object pointer (`ojk::ISavedGame*`), persistent-data store, and a **`WIN_*` window abstraction** (`WIN_Init/WIN_Present/GL_GetProcAddress`) in place of ioquake3's `GLimp_*` platform functions |

**Conclusion:** ioQuake3DS's renderer cannot be lifted into OpenJK at the
`refexport_t` seam — the seams are different versions, different languages, and JK's
is roughly 4× wider, with the entire Ghoul2 surface having no counterpart. *But that
was never where ioQuake3DS's reusable code lives.* Its reusable code sits **below**
the renderer seam, at the two places OpenJK also has seams:

### 6.3 Literally reusable (code-level, with credit)

1. **picaGL itself** (subject to the §6.1 licence check). If rd-vanilla's GL usage —
   fixed-function state, two TMUs, vertex arrays, no shaders — is inside picaGL's
   GL 1.1+ARB coverage, then JK's renderer retarget becomes "provide rd-vanilla a
   window/context through its `WIN_*` imports and link picaGL," reusing *both*
   masterfeizz's GL layer *and* the precedent that this exact arrangement ships.
   The risk concentrates in one auditable place: the delta between rd-vanilla's GL
   call set and picaGL's implemented set (the ScummVM thread's "missing glIsList and
   VBOs" note, CLAIMED, is the shape of what to check — rd-vanilla SP uses neither
   display lists nor VBOs in its classic path, which is encouraging but UNVERIFIED
   against the current OpenJK tree).
2. **The `code/ctr/` platform pattern, file by file** — not copy-paste into OpenJK
   (its sys layer differs), but each file is a worked answer to a question the JK
   port must answer anyway: `ctr_glimp.c` (context + SMP glue, §2), `ctr_snd.c`
   (NDSP DMA backend, ~90 lines), `ctr_net.c` (soc:U initialisation with a 0x80000
   socket buffer + BSD-socket net layer — proof and template for UDP on 3DS),
   `ctr_heap.c` (heap carving under the big-memory RSF), `ctr_input.c` (stick
   rescaling, touch overlay, on-screen keyboard), `cia.rsf` (178 MB / 804 MHz /
   core-2 RSF, ready to crib).
3. **The packaging pattern**: code-only CIA + `sdmc:/<dir>` data + parallel CIAs per
   game (§5) — a design reuse, already matching Nate's patch-builder shape.

### 6.4 Concept-only (design reference, no code moves)

- The **threaded-render split**: JK inherits the *idea* (and ioquake3's front/back
  command-buffer design is ancestral to rd-vanilla's own front/back split), but the
  implementation must be written against rd-vanilla's command machinery and
  OpenJK's `WIN_*`/present seam. Budget it as new work informed by ~80 lines of
  precedent, not as a port of those 80 lines. Also note §2's caveat: the precedent's
  sync is deliberately lax (completion event commented out) — copy the shape, not
  the laxness, until JK's frame pacing is measured.
- The **"shrink the machine, not the renderer" strategy** (§1.3): cap texture size,
  picmip, kill readback features — as a *policy* this transfers directly and is
  arguably ioQuake3DS's most valuable lesson for Spike A/C design.
- The **single-channel software-mix audio shape** (§5): a design option with a
  shipping precedent, against the plan's current 24-voice assumption.

### 6.5 Missing entirely for JK (no precedent in ioQuake3DS)

- **Ghoul2**: rendering, skinning, bolt system, per-poly collision — zero presence
  (Q3 has no skeletal system in this renderer; MD3/IQM only). Spike B's subject has
  no donor.
- **ICARUS / SP scripting, NPC AI, save-game system**: Q3A is a multiplayer arena
  game; none of the SP layer exists in this tree.
- **SP-scale levels & the 176/178 MB question**: Q3A ships in 52 MB hunk (§1.4);
  JK's largest-level behaviour is unmeasured by this precedent in either direction.
- **MP3 dynamic music + streamed voiceover**: ioQuake3DS's music is Vorbis into a
  software mix; JK's MP3 explore/combat crossfade system has no analogue here.
- **Stereo rendering**: explicitly disabled (§3). **Gyro**: absent (§5).
- **RoQ cinematics**: Q3 has RoQ too and ioQuake3DS carries the stock cinematic code,
  but with framebuffer readback stubbed and no published testing, treat RoQ-on-3DS
  as UNVERIFIED rather than proven.

### 6.6 Verdict on the plan's §1.2 hopes, one by one

| Plan hope | Verdict |
|---|---|
| 1. "citro3d renderer backend structure… how shader scripts are handled" | **Wrong as stated.** No citro3d backend exists; shader scripts are handled by *not handling them* — stock renderer + picaGL's generic GL→TEV mapping. The study target is picaGL, a different (and smaller) codebase. |
| 2. Threaded-rendering split — cores, command stream, "what it bought in ms" | **Half survives.** Mechanics: VERIFIED and tiny (§2). "What it bought": **nothing published, anywhere.** Strike any ms attribution. |
| 3. 800px wide mode "proves the engine family can drive the 800×240 framebuffer" | **Narrowly true, widely over-read.** Proves wide *mono* framebuffer under this engine. Proves nothing about stereo rendering or its cost (§3). |
| 4. Data + packaging pattern (.pk3 on SD, small CIA) | **Fully survives.** VERIFIED in release text, Makefile, RSF (§5). |
| 5. ctrQuake / Quake2CTR for platform patterns where ioQuake3DS is thin | **Partly survives, with a twist** (§7): both are *software-rendered* — their platform patterns are real, but they are not evidence about hardware rendering, and their audio/input patterns predate picaGL. |

---

## 7. The wider masterfeizz line + other id-engine ports on 3DS

| Port | Renderer approach | Performance data points (sourced) |
|---|---|---|
| **ctrQuake** (Quake 1, masterfeizz) | **Software renderer** at release ("This only has software rendering for now, so no 3D feature" — release post, GBAtemp). Later: a stereoscopic-3D 3DSX-only build and a separate hardware-rendering branch build (GameBrew lists all three flavours). | v0.6 changelog: "Small performance increase (**3-5 FPS on O3DS**)" — the only numeric delta in the whole family (GameBrew). Release-era user report: "runs full speed on N3DS" (CLAIMED). A later video description notes drops only in Ziggurat Vertigo, on the software build (CLAIMED). |
| **Quake2CTR** (Quake 2, masterfeizz) | **Software renderer** — masterfeizz, answering a GBAtemp question directly: "Yes, this running with software rendering. I did get hardware rendering working on ctrQuake and now I'm optimizing my graphics library" (i.e. picaGL was being built *after* Q2 shipped, for later use). No music support (per thread). Stereoscopic 3D: "currently not implemented" (masterfeizz). | User report (CLAIMED): "Quake 1 runs with 40-60 on O3DS and Q2 runs with under 30 with scaling 100% and everything on high… N3DS no probs." No official numbers. |
| **ioQuake3DS** (Quake 3) | **Hardware**, via picaGL — the first and only hardware-rendered id port in his line, and the only one with the threaded renderer. | §4: no published numbers. |
| **PrBoom3DS** (Doom, elhobbs) | PrBoom 2.5.0 port, software-style Doom renderer with stereoscopic 3D and sound; wide-mode support added in the June 2020 3DSX update (GameBrew). | No fps numbers on its GameBrew page (searched). |
| Others, one line each | **Chocolate Doom 3DS / DSDoom lineage** — Doom engine on 3DS exists in several forms (PrBoom3DS is the maintained one; GameBrew's list also carries earlier Doom ports). **No Quake 4 / Doom 3 / id Tech 4+ port exists on 3DS** (none found in GameBrew's 3DS list or search — the PICA200/GL1 ceiling in §1 is presumably why). **Xash3DS** (Half-Life 1, GoldSrc — not id Tech, but the closest neighbouring data point for a GL1-era engine on this hardware) exists and likewise leans on the picaGL-era approach. | — |

**Pattern across the family:** every id-engine success on this hardware is either
software-rendered (Q1, Q2, Doom) or GL1-fixed-function through picaGL (Q3). Nothing
programmable-shader-based has shipped. That is consistent with — and mild independent
support for — the JK plan's rd-vanilla-only stance.

---

## 8. What could not be verified

- **picaGL internals and licence** (§1.2, §6.1): TEV mapping details, batching, and
  the licence file were not readable in this pass. This is the stream's #1 follow-up:
  read `masterfeizz/picaGL/source/` before Spike A is designed around it.
- **Any ioQuake3DS performance number** (§4): none exists in the sources searched
  (repo, releases, GameBrew, GBAtemp thread, targeted web search). Absence is
  reported, not filled.
- **Whether the cloned tree is exactly the v1.2.0 release tree**: the clone is the
  repo's current HEAD; the audit (Dec 3) recorded last-push 2022-10-30, consistent
  with v1.2.0 being final, but commit-level verification was not performed in this
  read-only pass.
- **Old-3DS behaviour** of any feature: the code paths exist (`isN3DS` gates), the
  releases disown them ("very buggy"), and JK is New-3DS-only regardless.

## Sources (load-bearing)

- ioQuake3DS code (cloned, read directly): `code/ctr/ctr_glimp.c`, `ctr_main.c`,
  `ctr_input.c`, `ctr_snd.c`, `ctr_net.c`, `ctr_heap.c`, `ctr_gamma.c`;
  `code/renderergl1/tr_init.c`, `tr_cmds.c`, `tr_backend.c`, `tr_shade.c`, `tr_image.c`;
  `code/renderercommon/tr_public.h`; `Makefile`; `cia.rsf`; `COPYING.txt` —
  https://github.com/masterfeizz/ioQuake3DS
- picaGL repo (metadata/README): https://github.com/masterfeizz/picaGL
- OpenJK SP renderer interface (read in full):
  https://github.com/JACoders/OpenJK/blob/master/code/rd-common/tr_public.h ·
  repo/licence: https://github.com/JACoders/OpenJK
- Release v1.2.0 notes: https://github.com/masterfeizz/ioQuake3DS/releases/tag/v1.2.0
- GameBrew: https://www.gamebrew.org/wiki/IoQuake3DS ·
  https://www.gamebrew.org/wiki/CtrQuake_3DS · PrBoom3DS page (GameBrew)
- GBAtemp: [Release] Quake III (ioQuake3DS) thread; [Release] Quake2CTR thread
  (masterfeizz software-rendering statement, p.7); [RELEASE] ctrQuake thread.
