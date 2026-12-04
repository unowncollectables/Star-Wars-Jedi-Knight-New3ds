# Spike A — Renderer Plan: Clean-Room GL-Subset Layer under rd-vanilla

**Project:** Jedi Knight: Jedi Academy (first), Jedi Outcast (second) — New 3DS port of OpenJK
**Spike:** A, per `~/workspace/jedi-knight-full-plan.md` §2.2
**Status:** Definitive plan. This is the route, not a contingency.
**Date basis:** Decisions and measurements as of Dec 3, 2026

**Verdict up front:** Spike A does not replace rd-vanilla. It keeps rd-vanilla intact and replaces only what rd-vanilla thinks "GL" is — at the `qgl.h` seam — with a clean-room, GL-1.x-subset layer we write ourselves on top of citro3d / PICA200. The measured surface is 91 distinct `qgl*` entry points actually called by rd-vanilla. Of those, the entire dynamic-glow / ARB-program / NV-combiner set is dead by capability — we report none of it, the engine's own gate in `tr_init.cpp` turns dynamic glow off, and we implement zero lines for it. What remains is a bounded fixed-function problem: 2 texture units, 5 classic TexEnv modes, client arrays as the hot path, immediate mode as a compatibility path, software matrices, and a Q3-shader-to-TEV translator with a per-shader classification log. Price for the layer plus Spike A hardening: **5–7 weeks FTE** (see §7), inside the Round 2 research range of 5–9 weeks, tightened by the dead-by-capability savings.

---

## 1. Decision record

### 1.1 Nate's ruling (Dec 3, 2026) — settled, not re-litigated

- The picaGL licence-email route is **closed permanently**. In Nate's words, paraphrased only for length: we are not emailing anyone when we can do it ourselves.
- **picaGL code is never to be used.** It is unlicensed / all-rights-reserved by default (no `LICENSE`, no headers, GitHub API `license: null` — Round 2, task2, verified from the clone). No picaGL code text, file, function, or transliteration enters our tree, our releases, or our build.
- The renderer path is a **clean-room GL-subset layer under OpenJK's rd-vanilla renderer, written by us.**

### 1.2 The ideas-not-expression line

Refinement, also Nate's:

- We **may** study picaGL's design closely and take heavy inspiration at the idea level: which GL functions it implements, how it maps GL state onto PICA200, its architecture, its gaps.
- The firm line: **no picaGL code text copied into our tree. Expression is theirs; ideas are fair game.**
- The same study posture applies in reverse to ioQuake3DS: it **is** GPL-2.0, like OpenJK (GPL-2.0), so its platform choices can be studied and even borrowed with credit (recorded in `THIRD_PARTY`). Even there, this plan borrows design first; any code actually taken is named, credited, and confined to the platform layer, not smuggled into the GL layer's provenance.
- Implementation discipline that follows from the line: the GL layer is written from the OpenGL 1.x specification, the citro3d documentation, rd-vanilla's measured call profile (§2), and design notes at the level of §5 of this plan. A reviewer who has read picaGL may write design notes ("it uses one MVP shader and programs TEV stages directly; its gaps are X") — they may not dictate code from it.

### 1.3 The route

```
OpenJK game / engine (unmodified logic)
        |
  rd-vanilla renderer (unmodified structure)
        |  qgl* macros  (qgl.h: 373 defines, #define qglX glX)
        v
  OUR qgl.h targets — clean-room GL-subset layer  <-- Spike A builds this
        |
  citro3d  (command buffers, render targets, shader plumbing)
        |
  PICA200  (TEV stages, texture units, 400x240 framebuffer in VRAM)
```

- The GL seam is `qgl.h`: rd-vanilla calls `qgl*` macros; the header carries **373 `qgl` defines**. Our layer replaces `qgl.h`'s targets with our own entry points. **rd-vanilla itself needs no structural change.** That is the whole architectural bet, and it is why this route is weeks while a renderer replacement behind `refexport_t` (with a from-scratch Ghoul2 renderer) was priced in Round 1/2 as a multiple of it.
- Target for Spike A is mono 400×240. The layer must not preclude a second eye (§8); stereo itself is a Phase 2 decision (full plan §4.4), not a Spike A deliverable.

---

## 2. The surface to implement — the 91-function inventory

Measured this pass from the actual OpenJK tree, rd-vanilla (`.cpp`/`.h`): **91 distinct `qgl` entry points actually called.** Call-site counts below are the measured frequencies where they matter for prioritisation. Every group is marked:

- **IMPLEMENT** — real behaviour, on the Spike A critical path.
- **STUB-TO-FIXED-FUNCTION-FALLBACK** — entry point exists, returns / degrades to a defined fixed-function behaviour; no silent garbage.
- **DEAD-BY-CAPABILITY** — never reachable because our capability story (§3) makes the renderer not request it. Zero implementation beyond not advertising it.

### 2.1 State enable / disable — IMPLEMENT

`qglEnable`, `qglDisable`, `qglIsEnabled`.

Caps exercised by rd-vanilla:

| Cap | Sites | Disposition |
|---|---|---|
| `GL_TEXTURE_2D` | ×25 | IMPLEMENT — per-unit texture enable → texture-unit binding state in shadow state |
| `GL_TEXTURE_RECTANGLE_ARB` | ×22 | DEAD-BY-CAPABILITY — glow path only; never enabled when rectangle textures are not advertised |
| `GL_STENCIL_TEST` | ×10 | IMPLEMENT — PICA200 fragment-op stencil enable |
| `GL_CULL_FACE` | ×9 | IMPLEMENT — citro3d cull mode |
| `GL_FOG` | ×7 | IMPLEMENT — PICA200 fog LUT (§2.6) |
| `GL_BLEND` | ×6 | IMPLEMENT — blend enable in shadow state |
| `GL_ALPHA_TEST` | ×6 | IMPLEMENT — hardware alpha test (`GPUREG_FRAGOP_ALPHA_TEST` equivalent via citro3d) |
| `GL_DEPTH_TEST` | ×4 | IMPLEMENT |
| `GL_POLYGON_OFFSET_FILL`, `GL_POLYGON_OFFSET_LINE` | — | IMPLEMENT — folded into depth offset |
| `GL_SCISSOR_TEST` | — | IMPLEMENT |
| `GL_CLIP_PLANE0` | ×1 | STUB-TO-FIXED-FUNCTION-FALLBACK — single call site; evaluate in M1: either a shader-side clip or a documented no-op with a log line if the site is a water/portal clip that our substitute already handles. Never silent. |
| `GL_REGISTER_COMBINERS_NV`, `GL_VERTEX_PROGRAM_ARB`, `GL_FRAGMENT_PROGRAM_ARB` | glow path only | DEAD-BY-CAPABILITY |

**PICA200 / citro3d expression:** none of these emits a GPU command at call time. They mutate a **shadow-state struct**. GPU commands are emitted only at draw time, and only for state that actually changed since the last draw (§2.9, state cache). This is the single most important performance decision in the layer: rd-vanilla, like all Q3-family renderers, sets far more state than changes.

### 2.2 Immediate mode — IMPLEMENT (compatibility path, not the hot path)

`qglBegin` (24), `qglEnd` (24), `qglVertex3f` (17), `qglVertex3fv` (23), `qglVertex2f` (36), `qglTexCoord2f` (43), `qglTexCoord2fv` (3), `qglColor3f` (25), `qglColor4f` (9), `qglColor4ub` (1), `qglColor4ubv` (2). Plus `qglMultiTexCoord2fARB` (6, counted with textures in the source inventory) feeds texcoord unit 1 here.

**Expression:** an **immediate-mode accumulator** — a pre-allocated linear vertex buffer; `Begin` records the primitive type and current attribute defaults, each `Vertex*` call snapshots position + colour + texcoord0 + texcoord1 into the buffer, `End` submits it through the same draw path as client arrays (§2.3). No per-vertex allocation, no per-vertex GPU command.

**Primitive caveat (a picaGL gap turned into our requirement, §5.1):** only `GL_TRIANGLES` / `GL_TRIANGLE_STRIP` / `GL_TRIANGLE_FAN` are expected — rd-vanilla tessellates to triangles/strips/fans before GL. Our accumulator must **assert-and-log** on any other primitive (`QUADS`, `POLYGON`, `LINES`, `POINTS`) and convert or drop it explicitly, never silently reinterpret it as a fan. Debug/UI stray paths are where this will bite if it bites anywhere.

### 2.3 Client arrays — IMPLEMENT (the hot path)

`qglEnableClientState` (22), `qglDisableClientState` (7), `qglVertexPointer` (7), `qglTexCoordPointer` (14), `qglColorPointer` (9), `qglDrawArrays` (2), `qglDrawElements` (1), `qglLockArraysEXT` (5), `qglUnlockArraysEXT` (5), `qglClientActiveTextureARB` (4).

**Expression:**

- Pointer calls record `{pointer, size, type, stride}` per array per texture unit in shadow state; nothing is copied at pointer time.
- `DrawArrays` / `DrawElements` are the submission point: arrays are copied/translated into a **linear-memory vertex cache** (the perf model ioQuake3DS ships with, §5.2) in the one interleaved format our vertex shader consumes (position + colour + texcoord0 + texcoord1), then issued as a citro3d draw. Vertex-cache residency is keyed so tessellated surfaces re-submitted within a frame do not re-copy.
- **Index width is a requirement, not an assumption:** our `DrawElements` accepts `GL_UNSIGNED_SHORT` **and** `GL_UNSIGNED_INT`. (picaGL accepts USHORT only and silently returns otherwise — §5.1. rd-vanilla's tessellation index width is a one-grep check in M0; whichever width it uses, our layer handles it, including a UINT→USHORT narrowing path with a range check if a surface ever exceeds 65,535 verts in one draw — split the draw, do not truncate.)
- `LockArraysEXT` / `UnlockArraysEXT`: **STUB-TO-FIXED-FUNCTION-FALLBACK with semantics.** We do not advertise `GL_EXT_compiled_vertex_array` (see §3), so in principle the renderer should not rely on locking; the 5+5 call sites exist in the code regardless, so our entry points implement the honest subset: lock records the range and pins it in the vertex cache for the lock's duration; unlock releases the pin. If M0's audit shows the calls are unconditional, this behaviour is load-bearing and is tested, not stubbed empty.

### 2.4 Matrices — IMPLEMENT (software stack)

`qglMatrixMode` (18), `qglLoadIdentity` (9), `qglLoadMatrixf` (7), `qglPushMatrix` (9), `qglPopMatrix` (9), `qglOrtho` (4), `qglTranslatef` (2), `qglViewport` (2), `qglDepthRange` (18), and the queries `qglGetFloatv` / `qglGetDoublev` / `qglGetIntegerv`.

**Expression:** modelview and projection stacks in software (depth ≥16, matching the family dialect), MVP combined on CPU and uploaded as the vertex shader's MVP uniform at draw time — one MVP shader for the whole layer (§5.1). There is **no texture-matrix stack**: rd-vanilla performs tcMod on the CPU (`tr_shade_calc` lineage), so texture transforms arrive already applied to texcoords. `Viewport` and `DepthRange` map to citro3d viewport / depth-range state in the shadow struct. Queries answer from the shadow state and the software stacks — `GetFloatv` must return real modelview/projection matrices, not just modelview, because the audit cannot promise the renderer only asks for one (another picaGL gap converted to a requirement).

### 2.5 Textures — IMPLEMENT

`qglBindTexture` (23), `qglTexImage2D` (9), `qglTexSubImage2D` (2), `qglCopyTexImage2D` (2), `qglCopyTexSubImage2D` (5), `qglTexParameteri` (12), `qglTexParameterf` (21), `qglTexParameterfv` (1), `qglTexEnvf` (4), `qglDeleteTextures` (4), `qglActiveTextureARB` (16), `qglMultiTexCoord2fARB` (6).

**Expression — a texture manager, not a pass-through:**

- Texture objects live in a fixed table (sized generously; the design study's reference design used a 4,096-entry table on its revamp line — we size from JK's actual residency in M2 and log high-water marks).
- Upload (`TexImage2D`) converts CPU-side into PICA200 **Morton-tiled** layout, in the formats JK actually uploads: `GL_RGB` / `GL_RGBA` + `GL_UNSIGNED_BYTE`, plus `GL_UNSIGNED_SHORT_5_6_5` where the renderer uses it. Any other format/type pair returns a **real GL error and a log line with the texture name** — never the reference design's silent "texture never exists" behaviour. Allocation is VRAM-first, linear RAM fallback, tracked against the full plan's 40 MB texture-residency ceiling (§6.2 of the full plan).
- **Mipmaps are implemented, not collapsed.** Min filters `*_MIPMAP_*` must generate and upload a real mip chain (down to 1×1 or the policy floor). The reference design's base-level-only behaviour (with a one-extra-level display-transfer trick for ≥128px textures) is a named gap we do not inherit: at 400×240, base-level-only sampling means shimmer and full-res bandwidth on every distant surface, and JK's long sightlines (Tatooine exterior, Spike A's own counterweight route) are exactly where it shows. Mip generation cost is paid at load, under Spike C's texture policy (downscale-at-upload + mip bias).
- Wrap modes: `CLAMP` / `CLAMP_TO_EDGE` / `REPEAT` / `MIRRORED_REPEAT` — all four map to PICA200 wrap registers. Filter modes map directly, subject to the mip rule above.
- `TexSubImage2D` / `CopyTexImage2D` / `CopyTexSubImage2D`: implemented as tiled-layout updates / framebuffer-to-texture copies via citro3d render-target machinery. The copy paths are few (7 sites total) but real — dynamic textures and effects use them; they are M4 work, not M0.
- `ActiveTextureARB` / `ClientActiveTextureARB`: unit is **validated, not masked**. Units 0 and 1 are real. A unit ≥2 is a bug in our capability story or the renderer's — log it by name and clamp, never silently wrap (`& 0x01`-style masking is a reference-design behaviour we explicitly reject).
- `TexEnvf` — see §2.6.

### 2.6 Fixed-function state — IMPLEMENT

`qglBlendFunc` (5), `qglDepthFunc` (5), `qglDepthMask` (3), `qglAlphaFunc` (4), `qglStencilFunc` (5), `qglStencilOp` (10), `qglStencilOpSeparate` (2), `qglStencilMask` (1), `qglCullFace` (9), `qglPolygonMode` (5), `qglPolygonOffset` (2), `qglScissor` (4), `qglColorMask` (4), `qglShadeModel` (1), `qglLineWidth` (2), `qglClipPlane` (1), `qglFogf` / `qglFogfv` / `qglFogi` (12 total).

**Expression:** all of it is shadow-state → citro3d / TEV / fragment-op registers at draw time.

- **TexEnv (via `qglTexEnvf` and friends):** the modes rd-vanilla actually uses outside the glow path are `GL_MODULATE` (×13), `GL_ADD` (×8), `GL_BLEND` (×6), `GL_DECAL` (×4), `GL_REPLACE` (×3). Each is a named TEV program over texture units 0–1 (texture × lightmap × vertex colour is the canonical combine and fits). `GL_COMBINE` (×10, ARB path) is **DEAD-BY-CAPABILITY** — §3 explains why the renderer only requests it on the combiner path we never advertise.
- **Blend factors** are the standard Q3 set (`GL_ONE`, `GL_SRC_ALPHA`, `GL_ONE_MINUS_SRC_ALPHA`, the `DST_COLOR` family) — all expressible in PICA200 blend registers; no exotic equation is required. `glBlendEquation`-class extensions are not in the 91 and are not implemented.
- **Stencil:** depth target is 24-bit depth + 8-bit stencil. `KEEP` / `ZERO` / `REPLACE` / `INCR` / `DECR` / `INVERT` implemented, including separate front/back ops (`StencilOpSeparate`, 2 sites — shadow-volume rendering uses it). **`INCR_WRAP` / `DECR_WRAP` are implemented too**, by explicit requirement: the reference design silently converts them to `KEEP`. Classic Q3 stencil shadows do not need wrap ops, but "silently becomes KEEP" is exactly the failure shape this project does not ship — if JK uses a wrap op anywhere, we either support it in the fragment-op mapping or split the pass on CPU; M0 greps for it and M1 closes it one way or the other, in the log.
- **Fog:** PICA200 fog LUT built from the renderer's fog parameters for `LINEAR` / `EXP` / `EXP2`, with the **actual near/far the renderer set** — not hard-coded constants. (The reference design's LUT hard-codes near=0.1 / far=2000 depth reconstruction; JK's depth ranges differ per scene, so this is a correctness item, not polish.)
- **Alpha test:** hardware alpha-test register, all compare functions.
- `ShadeModel` (1 site), `LineWidth` (2 sites), `PolygonMode` (5 sites): recorded in shadow state; `PolygonMode` line/point modes degrade to fill with a one-time log line if a site turns out to be a debug path — wireframe is not a shipping feature, but the call is never a crash or a silent no-op without a log.
- `ClipPlane` (1 site): as §2.1 — fallback with a log line, disposition closed in M1.

### 2.7 Framebuffer / misc — IMPLEMENT, with one designed replacement

`qglClear` (9), `qglClearColor` (20), `qglClearDepth` (2), `qglClearStencil` (1), `qglReadPixels` (5), `qglFinish` (7), `qglGetError` (3), `qglGetString` (6), `qglDrawBuffer` (1).

- Clear family: citro3d render-target clear with shadow-state clear values. Depth/stencil clear honours the 24+8 target.
- `Finish`: a real GPU fence / command-buffer flush — rd-vanilla calls it 7 times and means it (timing and screenshot paths); it is not stubbed.
- `GetError`: the layer maintains a real sticky error flag; format errors (§2.5) and unit errors (§2.5) set it.
- `GetString`: §3 — this function *is* the capability story.
- `DrawBuffer` (1 site): front/back selection collapses to the single citro3d target; recorded, logged once, harmless.
- **`ReadPixels` — IMPLEMENT, cost-flagged.** 5 call sites (screenshots, save-game thumbnails via the ref API's `GetScreenShot` path). The reference design stubs it empty and its consumer port commented the callers out; we do the opposite: a real readback from our colour buffer (display-transfer / memory-copy out of the framebuffer), because save thumbnails are a shipping feature of Nate's ports, not a debug extra. Its cost (a GPU stall + transfer) is measured in M4 and the call sites are audited so nothing per-frame depends on it (§8).

### 2.8 Display lists — STUB-TO-FIXED-FUNCTION-FALLBACK (tiny, bounded)

`qglGenLists`, `qglNewList`, `qglEndList`, `qglCallList` (3 call sites: `tr_arb` glow list, `tr_backend` UI, `tr_surface`), `qglDeleteLists` — 5 entry points, tiny usage.

- The `tr_arb` glow list is **DEAD-BY-CAPABILITY** (the glow path is never entered, §3).
- The `tr_backend` UI and `tr_surface` lists get the fallback: record the enclosed immediate-mode / state calls into a retained command list in our layer and replay them on `CallList`. That is a small, honest display list — the enclosed content is from §2.2's vocabulary, which we already implement. If M1's audit shows a list encloses only state changes, the fallback shrinks to a state snapshot. What we do not do is the reference design's empty stub: rd-vanilla SP *does* use lists (unlike its Q3 ancestor), so an empty stub would be a silent visual bug.

### 2.9 Cross-cutting layer machinery (not GL entry points, but where the perf lives)

- **Shadow state + state cache:** one struct holding every §2.1/2.5/2.6 value, plus a "last emitted to GPU" copy. At each draw, diff and emit only deltas as citro3d state / TEV programming. Redundant GL state changes — the majority of rd-vanilla's calls — cost a struct write, nothing more.
- **GPU command buffers:** citro3d owns the queue, double buffering, and present — we do not write raw `GPUREG_*` command emission or our own GX queue. (The reference design's raw-register approach predates/bypasses citro3d; building on citro3d absorbs roughly the command-queue + render-target + swap third of its scope, which is priced in §7.)
- **One vertex shader:** MVP uniform × position, passthrough colour + texcoord0 + texcoord1. No lighting in shader — rd-vanilla lights on the CPU into vertex colours, exactly like Q3, so `glLight*` / `glMaterial*` / `glNormal*` / normal arrays are **not in the 91 and are not implemented**; if a stray call appears it links to a logged no-op stub so the link never fails silently in a release build.
- **Vertex format:** one interleaved format for every draw (immediate and client-array paths converge on it), so TEV/shader state never changes with the submission path.

### 2.10 Summary table

| Group | Entry points | Mark |
|---|---|---|
| State enable/disable | 3 (+ caps) | IMPLEMENT; rectangle/combiner/program caps DEAD |
| Immediate mode | 11 (+ MultiTexCoord) | IMPLEMENT |
| Client arrays | 10 | IMPLEMENT; LockArrays = fallback-with-semantics |
| Matrices + queries | 10 + 3 queries | IMPLEMENT |
| Textures | 12 | IMPLEMENT |
| Fixed-function state (incl. TexEnv, fog) | ~17 | IMPLEMENT; ClipPlane fallback |
| Framebuffer / misc | 9 | IMPLEMENT; ReadPixels cost-flagged |
| Display lists | 5 | FALLBACK (record/replay); glow list DEAD |
| Glow-only extension procs (§3) | ~10 | DEAD-BY-CAPABILITY, zero implementation |

Total distinct called entry points: **91**, per the measured inventory this plan is built from. Groups overlap in the source counting (e.g. `MultiTexCoord2fARB` sits with both immediate mode and textures); the 91 is the deduplicated total.

---

## 3. Capability story — what we tell the engine, and why it is honest

The capability story is set in two places: our `qglGetString(GL_EXTENSIONS)` answer and the hand-written `glConfig` in the GLimp-equivalent init (the pattern ioQuake3DS's `ctr_glimp.c` establishes: 400×240, colour 32, depth 24, stencil 8, stereo `qfalse`, texture compression `TC_NONE`, `textureEnvAddAvailable = qtrue`, `maxTextureSize = 256`).

### 3.1 What we report

| Item | Reported value | Grounding |
|---|---|---|
| `GL_VERSION` | `"1.1"` | The subset we implement is a GL 1.1-class dialect; the reference design reports the same and rd-vanilla's init parses it without drama |
| `GL_VENDOR` | Our own string (project name) | Never another project's identity string |
| `GL_RENDERER` | `"DMP PICA200 (clean-room GL subset)"` — final wording ours | Hardware truth |
| `GL_EXTENSIONS` | `"GL_ARB_multitexture GL_EXT_texture_env_add"` — and nothing else load-bearing | Multitexture: we implement exactly 2 units. Env-add: `GL_ADD` TexEnv is implemented (§2.6), and the GLimp pattern sets `textureEnvAddAvailable = qtrue` on exactly this basis |
| `GL_MAX_TEXTURE_UNITS_ARB` / active textures | **2** | PICA200 texture units 0 and 1 are the real units rd-vanilla's 2-unit dialect uses; TEV stages 2–5 are combiner stages, not texture units. **This is the honest number, not 4 and not 6.** |
| `GL_MAX_TEXTURE_SIZE` | **256** | Grounded in both read files: the reference library's revamp line reports 256 and ioQuake3DS's GLimp hard-codes 256 to match. Textures above the cap are downscaled by the renderer's own picmip/resample path once told the cap, defended by Spike C's texture policy |
| `glConfig.maxActiveTextures` | **2** | Same fact as above, in the field the glow gate reads (§3.2) |
| Texture compression | `TC_NONE` | No S3TC on PICA200; ETC1 is a load-time policy choice inside our texture manager, not a GL compression extension we advertise |
| Stereo | `stereoEnabled = qfalse` (Spike A) | Mono spike; §8 keeps the second eye possible |

**TO-VERIFY (flagged, not guessed):** exact citro3d-exposed limits we have not grounded from the read files — maximum texture size above 256 if we ever raise the cap (PICA200's architectural limit vs. the 256 the ecosystem ships), anisotropy support (we report none until verified), maximum LUT/fog table precision, and VRAM residency behaviour under the 178 MB RSF profile (§5.2). Each is an M0/M2 checklist item with a named owner milestone; none blocks the design, because the design reports only what the table above grounds.

### 3.2 The glow gate — the consequence that deletes a subsystem

Verified in `tr_init.cpp` (~line 662): dynamic glow is enabled **only if all** of the following hold —

1. `GL_NV`/`EXT_texture_rectangle` present, **and**
2. ARB vertex program present, **and**
3. `maxActiveTextures >= 4`, **and**
4. (NV register combiners with ≥2 general combiners **OR** ARB fragment program).

Our story fails every clause honestly: no rectangle textures, no ARB programs, maxActiveTextures = 2, no NV combiners, no ARB fragment program. Therefore:

- `g_bDynamicGlowSupported = false`, and **the renderer itself forces `r_DynamicGlow` to 0.** We do not patch the renderer, suppress a cvar, or special-case anything — the engine's own gate does it, because the capabilities genuinely are not there (dynamic glow is a framebuffer post-process; PICA200 fixed-function has no honest expression for it).
- The entire `tr_arb.cpp` path is **dead code under our story**: NV combiner procs (`qglCombinerInputNV` ×8, `qglFinalCombinerInputNV` ×4, `qglCombinerOutputNV` ×2, `qglCombinerParameteriNV`, `qglCombinerParameterfvNV`), ARB program procs (`qglBindProgramARB` ×4, `qglProgramStringARB` ×2, `qglGenProgramsARB` ×2, `qglDeleteProgramsARB` ×2, `qglProgramEnvParameter4fARB` ×5), rectangle-texture enables (×22), and the glow display list. **Zero implementation, zero stubs beyond link-satisfying no-ops where the linker demands a symbol.**
- `GL_COMBINE` TexEnv (×10 in the source count) is likewise never requested at runtime: rd-vanilla only reaches for COMBINE on the combiner/ARB path. Our `TexEnv` implementation handles the five classic modes (§2.6); a COMBINE request, if one ever arrives off-path, logs by shader name and falls back to MODULATE — it does not silently pass, and the classifier (§4) counts it.

### 3.3 What the census's glow shaders become

The shader census (§4) counts **659 shaders touched by the `glow` keyword, 467 of them glow-only** — their sole DEGRADES reason. With dynamic glow off by the gate, those shaders do not die: the `glow` keyword's static disposition is an **additive emissive stage approximation** — the emissive texture rendered additively at its authored intensity, without the framebuffer bloom pass. Census §1 names the expected population: lamps, switches, consoles — small emissive surfaces, where the approximation is close. Every glow shader gets this disposition **by name in Spike A's classification log** (§4.3), so the approximation set is auditable shader-by-shader, not a global hand-wave.

---

## 4. Shader translation plan

### 4.1 The raw material (Nate's real data — phase0/census.md §1)

Counted over Nate's own `base/` (all 3,391 shaders in `assets1.pk3`, 68 `.shader` files):

| Bucket | Shaders | Share |
|---|---|---|
| MAPS | 1,608 | 47.4% |
| DEGRADES | 1,782 | 52.6% |
| DIES | **0** | 0% |
| UNKNOWN | 1 | ~0% (a Raven test shader, `textures/tests/mirror_floor`) |

6,786 stages total. Stage distribution: 0 stages ×216 (sky/global-only), 1 ×946, 2 ×1,193, 3 ×787, 4 ×160, 5 ×81, 6 ×8. **249 shaders (7.3%) have ≥4 stages.**

Zero DIES by keyword inventory is the headline: nothing in retail JKA uses a shader feature that is architecturally impossible on PICA200. The 52.6% DEGRADES is **not** the number Spike A is judged on — the plan's kill line (>20% *visibly* degrading) is judged on the **exercised subset** in the Kejim + Tatooine flythroughs (§6, §9), and the bulk of DEGRADES is approximations (rgbGen waves, glow), not missing effects.

### 4.2 How a Q3 shader stage maps to hardware

- The engine parses `.shader` scripts as today. At load, our **classifier** assigns each shader a bucket (MAPS / DEGRADES / DIES) with named reasons; at render, the **translator** expresses each stage as either (a) a TEV stage program within the current draw, or (b) an additional multipass draw, per §4.4.
- Hardware budget: **PICA200 has 6 TEV stages.** A Q3 stage typically consumes 1 TEV stage (texture × colour/lightmap combine); the canonical world combine (texture × lightmap × vertex colour) is the base case, not the ceiling.
- Per-stage features map as follows: blend function → blend registers (per-draw state, so a stage whose blend differs from its neighbours forces a pass split); `rgbGen` / `alphaGen` → vertex-colour generation on CPU or a TEV constant, per form (§4.3); `tcMod` → CPU texcoord transform (the renderer already computes these on CPU); `tcGen` → CPU texcoord generation; depth func/write flags → fragment-op state per pass.

### 4.3 Per-bucket dispositions — every DEGRADES reason in the census

| Reason | Shaders | Disposition |
|---|---|---|
| `rgbgen` (arg-dependent forms) | 857 | **Approximate on CPU/TEV constant.** Wave forms (`sin`/`triangle`/`square`/`sawtooth`) evaluated per-frame into the stage's colour constant / vertex colour — the visual is the authored pulse, at frame-rate rather than per-pixel evaluation. Identity/vertex/exact forms MAP where the form is already expressible. Soft degradation; the largest bucket and the least visible. |
| `glow` | 659 (467 glow-only) | **Static disposition per §3.3:** additive emissive stage approximation, named per shader in the classification log. No bloom pass exists; the emissive surface itself renders. |
| `tcmod` forms | 160 | **CPU transform.** Scroll/scale/rotate MAP (renderer computes tcMod on CPU already). `turb` approximated by a time-varying scroll+scale of matched amplitude — named per shader. |
| `tcgen` forms | 158 | **CPU generation.** `base`/`lightmap` MAP. `environment` approximated by a view-dependent sphere-map texcoord computed per-vertex on CPU — correct silhouette behaviour, approximate interior reflection. `vector` forms MAP where linear. |
| `skyparms` | 101 | **Approximate.** Skybox faces render (MAPS as geometry+texture); the cloud-layer parallax layer is collapsed into the skybox texture pass — sky reads as sky, cloud depth is reduced. Named per shader. |
| `deformvertexes` | 49 | **CPU substitute or drop, per form (§8 prices the risk).** `wave` forms: CPU vertex displacement in the client-array path, amplitude/frequency from the shader — cost scales with surface vert count and is measured in M4. `autosprite`/`move` forms handled by their own rows / CPU transform. Any form whose CPU cost busts the frame on exercised content drops to the undisplaced surface, logged by name — a flat banner, not a missing one. |
| `alphagen` forms | 44 | As `rgbgen`: wave forms to per-frame alpha constant / vertex alpha; `portal` form belongs to the portal row below. |
| `surfacesprites` | 39 | **Geometry substitute.** Grass/reed sprites become camera-facing quads generated on CPU at surface-build time (the shape the effect already is, minus the shader keyword) — vertex cost counted in M4. |
| `videomap` | 13 | **RoQ-on-surface.** The RoQ decoder is carried (census: 14 `.roq` files, 123.5 MiB total in the data; decode is 1999-CPU-class software decode). The decoded frame uploads via `TexSubImage2D` (§2.5) at the clip's rate, throttled if M4's measurement demands it. The shader itself MAPS once its texture is a live texture. |
| `portal` | 6 | **Substitute, individually designed (§8).** True portal surfaces need a second scene pass into a texture. Six shaders only: each gets a named disposition — mirrored/flat reflective approximation via `CopyTexImage2D` from the previous frame where credible, else the nearest flat material, logged by name. No general portal system is built for 6 shaders in Spike A. |

The 1 UNKNOWN (`textures/tests/mirror_floor`, a Raven test shader — portal mirror, not shipping content) is classified DIES-by-irrelevance: logged, substituted flat, never exercised by shipping content.

### 4.4 The ≥4-stage multipass policy

249 shaders (7.3%) have ≥4 stages; PICA200 has 6 TEV stages, but TEV stages and Q3 stages are not 1:1 once blend splits and lightmap combines are counted. Policy:

1. Stages are packed into TEV programs greedily in authored order, while blend state and depth state stay constant across the packed group.
2. A blend/depth change, or TEV exhaustion, **splits the draw into an additional pass** over the same geometry (multipass), preserving authored order — Q3's own semantics are already order-dependent, so multipass is the faithful expression, not a hack.
3. Pass count per shader is recorded by the classifier; any shader exceeding **3 passes** is named in the log as a perf-watch item, and exercised ones are profiled in the flythrough harness before any stage-dropping is considered.
4. Stage-dropping (collapsing a minor stage) is a **last resort, per-shader, logged, and reversible** — it is how a shader moves from MAPS to DEGRADES, never a silent translator shortcut.

### 4.5 Classification logging

Every shader in exercised content — and, at load, every shader in the base set — produces one log line: name, bucket, reasons, pass count, disposition. Spike A's log carries the census (total / MAPS / DEGRADES / DIES with names) per the full plan §2.2 protocol. The log is the degradation budget's evidence: degradation is named per shader or it does not ship.

---

## 5. Design lessons — idea level only

Each lesson is phrased as a design decision for **our** layer. Nothing here is copied code; picaGL-derived items are ideas and gap-analyses only, per §1.2. ioQuake3DS items marked "borrowable" are GPL-2.0 platform code, credit in `THIRD_PARTY`.

### 5.1 From the picaGL design study (Round 2, task2)

| Studied idea / gap | Our design decision |
|---|---|
| Raw register-level backend (`GPUREG_*` writes, own GX queue, own command buffers) vs. building on citro3d | **Build on citro3d.** It absorbs command-queue, render-target, swap, and shader plumbing — roughly a third of the reference library's scope — and is the maintained path. We write GL semantics, not GPU plumbing. |
| One MVP vertex shader + hardware TEV for everything fragment-side; texture units 0–1 real, TEV 2–5 as combiner stages | **Adopt the shape.** One interleaved vertex format, one MVP shader, TEV programs for the five classic TexEnv modes × 2 units (§2.6, §2.9). It fits rd-vanilla because rd-vanilla lights on the CPU. |
| Immediate mode as fixed attributes accumulated and drawn | **Adopt, hardened:** accumulator → linear vertex buffer (§2.2), with assert-and-log on non-triangle primitives instead of silent fan reinterpretation. |
| State cached in a central struct, flushed at draw | **Adopt and extend:** shadow state + last-emitted diffing (§2.9), so redundant state costs nothing — the reference design caches; we also avoid re-emitting. |
| Gap: **no GL_COMBINE** (silently ignored) | **Requirement:** COMBINE requests log by name and fall back explicitly (§3.2); our capability story ensures the renderer does not request it on any live path. Silence is the bug, not the missing mode. |
| Gap: **USHORT indices only** (other types silently return) | **Requirement:** UINT accepted; narrowing path splits draws rather than truncating (§2.3). |
| Gap: **stencil wrap ops → KEEP** (silently) | **Requirement:** wrap ops implemented or CPU-split, disposition closed in M1 (§2.6). |
| Gap: **no mipmaps** (min filters collapse to base level; one extra level via display transfer for ≥128px) | **Requirement:** real mip chains at load (§2.5). Bandwidth and shimmer at JK's sightlines make this load-bearing. |
| Gap: **texture upload narrowness** (level 0 only; RGB/RGBA+UBYTE only; other pairs silently never exist) | **Requirement:** mip levels are the point above; format errors are real GL errors with the texture named (§2.5). |
| Gap: **ReadPixels stubbed empty** (its consumer commented out screenshots) | **Requirement:** real readback (§2.7) — save thumbnails are a shipping feature here. |
| Gap: **fog LUT hard-codes near/far**; `GetFloatv` returns modelview only; display lists stubbed | **Requirements:** fog from actual renderer parameters; full matrix queries; record/replay display lists (§2.4, §2.6, §2.8). |
| Gap: **no stereo** in stock form (a consumer fork added it as an extension) | **Requirement (negative):** do not design stereo in now; do not design it *out* either — present path takes an eye parameter from day one (§8). |
| Texture objects in a hash/fixed table, VRAM-first, Morton tiling on CPU at upload | **Adopt the shape** for our texture manager (§2.5), sized and logged from JK's actual residency. |

### 5.2 From the ioQuake3DS teardown (Round 2, task3)

ioQuake3DS is the only id Tech 3-family code that has ever shipped on this hardware. Its renderer is stock renderergl1 over an external GL library — proof the GL-layer route runs on hardware — and its platform layer is the transferable asset.

| Studied item | Our design decision |
|---|---|
| **RSF profile:** `SystemModeExt: 178MB`, `CpuSpeed: 804MHz`, L2 on, `CanAccessCore2: true` (New 3DS); 80 MB SystemMode on Old 3DS | **Adopt as the starting RSF** (borrowable as configuration, adjusted title/IDs). Note the full plan's product profile is the 176 MB-class APPMEMTYPE — M0 reconciles the two numbers in the actual RSF and the log states which one shipped; the heap discipline below is what makes either survivable. (JK is New-3DS-only per the full plan; the Old-3DS line is not a target.) |
| **Render thread on core 2**, LightEvent rendezvous: front end blocks only until the render thread *picks up* the command buffer; completion wait commented out; pacing from vsync + double buffering; 2 MB render-thread stack; New-3DS-only (Old 3DS renders on main) | **Adopt the split, knowingly.** Our GL layer's submission point (§2.3) is the cross-core boundary: the game side fills command/vertex buffers, the render thread on core 2 drains them through citro3d. We take the rendezvous semantics with eyes open — it is simpler and racier than a completion wait — and Spike A's frame split (CPU submit / GPU / vsync wait) is the instrument that tells us if the raciness costs anything. Borrowable as code behind OpenJK's GLimp-equivalent seam, with credit. |
| **NDSP channel 0 as a dumb pipe** under the stock software mixer: stereo PCM16 @ 22,050 Hz, one looping 4,096-sample linear buffer, submit = cache flush | **Adopt the pattern for the audio spike's drain** (full audio design is full plan §3.4, not Spike A): Raven's/OpenJK's mixer stays, the drain is one NDSP channel. Spike A itself is silent, but the GL layer must not assume the main core is free — the mixer runs there. |
| **Data layout:** CIA ships no RomFS data; user `.pk3`s under a compiled-in `sdmc:/` base dir; configs/saves/screenshots under the same tree | **Adopt exactly** — it is already Nate's patch-builder shape (BYO data, §1 of the full plan). Our layer's screenshot/readback path (§2.7) writes into that tree. |
| **Static linking:** `Sys_LoadDll` unimplemented; game/cgame compiled in / VM-only | **Confirms the full plan §1.3 decision:** SP game logic compiled natively into the binary; `GetGameAPI`/`GetRefAPI` loading becomes direct static calls. The GL layer is linked in from the start — there is no dynamic renderer module on device. |
| **Heap sizing from actual heap** (`Sys_CalcMemSizes` tiers; a complete Q3A world runs in a 52 MB hunk on this hardware) | **Adopt the approach, not the tiers:** JK's per-system peaks are Spike C's measurements; the GL layer's own allocations (vertex cache, texture residency, command buffers) are sized from the measured heap at init and logged, never hard-coded against a hoped-for profile. |
| **Wide mono ≠ stereo:** `gfxSetWide(true)` presents 400×240 at double horizontal density; no second eye is ever rendered | **Adopt as a warning label.** Wide mode is not partial stereo credit. Our present path (§8) keeps the eye parameter honest so Phase 2's stereo decision measures a real second pass. |
| **Hand-written honest `glConfig`** (advertises exactly what the hardware/library does) | **Adopt as doctrine** — it is §3 of this plan. |

What ioQuake3DS does **not** give us, stated so nobody over-reads it: no performance measurements anywhere, no Ghoul2 help (Q3 has none), no stereo evidence, no gyro precedent. Spike A measures its own numbers.

---

## 6. Build order & milestones

Staged so each milestone ends with evidence, not opinion. Hardware protocol per full plan §2.2: numbered build, Nate presses A, two scripted flythroughs (~40 s each), log + screenshot set to SD. Routes: **Kejim Post** (JK2's first level — mid-density, indoor/outdoor mix, early Ghoul2 content) and **Tatooine / Mos Eisley exterior** (JKA — wide-open, sky, long sightlines; the overdraw counterweight).

| Milestone | Work | Exit evidence |
|---|---|---|
| **M0 — Capability & skeleton** | `qgl.h` retargeted to our entry points; layer skeleton links under unmodified rd-vanilla; shadow state + state cache; software matrix stacks; `GetString`/`glConfig` capability story (§3) live; M0 audits closed: tessellation index width (grep), wrap-op usage (grep), LockArrays call conditionality, clip-plane call site identified. Clear + viewport + present via citro3d, mono 400×240. | Engine boots to a cleared frame on hardware; log line 1 = build number; capability log shows glow gate result (`g_bDynamicGlowSupported=false`, `r_DynamicGlow` forced 0 by the renderer); audit results in the milestone note. |
| **M1 — Fixed-function state core** | Enable/disable, blend/depth/alpha/stencil (incl. separate ops + wrap disposition), cull, scissor, colour mask, polygon offset, fog LUT from real parameters, TexEnv five modes × 2 units, display-list record/replay fallback, clip-plane disposition closed. | State test scene (dev-drawn quads exercising each state group) renders correctly in the screenshot set; every §2.6 group has a pass line in the log; no silent no-ops remain in the layer (grep for empty bodies returns only the DEAD set). |
| **M2 — Textures & world** | Texture manager (Morton tiling, VRAM-first, real mip chains, 256 cap + picmip path), BSP world rendering with lightmaps (texture × lightmap × vertex colour), skybox, client-array hot path + vertex cache. Texture policy from Spike C wired in. | Kejim Post flythrough renders the world recognisably end-to-end; frame split (CPU submit / GPU / vsync wait) in the log; texture residency + high-water marks logged against the 40 MB ceiling; screenshot set at scripted route points. |
| **M3 — Entities & Ghoul2 (static)** | Immediate-mode path complete; sprites; static-posed Ghoul2 models through the same backend (animation CPU cost is Spike B's; Spike A draws posed models so renderer cost is isolated); dynamic-light cap (config-set count, nearest-first) implemented and counted. | Tatooine flythrough renders with models in frame; triangles + draw calls per frame in both route logs; dynamic-light peak per route logged. |
| **M4 — Shader translator + classifier** | Full §4 translator: per-stage TEV packing + multipass policy, every §4.3 disposition implemented (rgbGen/alphaGen forms, glow static disposition, tcMod/tcGen, skyparms, deformVertexes CPU substitute, surfaceSprites geometry, videomap hookup, portal substitutes), per-shader classification log; `CopyTex*` paths; `ReadPixels` implemented and cost-measured. | Classification log over both routes' exercised shaders (total / MAPS / DEGRADES / DIES, named); screenshot set is the degradation evidence; deformVertexes CPU cost and ReadPixels stall cost appear as named lines in the frame split. |
| **M5 — Flythrough harness & verdict** | Scripted camera paths for both routes frozen (same route every build, per full plan §2.2.3); screenshot capture at scripted points; full Spike A protocol run on Nate's hardware; bands judged (§9). | `jkp0-a-log.txt`: per route — distinct-frames FPS / AVG ms / MAX ms, frame-time split, triangles + draw calls, shader census of exercised content, dynamic-light peak; screenshot set delivered; verdict against §9 written in the Phase 0 exit report. |

Order note: M2 and M3 can interleave once M1 lands; M4's classifier lands early in its milestone (it is a load-time tool) so the exercised-shader census exists before the last dispositions are tuned. Nothing after M0 waits on Spike B or C — Spike A runs parallel to B by design (full plan §2), and C's texture policy arrives as configuration, not code coupling.

---

## 7. Price

**Research figure (Round 2, task2 §6):** a clean-room GL-subset layer of this class at **~5–9 weeks FTE** for one experienced 3DS developer (core layer 3–5 weeks to "Q3-class scene renders correctly"; JK hardening +2–4 weeks; stereo +~1 week, excluded here — Phase 2). Calibration offered there: the reference library itself went from initial commit to carrying a full Q3 port within a year as a side project, and its worthwhile revision was one concentrated ~4-month part-time series — consistent with the FTE range.

**Refined figure for this plan: 5–7 weeks FTE** to Spike A verdict (M0–M5), decomposed:

| Milestone | FTE | Why this size |
|---|---|---|
| M0 capability & skeleton | 0.5 wk | citro3d absorbs context/present/queue; the work is the seam, the shadow state, and four small audits |
| M1 fixed-function state | 1 wk | Many functions, one mechanism (shadow → diff → emit); fog LUT and stencil completeness are the careful parts |
| M2 textures & world | 1.5 wk | Texture manager + mip chain + lightmap combine is the layer's centre of mass |
| M3 entities & Ghoul2 static | 0.5–1 wk | Mostly the immediate-mode path and draw plumbing once M2's submission exists |
| M4 shader translator + classifier | 1–1.5 wk | Ten named dispositions (§4.3); classifier is cheap, deformVertexes and portal substitutes are the variance |
| M5 harness & verdict | 0.5 wk | Scripted routes + screenshot plumbing; the hardware runs are Nate's ~2 minutes, not dev weeks |
| **Total** | **5–7 wk FTE** | (2–3.5 months at hobby pace, by the research figure's own conversion) |

**Why the refinement lands below the research top end:**

- **Dead-by-capability savings are real and counted:** the glow subsystem (NV combiners, ARB vertex/fragment programs, rectangle textures, glow list, and the renderer's own glow bookkeeping) is ~10 extension entry points plus a whole renderer path we implement *zero* of, because §3's capability story is honest. In a naive port this is the single scariest subsystem; here it is a `glConfig` paragraph.
- **citro3d absorbs ~a third** of the reference library's scope (command queue, render targets, swap, shader plumbing) — already reflected in the research figure's core estimate, and confirmed by our M0/M1 sizing.
- **The surface is measured, not feared:** 91 called entry points, grouped, with frequencies. There is no "and then we discover the renderer also uses…" line item of unknown size; the inventory *is* the scope.
- **Display lists shrank on inspection:** 5 entry points, 3 call sites, one of them dead — a record/replay fallback, not a display-list system.

**Assumptions stated:** one developer who already knows citro3d/PICA200 and the Q3 renderer family; Spike C's texture policy and Spike B's capped renderer proceed in parallel and do not block M0–M3; Nate's hardware verdicts arrive at his normal pace and are not counted as dev time; no stereo in this price.

**What would change the price:**

- **Up:** deformVertexes CPU substitution proving expensive on exercised content and needing a tessellation-level rework (+~1 wk); portal surfaces demanding a real second pass instead of substitutes (+~1 wk for 6 shaders — which is why §4.3 substitutes first); `ReadPixels` cost forcing a framebuffer-copy redesign for save thumbnails (+days); an M0 audit surprise (e.g. unconditional LockArrays semantics heavier than §2.3's pin model, or a wrap-op pattern needing pass splitting throughout).
- **Down:** exercised-shader census in M4 showing the ≥4-stage multipass set is barely exercised on the two routes (less tuning); JK2's dialect (Phase 3) reusing this layer unchanged — expected, and already the full plan's Phase 3 discount, not counted here.

---

## 8. Risks & open verifications

| # | Risk / verification | State & handling |
|---|---|---|
| R1 | **deformVertexes CPU substitute cost** — 49 shaders; wave displacement in the client-array path scales with surface vert count, on the same core as everything else | Measured as a named frame-split line in M4. Fallback per form: undisplaced surface, logged. If exercised cost busts the frame, the disposition re-cuts in the Phase 0 exit report with numbers, not adjectives. |
| R2 | **Portal surfaces** — 6 shaders; true portals need a second scene render into texture | Substitutes first (§4.3), each named. A real portal pass is a priced option (+~1 wk, §7), decided only if an exercised portal is a signature surface. The 1 UNKNOWN test shader is not shipping content and drives nothing. |
| R3 | **videomap / RoQ surfaces** — 13 shaders; RoQ decode is software, and its frames upload through `TexSubImage2D` | Decoder carry-over is bounded (14 files, 123.5 MiB, census §2). Upload rate throttling is the lever if M4 measures a stall. RoQ *video* playback outside surfaces is the full plan §6.1 inventory item, not Spike A's. |
| R4 | **LockArraysEXT semantics** — 5+5 call sites; the extension is not advertised, yet the calls exist | M0 audit determines conditionality. §2.3's pin-in-cache model is the designed behaviour if they are unconditional; the milestone does not close until the audit answer is in the log. |
| R5 | **ReadPixels cost** — save thumbnails + screenshots stall the GPU pipeline by nature | Implemented (§2.7), cost measured in M4, call sites audited so nothing per-frame depends on it. Dev screenshot capture (M5) may pay the stall freely; the shipping thumbnail path pays it once per save, behind the save UI. |
| R6 | **Stereo later (Phase 2 decision)** — a second eye roughly doubles the render share | Not precluded: present takes an eye parameter from M0; no state in the layer assumes a single framebuffer; the frame split reports GPU share separately so Phase 2's stereo gate (full plan §4.4) can price the second pass from Spike A's own numbers. No stereo code is written in Spike A. |
| R7 | **Texture cap friction** — 256 is the ecosystem-proven cap; JK art authored above it will soften under picmip | Accepted and visible: Spike C's policy decision (full plan §2.1, D7) owns the quality call with load-time numbers. TO-VERIFY: whether a higher cap is safe on real PICA200 residency — flagged §3.1, not assumed. |
| R8 | **The exercised subset differs from the census** — 52.6% raw DEGRADES says nothing about the two routes | By design: §9 judges the exercised census from M4/M5 logs only. A route surprise (a DEGRADES-heavy shader dominating Tatooine) is a STOP-band conversation with screenshots, not a silent ship. |
| R9 | **Ghoul2 tessellation volume** — models reach GL through the same backend machinery, but at JK's vert counts (~3,000 verts / 53 bones per engaged NPC at LOD0, census §3) | Renderer-side submission cost is M3's measurement with static poses; skinning CPU cost is Spike B's. If M3's draw submission alone is heavy, the vertex-cache policy (§2.3) is the first lever. |
| R10 | **Unadvertised-extension drift** — any rd-vanilla path that probes an extension we have not considered and degrades badly on its absence | M0 includes a full probe audit: every extension/capability check in rd-vanilla's init, tabulated against §3's answers, so the capability story is complete by construction, not by discovery. |

---

## 9. Acceptance — Spike A's exit criteria

Restated from the full plan §2.2, as this plan's binding exit criteria. Judged on the M5 hardware run: both flythrough routes (Kejim Post + Tatooine), log `jkp0-a-log.txt` plus the screenshot set as evidence.

**PASS — all of:**

- Median frame **≤25 ms on both routes** (leaving ~8 ms of the 33.3 ms frame for the logic Spike B measures), **and**
- **≤10% of exercised shaders in DEGRADES, ≤2% in DIES**, with **none of the DIES being a signature effect** (saber blade/glow, Force lightning), **and**
- The route's 60-fit percentage is reported. If the median lands **≤16.7 ms**, that is a PASS with a flag: the full plan §2.0 frame-rate gate conversation reopens with evidence in hand — the best outcome Phase 0 can produce.

**STOP-AND-DECIDE — any of:**

- Median frame **25–33.3 ms**, or
- DEGRADES **10–20%** of exercised shaders, or
- A signature effect in DIES **with** a credible approximation design not yet built.

Nate decides whether the tuning / approximation programme is priced in. The spike's job in this band is evidence: logs, screenshots, named shaders.

**FAIL — either of (the audit's kill lines):**

- Median **<20 FPS on Kejim Post** with nothing else running, or
- **>20% of base-game shader scripts visibly degrading** in the flythroughs.

Either says the translation tax is structural, and Phase 0 stops and reports at Phase 0 prices.

---

*End of plan. Sources: full plan §2.2 (Spike A definition and bands); phase0/census.md §1 (shader census on Nate's real data); Round 2 task2 (picaGL design study — ideas level only, §1.2) and task3 (ioQuake3DS teardown); the measured 91-function rd-vanilla call inventory and the verified glow gate in `tr_init.cpp`, both gathered this pass.*

---

## Amendments — M0 audits (Phase 2, Lane A; full doc: phase2/gl-layer/docs/m0-audits.md)

Recorded so the plan of record stays true; where these conflict with the body above, these win.

1. **Inventory is 92 link symbols, 91 live-used** (different composition from the raw count): qglArrayElement exists (callback-passed, tr_shade.cpp:197); qglGetDoublev's only site is commented out. §1.3's "373 defines" is 335 defines + 38 extern PFNs.
2. **§2.2/§2.3 priority swap:** under §3's capability story, R_DrawElements resolves to the strip path (Begin + ArrayElement + End) — immediate mode is the tessellation hot path; DrawElements is normally never called; LockArrays pin semantics are CUT (calls are conditional + NULL-guarded and never execute without the extension advertised).
3. **§2.8 display-list record/replay is CUT:** the only list ever compiled is the dead NV-combiner glow list; log-once no-ops are the final disposition.
4. **Stencil wrap ops are live** (tr_shadows.cpp:356–357) via the glStencilOpSeparate proc probe — implementing wrap ops + separate ops is an M1 requirement, not a disposition to close by fallback.
5. **GL_QUADS via DrawArrays is a live path** (quicksprite flush) — quad→triangle conversion is required in all submission paths, superseding §2.2's assert-and-log for QUADS.
6. **§5.1 premise flags (from the task2 cross-check):** F1 — task2's "ioQuake proves USHORT indices are compatible" does not transfer to rd-vanilla (it submits GL_UNSIGNED_INT; narrowing is safe only because tess batches cap <1,000 verts). F2 — task2's premise "rd-vanilla uses no display lists" is wrong; the §2.8 conclusion survives via the capability story, not via that premise. All other §5.1 design lessons verified as supported by task2's document. No picaGL source was opened for this check — document only, per §1.2.
7. **Clip plane** (§2.1/§2.6) is the portal-view clip (tr_backend.cpp:564); no substitute exists. The logged fallback stands for Spike A; a real portal clip is future work tied to the §4.3 portal dispositions.
