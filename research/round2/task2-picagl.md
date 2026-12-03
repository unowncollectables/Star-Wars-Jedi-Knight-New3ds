# Task 2 — The picaGL Question, Settled

**Date:** 2026-12-03 (EST) · **Round 2, Jedi Knight / OpenJK New 3DS port research**
**Clones:** `round2/downloads/picaGL/` and `round2/downloads/ioQuake3DS/` (both cloned this pass)
**Prior state:** round 1 (`02-ioquake3ds-teardown.md` §1.2/§6.1/§8) left picaGL's licence and
internals UNVERIFIED — its #1 follow-up. This pass read the source directly.

---

## VERDICT — first, because it decides the renderer route

**FOUND, but NOT LICENCED — source is fully public; permission is not.**

- picaGL source **exists and is complete and readable**:
  https://github.com/masterfeizz/picaGL — a standalone repo by the ioQuake3DS author
  (masterfeizz / Felipe Izzo), created 2019-02-25, the same day as ioQuake3DS.
- It carries **no licence at all**: no `LICENSE`/`COPYING` file on either branch, no
  copyright or licence header in any source file, a one-line README (`# picaGL`), and
  GitHub's API reports `"license": null` for the repo. Default copyright therefore
  applies — **all rights reserved**. As it stands, Nate's project may *read* it and
  *link it for private builds*, but may **not lawfully redistribute it** (and a public
  GPL-2.0 OpenJK port release that ships `libpicaGL.a` or its source would be
  redistributing it).
- Technically, it **does cover the GL subset rd-vanilla needs**, with a short, named
  list of gaps (GL_COMBINE texenv, mipmap chains, UINT indices, wrap stencil ops —
  §4). ioQuake3DS is the shipping proof for the sibling renderergl1.
- **Route recommendation stands as (a)** — a picaGL-class GL layer under rd-vanilla —
  but the *legal* fork in the road is now precise, in order of preference:
  1. **Ask masterfeizz for a licence** (one message; he is identifiable and the whole
     3DS-homebrew ecosystem already builds on this library — see §5). If he adds
     MIT/GPL or gives written permission, route (a) costs almost nothing.
  2. **Write a fresh GL-1.x-subset layer over citro3d** (§6 prices this at roughly
     **5–9 weeks of experienced-dev time** — real money, but an order of magnitude
     under route (b)).
  3. Route (b) — replacing OpenJK's `GetRefAPI` renderer and re-implementing Ghoul2
     rendering — remains the most expensive option by far and is **not** forced by
     anything found here.

Do **not** treat "everyone else vendors/links it" (§5) as a licence. It is evidence
the author shares it in practice, not a grant.

---

## 1. How ioQuake3DS actually gets picaGL (VERIFIED from the clone)

**External, separately-installed library. Not vendored, not a submodule, not a
checked-in `.a`.**

Evidence, clone at `downloads/ioQuake3DS/`, HEAD `6e8f20d926d48d780ad24ff21876e392dcd22bfa`
(2022-10-30, "Rework memory allocations" — matches GitHub):

- Root tree contains **no `.gitmodules`** (empty/absent in the clone) and no `picaGL/`
  directory. Root files are the upstream ioquake3 set plus 3DS packaging
  (`Makefile`, `Makefile.oa`, `cia.rsf`, `COPYING.txt` = GPL-2.0, …).
- `Makefile` (top-level, the 3DS build):
  - `LIBS := -lvorbisidec -logg -ljpeg -lz **-lpicaGL** -lctru -lm`
  - `LIBDIRS := $(CTRULIB) $(DEVKITPRO)/portlibs/3ds **$(DEVKITPRO)/picaGL**`
  - `SOURCES`/`RENDERER_SOURCES` compile ioquake3's stock `renderergl1/*`
    (`tr_backend.c`, `tr_shade.c`, `tr_shadows.c`, `tr_image.c`, …) plus
    `code/ctr/*` platform files. Nothing GL-implementation-shaped is compiled in-tree.
- picaGL's own `Makefile` has the matching other half: it builds `lib/libpicaGL.a`
  and `make install` copies `include/` + `lib/` into `$(DEVKITPRO)/picaGL` — exactly
  the directory ioQuake3DS's `LIBDIRS` points at. (Community build guides phrase the
  same step as "copy `libpicagl.a` to portlibs and `include/GL` to portlibs/include"
  — GBAtemp Quake2CTR thread, see §5.)
- **It is the `revamp` branch specifically.** `code/ctr/ctr_glimp.c` calls
  `pglInitEx(0x040000, 0x100000)` in `GLimp_Init()` and `pglSwapBuffersEx(true, false)`
  in `GLimp_EndFrame()`. Neither function exists on picaGL `master` (whose
  `include/GL/picaGL.h` offers only `pglInit/pglExit/pglSwapBuffers/pglSelectScreen`);
  both exist only on `revamp`. ioQuake3DS's history tracks the library in lockstep
  (commits `825ad2b4` / `6537f5a5` "Fix for picaGL update").
- `ctr_glimp.c` also hard-codes what the renderer may believe, confirming round 1:
  400×240, `colorBits=32, depthBits=24, stencilBits=8`, `stereoEnabled=qfalse`,
  `textureCompression=TC_NONE`, `textureEnvAddAvailable=qtrue`,
  `glConfig.maxTextureSize = 256`.

## 2. The picaGL repo itself (VERIFIED from the clone + GitHub)

| Fact | Value |
|---|---|
| Repo | https://github.com/masterfeizz/picaGL (public, not a fork, no description) |
| Created | 2019-02-25T01:19:28Z |
| Stars / forks / watchers | 44 / 14 / 6 |
| Releases / tags | **none** |
| Branches | `master` (27 commits) and **`revamp` (49 commits)** — revamp is the live line every consumer builds |
| Last commit, master | `39039f3` era, ~Jul 2020 — frozen |
| Last commit, revamp | **2023-11-12** ("Set initialized variable and fix context restoration") — dormant ~3 years as of this writing |
| Licence (GitHub API) | `"license": null` |
| README | One line: `# picaGL` (both branches) |

### 2.1 Licence evidence — exhaustive

- File search of the clone: **no file matching `*licen*` or `*copy*` anywhere in the
  tree** (either branch's root listing on GitHub likewise shows only `Makefile`,
  `README.md`, `.gitignore`, `include/`, `source/`).
- Text search of the whole tree for `copyright|license|licence|GPL|MIT`: **zero
  hits** (the only matches are the substring "Primitive" in GL enum code). No source
  file opens with a copyright header — every `.c` starts directly with `#include`.
- The author's one neighbouring repo that *is* licensed, `masterfeizz/imgui-picagl`,
  carries a proper MIT `LICENSE` ("Copyright (c) 2022 Felipe Izzo") — i.e. the author
  knows how to license a repo when he intends to; picaGL simply never got one.
- Two borrowed-code smells inside picaGL, relevant if it is ever relicensed/copied:
  `include/GL/gl.h` is a derivative of the classic Mesa/Khronos GL 1.x header
  (headers of that lineage are normally permissively licensed, but picaGL's copy
  carries no notice at all), and `source/texture.c`'s Morton-interleave helper is
  commented `//Borrowed from citra` (Citra is GPL-2.0+; it is one small function).
- **Contrast:** ioQuake3DS and OpenJK are both GPL-2.0. If picaGL were GPL-2.0 the
  story would be over; the problem is purely that it is *un*licensed, not that it is
  incompatibly licensed.

### 2.2 Structure and size (master measured in the clone; revamp is a restructure of similar scale)

Master tree, `wc -l`: **4,230 lines total**, of which `include/GL/gl.h` is 889 and the
Makefile 161 — i.e. **≈2,900 lines of C implementation**. Files:

```
include/GL/   gl.h (889)  glext.h (93)  glu.h (5)  picaGL.h (18)
source/       pica.c (312)      — raw GPUREG_* command emission (the PICA200 backend)
              picaGL.c (92)     — pglInit/pglSwapBuffers, APT hook
              state.c (264)     — state cache + _stateFlush(), glEnable/glDisable
              texture.c (505)   — texture objects, Morton tiling, texenv (master)
              arrays.c (342)    — client arrays, DrawArrays/Elements/RangeElements
              immediate.c (132) — glBegin/glEnd, fixed attributes
              matrix.c (149)    — modelview/projection stacks
              misc.c (135)      — glClear, glFlush, viewport, scissor
              blend.c (84)  depth.c (51)  stencil.c (54)  get.c (24)  extensions.c (10)
              glu.c (15)  queue.c (15)  stubs.c (286 — mostly empty functions, §4.3)
              utils/hashtable.{c,h}  utils/math_utils.{c,h}
              shaders/vshader.v.pica (47)  shaders/clear.v.pica (14)
```

Revamp restructures the same library: splits `fog.c` and `texenv.c` out, adds
`pica.h`/`types.h`, renames state (`pgl_state_t`), makes command-buffer and
vertex-cache sizes parameters (`pglInitEx`), and raises `MAX_BATCHED_DRAWS`
200 → 2048. Same order of magnitude — a **~3–4.5k-line library**, not a Mesa.

### 2.3 Internals (the round-1 UNVERIFIED, now VERIFIED)

- **Not citro3d.** picaGL predates/bypasses it: it writes PICA200 registers directly
  through libctru's raw `GPUCMD_AddWrite(GPUREG_*)` interface, manages its own GX
  command queue (`queue.c`), double command buffers, and a linear-memory geometry/
  vertex cache. libctru is the only dependency (`LIBDIRS := $(CTRULIB)`).
- **Vertex path:** one picasso vertex shader (`vshader.v.pica`) — MVP uniform ×
  position, passthrough colour + texcoord0 + texcoord1. No lighting in shader;
  colour is a vertex attribute (with a UINT8-vs-float colour-format trick keyed on
  the colour attribute's w component).
- **Fragment path:** the PICA200's hardware TEV combiner stages are programmed
  directly (`_picaTextureEnvSet` writes `GPUREG_TEXUNIT0/1/…` TEV registers);
  texture units 0 and 1 are real, TEV stages 2–5 are set to a dummy/pass config.
- **Textures:** CPU-side conversion into PICA200 Morton-tiled layout at upload
  (`texture_conv.inc` / revamp `texture_conv.h`), stored in VRAM when possible else
  linear memory; a hash table (master) / 4096-entry table (revamp) of texture objects.
- **Framebuffers:** its own 400×240 RGBA8 colour + 24-bit-depth/8-bit-stencil
  buffers in VRAM (`state.c`), presented by `GX_DisplayTransfer` in `pglSwapBuffers`.
  `pglSwapBuffersEx(top, bot)` (revamp) selects which screens to present to.
  **No stereo-eye rendering in stock picaGL** (see §5 for a fork that added it).

## 3. Maintenance state

Effectively **finished and dormant**: revamp's work concentrates Jul–Oct 2022
(the "Major revamp" + fog + queueing series) with two context-restoration fixes in
Oct–Nov 2023, and nothing since. That is not a red flag for a library of this scope —
its consumers (§5) build against it as-is in 2024–2026 — but there is no maintainer
momentum to fix JK-specific gaps for us; any gap in §4 is ours to patch (in a fork we
then couldn't redistribute without the licence — §0's problem again).

## 4. GL coverage vs what OpenJK rd-vanilla needs

Method: every implemented function read in `source/` (master, in the clone) and the
revamp deltas read from GitHub (`fog.c`, `texenv.c`, `texture.c`, `arrays.c`, `get.c`,
`internal.h`, `picaGL.h`). "Stub" = present in `stubs.c` as an empty body.
rd-vanilla's profile is the one from round 1/prior research: ioquake3-renderergl1's
dialect — 2-unit multitexture, fixed texenv modes, tessellated triangle streams via
client arrays, stencil shadow passes, fog, alpha test — plus Ghoul2's tessellated
surfaces, which reach GL through the same backend machinery (no separate GL API).

| # | rd-vanilla requirement | picaGL (revamp unless noted) | Verdict |
|---|---|---|---|
| 1 | **2-unit ARB multitexture** | Exactly 2 units. `glGetString(GL_EXTENSIONS)` returns only `"GL_ARB_multitexture"`; `glGetIntegerv(GL_MAX_TEXTURE_UNITS_ARB)` = **2**; `glActiveTexture/glClientActiveTexture` mask the unit with `& 0x01` (a unit ≥2 silently wraps — safe only because rd-vanilla, like Q3, never exceeds 2) | ✅ Exact fit |
| 2 | **TexEnv MODULATE** (texture × colour, lightmap stage) | `glTexEnvi(GL_TEXTURE_ENV_MODE)`: MODULATE → TEV `GPU_MODULATE(texture, previous/primary-colour)` on both units | ✅ |
| 3 | **TexEnv ADD** (`GL_EXT_texture_env_add`, JK/Q3 additive stages) | ADD → RGB `GPU_ADD`, alpha `GPU_MODULATE` — i.e. classic env-add semantics; ioQuake's GLimp sets `textureEnvAddAvailable=qtrue` on this basis | ✅ |
| 4 | TexEnv REPLACE / DECAL / BLEND | All three implemented as TEV programs in `texenv.c` | ✅ |
| 5 | **GL_COMBINE_ARB** (`GL_TEXTURE_ENV_COMBINE`, interpolate/subtract/dot3-style combines) | **Not implemented.** `glTexEnvi` handles only `GL_TEXTURE_ENV_MODE` and `GL_TEXTURE_ENV_COLOR`; COMBINE parameters are silently ignored. (ioquake3's gl1 renderer never uses COMBINE — it builds everything from MODULATE/ADD stages — and rd-vanilla descends from it; but JK shader scripts/`tr_shader` paths that reach for combine must be grep-audited in Spike A. This is the single most important coverage caveat.) | ⚠️ Audit required |
| 6 | **Immediate mode** `glBegin/glEnd` | Implemented (`immediate.c`): vertex/colour/2× texcoord as fixed attributes. **Primitives: only TRIANGLES / TRIANGLE_FAN / TRIANGLE_STRIP are real** — any other mode (QUADS, POLYGON, LINES, POINTS) silently falls through to TRIANGLE_FAN (master) — garbage if actually used. rd-vanilla tessellates to triangles/strips/fans before GL, so exposure is limited to stray debug/UI paths | ✅ with caveat |
| 7 | **Client vertex arrays** | `glVertexPointer` (FLOAT/SHORT), `glColorPointer` (+BYTE/UBYTE), `glTexCoordPointer` ×2 units, `glEnableClientState` for VERTEX/COLOR/TEXCOORD arrays; `glDrawArrays`, `glDrawElements`, `glDrawRangeElements`, `glArrayElement`. Non-linear-memory arrays are **copied into a linear vertex cache** per draw (the perf model ioQuake ships with) | ✅ |
| 8 | Index type | **GL_UNSIGNED_SHORT only** — `glDrawElements/glDrawRangeElements` return silently on any other type (incl. UNSIGNED_INT). ioQuake3DS shipping proves renderergl1's tessellation indices are compatible; rd-vanilla's tess index width is a one-grep Spike-A check — if it submits UINT, this needs a picaGL-fork patch or a renderer-side cast | ⚠️ Check |
| 9 | Compiled vertex arrays (`GL_EXT_compiled_vertex_array`) | Extension **not advertised**, so the renderer won't use it. Revamp's `glLockArraysEXT/glUnlockArraysEXT` are empty stubs; the non-EXT `glLockArrays` is real, and DrawRangeElements does its own cache-residency check anyway | ✅ (by avoidance) |
| 10 | **Stencil** (shadow volumes / stencil passes) | Full: depth buffer is allocated as **24-bit depth + 8-bit stencil**; `glStencilFunc/Mask/Op` implemented with KEEP/ZERO/REPLACE/INCR/DECR/INVERT. **INCR_WRAP/DECR_WRAP are not converted (→ KEEP)** — classic Q3-style stencil shadows don't need wrap ops; JK's stencil use must not assume them | ✅ with caveat |
| 11 | **Alpha test** | `glAlphaFunc` → hardware `GPUREG_FRAGOP_ALPHA_TEST`, all compare funcs | ✅ |
| 12 | **Fog** | **Revamp only**: `fog.c` builds the PICA200 fog LUT for LINEAR / EXP / EXP2 + fog colour. Caveats: the LUT's depth reconstruction hard-codes near=0.1 / far=2000. On **master**, `glFog*` are all in `stubs.c` (silently no fog) — branch choice is load-bearing | ✅ (revamp) |
| 13 | Depth test/mask/range, blending, blend equation, colour mask, cull, scissor, viewport, polygon offset | All implemented (`depth.c`, `blend.c`, `misc.c`, `state.c`); polygon offset is folded into the depth-map offset | ✅ |
| 14 | Texture upload | `glTexImage2D` **level 0 only** (level >0 silently dropped), `GL_TEXTURE_2D` only; revamp accepts **GL_RGB/GL_RGBA + UNSIGNED_BYTE** (and RGB+USHORT_565) — other format/type pairs return `GPU_UNSUPPORTED` and the texture silently never exists. Morton tiling on CPU; VRAM-first allocation; wrap CLAMP(_TO_EDGE)/REPEAT/MIRRORED_REPEAT; up to 4096 texture objects (revamp) | ⚠️ Narrow but matches Q3/JK upload dialect |
| 15 | Mipmaps | **No mip chains.** `*_MIPMAP_*` min filters collapse to plain LINEAR/NEAREST. Revamp adds `glGenerateMipmap`: a GX display-transfer trick that appends **one** extra level, only for textures ≥128px. Net effect (and ioQuake's shipped reality): textures render base-level — expect shimmer/aliasing and full-res texture bandwidth, mitigated by the 256 cap | ⚠️ Degraded, proven tolerable |
| 16 | Max texture size | `glGetIntegerv(GL_MAX_TEXTURE_SIZE)` = **256** (revamp; master says 128). ioQuake's GLimp hard-codes 256 to match. JK textures >256 must be downscaled at load (the renderer's own picmip/resample path does this once told the cap) | ✅ (by cap) |
| 17 | Matrices | Modelview + projection stacks (16 deep) implemented, MVP combined on CPU into the shader uniform. **No texture-matrix stack** visible — rd-vanilla does tcMod on the CPU (`tr_shade_calc`), so this matches the family dialect | ✅ |
| 18 | GL lighting / materials / normals | **All stubbed**: `glLight*`, `glMaterial*`, `glNormal*`, `glNormalPointer`, `glShadeModel` are empty. rd-vanilla lights on the CPU (vertex colours), exactly like Q3 — no exposure | ✅ (not needed) |
| 19 | Display lists | **Stubbed** (`glNewList/glCallList/glGenLists`…). rd-vanilla SP classic path uses neither lists nor VBOs (round-1 finding) | ✅ (not needed) |
| 20 | VBOs / buffer objects | Stubbed (`glGenBuffersARB` etc. are empty) — not advertised, not used by rd-vanilla | ✅ (not needed) |
| 21 | `glReadPixels` / readback | **Stubbed (empty)** — screenshots/thumbnails via GL readback silently return garbage. ioQuake3DS commented its readback callers out for this reason. JK exposure: save-game thumbnails (`GetScreenShot` in the ref API) need a non-GL path (copy from picaGL's colour buffer) or must be dropped | ⚠️ Workaround needed |
| 22 | `glPushAttrib/glPopAttrib`, `glGetFloatv` | Push/PopAttrib stubbed. Revamp `glGetFloatv` implements **GL_MODELVIEW_MATRIX only** (master: stubbed). Low exposure in this renderer family; audit in Spike A | ⚠️ Minor |
| 23 | Version/identity strings | `GL_VERSION` = `"1.1"`, `GL_VENDOR` = `"MasterFeizz"`, `GL_RENDERER` = `"DMP(R) PICA200"` — rd-vanilla's init parses these without drama (ioQuake does the same) | ✅ |
| 24 | Stereo rendering | **Not in stock picaGL.** `pglSwapBuffersEx(top,bottom)` is dual-*screen*, not dual-eye; ioQuake's "800px wide" is mono. A consumer fork added stereo (see §5, DXX-3DS's `pglSetStereo`) — evidence it's addable, not that it exists | ❌ (port-side work, either route) |

**Coverage summary:** of rd-vanilla's actual GL dialect, picaGL revamp implements
everything load-bearing. The honest gap list is short and specific: **GL_COMBINE
texenv (#5), UINT indices (#8), wrap stencil ops (#10), non-RGB(A) texture formats
(#14), real mipmaps (#15), GL readback (#21)** — every one either grep-auditable
before writing code, or degradable the way ioQuake3DS already degraded it.

## 5. Who else uses picaGL (the ecosystem trail)

All of these treat picaGL as a build-time-installed system library (`-lpicaGL` from
devkitPro), which is how the author evidently intends it to be consumed:

- **ctrQuake** (masterfeizz, Quake 1) — its hardware-rendering branch is what picaGL
  was first built for; GBAtemp help threads document "install picaGL into your
  devkitPro directory" as the fix for missing `gl.h`.
- **Quake2CTR** (masterfeizz, Quake 2) — community build recipe: "Download
  masterfeizz's PicaGL **REVAMP** branch … `make`, copy `lib/libpicagl.a` …
  and `include/GL` …" (GBAtemp release thread, p.12).
- **NZ:P / Nazi Zombies Portable** — two engines: `Peter0x44/glquake` ("install the
  latest picaGL … `git clone https://github.com/masterfeizz/picaGL.git -b revamp`;
  `make install`") and `nzp-team/vril-engine` (`Makefile.ctr` links picaGL;
  its renderer docs describe `pglInitEx` context setup, `.v.pica` shaders for
  MVP/fog/lighting — the most elaborate public picaGL consumer documentation).
- **DaedalusX64-3DS** (masterfeizz, N64 emulator) — built on picaGL; later forks
  (e.g. Ally3301/DaedalusX3D) migrated *off* it to native citro3d, listing the
  migration as a headline feature — a useful data point that picaGL is a means,
  not a moat.
- **CrossCraft-Classic** (Minecraft Classic) — 3DS support "with help from
  @masterfeizz … providing support with picaGL" (release notes).
- **DXX-3DS** (iNdioNicarao, Descent) — the exception that **vendors** picaGL
  (`libs/picaGL/` in-tree) and extends it: its docs credit
  `libs/picaGL/source/picaGL.c`'s `pglSwapBuffers` stereo branch and a
  `pglSetStereo()` API that does not exist upstream — i.e. at least one project
  already did the "fork picaGL and add stereo" work JK would need (§4 #24).
- **Xash3DS** (Half-Life/GoldSrc) — noted in round 1 as leaning on the same
  picaGL-era approach.
- 14 GitHub forks of picaGL itself (most recent: KClough, Nov 2026; shidemuri,
  Apr 2026; carrotcreamsoup, 2024) — none checked adds a licence.
- RetroArch/Libretro community noted picaGL's existence as early as 2016–2019
  ("Yo the 3DS has an OpenGL library now") but no RetroArch GL core on 3DS shipped
  from it.

## 6. The price of writing our own (if the licence can't be had)

Basis: picaGL's measured scope (≈2,900 lines of C on master; revamp similar, plus
two picasso shaders and a Makefile) implements *more* than rd-vanilla needs
(GLU stubs, display-list entry points, full GL 1.1 header surface). A from-scratch
layer can be **narrower and built on citro3d instead of raw GPU registers** —
citro3d absorbs the command-queue, render-target, swap and shader plumbing that
is roughly a third of picaGL (`pica.c` + `queue.c` + most of `state.c`/`picaGL.c`).

Scope of the subset (from §4's table): context/present via citro3d, MVP matrix
stack, one vertex shader (pos + colour + 2 texcoords), TEV programming for the
five classic texenv modes × 2 units (+ the COMBINE subset JK actually uses, if
any), texture upload with Morton tiling for RGB/RGBA/565 (+ LA if JK needs it),
client-array + immediate-mode submission through a linear vertex cache,
depth/stencil/alpha/blend/scissor/cull/polygon-offset state, fog LUT.

Honest estimate, one experienced 3DS developer, full-time-equivalent:

| Phase | Estimate |
|---|---|
| Core layer to "Q3-class scene renders correctly" (items above, no stereo) | **3–5 weeks** (~3–4k lines C + 1–2 shaders) |
| Hardening to JK: Ghoul2 tessellation volume, stencil-shadow edge cases, 256-cap texture pipeline, readback-for-thumbnails replacement, bug tail | **+2–4 weeks** |
| Stereo (two-eye present) on top | +~1 week (DXX-3DS's fork delta suggests days, not weeks) |
| **Total** | **≈5–9 weeks FTE** (2–4 months at hobby pace) |

Calibration: masterfeizz's own timeline agrees — picaGL went from initial commit
(Feb 2019) to carrying a full Q3 port within 2019 as a side project, and the 2022
revamp (the version worth having) was one concentrated Jul–Oct 2022 series.
**Comparison:** route (b) — a new renderer behind OpenJK's ~150-entry `refexport_t`
including a from-scratch Ghoul2 renderer — was sized in round 1 as a multiple of
this (Ghoul2 alone is a multi-thousand-line subsystem with no donor code). Route
(a) with a clean GL layer remains the cheapest credible path by a wide margin;
route (a) with a *licensed* picaGL is cheaper still by roughly the whole §6 table.

One legal note on option 2: "from scratch" should mean written from the GL 1.x
spec + citro3d documentation against rd-vanilla's call profile (§4), with picaGL
used only as the *scope yardstick* it was in this report — not transliterated —
both for cleanliness and because its licence status is exactly the problem.

## 7. Search trail (so the negative results are auditable)

Checked 2026-12-03: full clone + tree/file/text search of
`masterfeizz/ioQuake3DS` (HEAD `6e8f20d9`) and `masterfeizz/picaGL` (master, in
full); GitHub web/API views of picaGL `master` + `revamp` (tree, commits to
2023-11-12, forks list, `license: null` in API repo object), picaGL revamp raw
sources (`picaGL.h`, `internal.h`, `get.c`, `fog.c`, `texenv.c`, `texture.c`,
`arrays.c`); ioQuake3DS `Makefile` and `code/ctr/ctr_glimp.c` on GitHub;
author's other repos via GitHub search (`ctrQuake`, `Quake2CTR`, `DaedalusX64-3DS`,
`EDuke3D`, `imgui-picagl` — the only licensed one, MIT); web searches for
`picaGL`, `masterfeizz picaGL github`, `"ioQuake3DS" picaGL`,
`"libpicagl.a" OR "picaGL" 3DS`, plus GBAtemp (Quake2CTR, ctrQuake, RetroArch
threads), DeepWiki (vril-engine), GameBrew (DXX-3DS). No other author, mirror or
re-licensed copy of picaGL exists anywhere in that trail — every reference on the
internet resolves to `masterfeizz/picaGL`.

## 8. Bottom line for the port decision

1. **picaGL is real, complete, public, and sufficient** for rd-vanilla's GL dialect
   (revamp branch), with six named, bounded gaps — none of them Ghoul2-shaped.
2. **picaGL is unlicensed**, which — not any technical gap — is the only thing
   standing between this project and route (a) at near-zero renderer cost.
3. Next action is a **message to masterfeizz (Felipe Izzo) asking for a licence**,
   not code. Fallback is a **5–9-week clean GL-subset layer over citro3d**.
   Route (b) stays the last resort it was before this pass.
