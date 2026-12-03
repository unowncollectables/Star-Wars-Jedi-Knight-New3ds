# Lane C — GPU Skinning Feasibility on the New 3DS PICA200

**Project:** Jedi Knight: Jedi Academy (first) / Jedi Outcast — New 3DS port of OpenJK
**Question:** Can Ghoul2 skinning move to the PICA200 GPU, in what form, and at what cost to Spike A?
**Date basis:** Dec 3, 2026. Local sources: Spike A scope (`phase1/spike-a-gl-scope.md`), Round 2 task6
(`~/workspace/research_notes/jedi-knight-deep/round2/task6-ghoul2-cost.md`), Jak Phase 0 citro3d work
(`~/workspace/jak-3ds-port/phase0/spike2/`), this VM's devkitPro install (`/opt/devkitpro`, citro3d 1.7.1
headers, `picasso` binary present in `/opt/devkitpro/tools/bin/`). Web sources cited per fact.

---

## Verdict up front

**FEASIBLE — in reduced form.** The Round 2 warning that JAVITA's design "does not port" is
**wrong in its strong form and right in its weak form**:

- **Wrong:** PICA200 is *not* a fixed-function-only vertex pipe. It has a fully programmable,
  vs_3_0-class vertex shader with **relative (indexed) uniform addressing driven by an address
  register that a per-vertex attribute can set** (`MOVA` from an input register, then a
  relatively-addressed uniform fetch). That is exactly the mechanism JAVITA's palette skinning
  needs. Attribute-driven palette fetch is possible on this hardware.
- **Right:** JAVITA's *palette size* does not port. Vita gives it 86 bones × 3 float4 in one
  draw; PICA200 has **96 float4 uniforms total**, shared with everything else the shader needs.
  The workable shape is **per-surface bone subsets**: Ghoul2 already caps a surface at
  **32 bone references** (`iMAX_G2_BONEREFS_PER_SURFACE`, task6 §3.1), and 28–30 of those fit
  in one draw alongside the MVP. Surfaces above the fit fall back to CPU skinning, per surface,
  exactly as JAVITA falls back per surface on classification failure.
- The deciding hardware facts are §1.2 (96 uniforms) and §1.3 (MOVA + relative addressing).
  Everything else is engineering.

This is a Spike-B-shaped item (animation cost), not a Spike A blocker — see §4 for the cost delta.

---

## 1. PICA200 vertex shader unit facts

### 1.1 Programmable, custom shaders via picasso — YES

- PICA200 vertex (and geometry) shaders are user-programmable; homebrew assembles them with
  **picasso** (devkitPro's PICA200 shader assembler) into `.shbin`/DVLB binaries loaded through
  citro3d/libctru (`DVLB_ParseFile`, `shaderProgramSetVsh`, `C3D_BindProgram`).
  Sources: 3dbrew, *Homebrew Libraries and Tools* (picasso = "Homebrew PICA200 shader assembler");
  local proof — the Jak project's Spike 2 skeleton is a hand-written picasso vertex shader
  (`.fvec projection[4], modelView[4]`, `dp4` matrix multiply) running through citro3d on this
  exact pattern (`~/workspace/jak-3ds-port/phase0/spike2/source/vshader.v.pica`, `main.c`).
- Shader limits (reverse-engineered, 3dbrew): ≤512 instructions, ≤128 operand descriptors
  (debug info from *Ironfall: Invasion*'s code.bin). A 4-weight skinning kernel is ~40–60
  instructions (§2.0) — nowhere near the cap.
  Source: 3dbrew, *GPU/Shader Instruction Set*, Overview.
- There is **no programmable fragment shader** — fragment work is the fixed-function TEV
  combiner chain. Irrelevant to skinning (a vertex-stage job), but it is why the Spike A GL
  layer's "one MVP vertex shader + TEV" shape is the norm, and why a skinning shader is a
  *second vertex program*, not a fragment change.

### 1.2 Uniforms: 96 float4 — the hard budget

- **96 float[4] uniform registers (c0–c95)**, plus 4 int[4] (i0–i3) and boolean registers
  (3dbrew's current revision says 16 bools packed; older revisions said b0–b7 — the float
  count, the one that matters here, is consistent across revisions and implementations).
  Sources: 3dbrew, *GPU/Shader Instruction Set*, Registers ("There are 96 float[4] uniform
  registers (c0-c95)"); citro3d headers, local install: `C3D_FVUNIF_COUNT 96`,
  `C3D_IVUNIF_COUNT 4` (`/opt/devkitpro/libctru/include/c3d/uniforms.h`, also
  https://oreo639.github.io/citro3d/uniforms_8h.html); Panda3DS shader-system documentation
  (96 vec4 float uniforms, f24 internal format).
- Uniform precision is **float24-class** (1 sign / 7 exponent / 16 explicit mantissa bits per
  3dbrew's floating-point notes; Panda3DS concurs, f24). Bone matrices survive this fine for
  rendering; it is one more reason GPU-skinned positions should never feed gameplay/collision
  (they don't — §4.3).
- citro3d uploads uniforms through the command buffer (`C3D_FVUnifMtx3x4`,
  `C3D_FVUnifWritePtr`, `C3D_UpdateUniforms`) — an upload is CPU work + command-buffer space,
  not free. The Jak renderer research makes the same point: "uniform upload also consumes
  command-buffer space and CPU time" (`~/workspace/research_notes/jak-deep/stream3-renderer-data.md` §3.3).

### 1.3 Indexed uniform access: YES — attribute → MOVA → relative fetch (the deciding fact)

The instruction set is "heavily inspired by Microsoft's vs_3_0" (3dbrew), and it kept
vs_3_0's indexed-constant mechanism:

- **Three address registers:** `a0.x`, `a0.y`, and `aL` (loop counter). For format-1
  instructions, when the instruction's IDX field ≠ 0, the selected address register's value is
  **added to SRC1's register index**. Worked example from 3dbrew: IDX=2, `a0.y=3`, SRC1=`c8`
  → the instruction reads **c11**. Relative addressing applies **only to vector uniform
  (constant) registers**; applied to an input/temporary register it is ignored (read as zero).
  Source: 3dbrew, *GPU/Shader Instruction Set*, "Relative addressing" (quoted in research log).
- **`a0` is set by `MOVA`**: "Move to address register; casts the float value given by SRC1
  to an integer (truncating) and assigns it to (a0.x, a0.y)". `MOVA` is a format-1u (unary)
  instruction whose SRC1 field is 7 bits — the same field width that addresses input
  registers v0–v15, temporaries r0–r15, and uniforms c0–c95 (SRC mapping table, ibid.).
  So SRC1 of `MOVA` can be a **per-vertex input attribute register**: load the vertex's bone
  index into an attribute, `MOVA a0.x, boneIndexAttr`, then fetch `palette[base + a0.x]`.
  That is true attribute-driven indexing, not loop-index-only indexing. (The older 3dbrew
  revision's MOVA wording said "float uniform given by SRC1"; the current revision says
  "float value", and emulator implementations — e.g. the Azahar-lineage shader interpreters —
  implement MOVA over the general SRC1 path. The one residual risk is a hardware quirk in
  this exact path, which is why §4.2 puts a 2–3-day hardware micro-test first, before any
  design commitment beyond this audit.)
- **Picasso expresses it.** devkitPro/picasso supports relative-address operands of the form
  `uniform[a.x + offset]` — picasso issue #24 ("Throw an error when putting the relative
  address constant offset on the wrong side") is entirely about the `[a.x+1]` vs `[1+a.x]`
  syntax of this feature, i.e. the feature exists and is used.
  Source: https://github.com/devkitPro/picasso/issues/24
- **Which operand can be indexed matters, and it works out.** In format 1, only **SRC1**
  (7-bit, uniform-capable) carries an IDX field; SRC2 is 5-bit (inputs/temporaries only).
  Skinning's core op is `DP4 skinned, paletteRow[relative], position` — palette row in SRC1,
  position attribute in SRC2. That fits the encoding exactly. (Format-1i swaps the indexed
  slot to SRC2; MAD/MADI offer an indexed SRC2/SRC3 respectively — alternate shapes exist if
  an accumulation form is preferred.)
- **One index at a time.** There are only two general address components (a0.x, a0.y). A
  4-weight vertex needs its four palette fetches done as a sequence: set a0.x from index 0,
  fetch/accumulate; set from index 1; etc. (or use a0.x/a0.y to pipeline two). No gather,
  no simultaneous multi-index fetch. Cost is instructions per vertex on the GPU, not CPU —
  acceptable, but it rules out any "one instruction skins the vertex" fantasy.

### 1.4 Attributes: count and formats are not a constraint

- Shader input registers **v0–v15** (16); citro3d attribute loaders cap at **12 attributes /
  12 buffers** (`TooManyAttributes`, "max 12 supported", citro3d-rs error docs mirroring the
  C library; C side: `AttrInfo_AddLoader(info, regId, format, count)` in local
  `/opt/devkitpro/libctru/include/c3d/attribs.h`).
- Attribute formats: `GPU_FLOAT`, `GPU_BYTE`, `GPU_UNSIGNED_BYTE`, `GPU_SHORT` (1–4
  components). Byte/short attributes are delivered to the shader as floats — so bone indices
  can ride as a u8×4 attribute and arrive as float values ready for `MOVA`, the same trick
  JAVITA uses (it stores `bone*3`, the palette row, in a u8 — §2.0 adopts this verbatim).
- A skinned vertex needs: position (f32×3), normal (f32×3 or s8×4), texcoord (f32×2),
  bone indices (u8×4), bone weights (u8×4 or u16×4), optionally vertex colour (u8×4) —
  **5–6 attributes**, half the loader budget. Vertex size ≈ 32–40 B, comparable to JAVITA's
  28/32/36 B strides (task6 §1.3).

### 1.5 What the shader cannot do (bounds of the design)

- No texture fetch in the vertex shader, no shader storage buffers, no way to read a large
  palette from memory — **uniforms are the only palette store**. This is the real content of
  the Round 2 warning, and §1.2's number is its whole force.
- No per-vertex branching cost model worth fearing at this kernel size, but also no early-out
  that helps: every vertex pays for the shader's worst weight class unless surfaces are
  split into 1/2/4-weight shader variants (JAVITA's classification — adopt it, §2.0).

---

## 2. The workable shapes

### 2.0 The primary shape: per-surface palette subsets in a dedicated skinning shader (RECOMMENDED)

Direct transplant of JAVITA's architecture (task6 §1.3), resized to the 96-uniform budget:

1. **Load time (per model, all LODs):** build GPU vertex buffers in bind pose — position,
   normal, texcoord, bone-index attribute (surface-local slot × 3, pre-multiplied as JAVITA
   does), weight attribute — and classify each surface 1/2/4-weight (`SkinClassify`'s job).
   Surfaces referencing a bone outside the skeleton, or otherwise unclassifiable, stay CPU.
2. **Per draw (per surface, per character):** CPU uploads that surface's bone subset as
   3×4 palette rows into the skinning shader's uniforms; shader does, per weight:
   `MOVA` from the index attribute → 3× `DP4` (position) + 3× `DP3` (normal, bone-0-only
   normal rotation if we copy JAVITA's deliberate approximation, or full per-weight normal
   blend — GPU instructions are not our scarce resource; decide on visual grounds) →
   weight-multiply-accumulate; then one MVP `DP4`×4 on the blended result.
3. **Uniform arithmetic (the fit):**

   | Consumer | vec4s |
   |---|---|
   | MVP (projection × modelview, applied post-blend) | 4 |
   | Fog / light / misc constants (reserve) | 2–4 |
   | **Left for palette** | **88–90** |
   | **Bones per draw at 3 rows/bone** | **29–30** |

   Ghoul2's own cap is **32 bone refs per surface** (task6 §3.1), so the expected case is:
   most surfaces fit in one draw; a surface referencing 31–32 bones either splits into two
   draws by triangle/bone partition (fiddly, defer) or — the honest v1 — **falls back to
   CPU skinning for that surface**. Per-surface fallback is already JAVITA's failure mode;
   a humanoid's high-ref surfaces are typically the torso/head, i.e. few surfaces, and the
   CPU cost of skinning just those is a fraction of the model's total.
   Folding the model transform into the bones instead (palette becomes 4 rows/bone in clip
   space) is *worse*: 96/4 = 24 bones and no MVP line. Keep bones in entity space, MVP in
   the shader, as JAVITA does (its palette is likewise pre-MVP; its shader folds
   lighting/fog/env into variants — our TEV/lighting model differs, see §4.1).
4. **Expected CPU saving:** removes the **render-skin term entirely** for GPU-classified
   surfaces — per task6 §3, the dominant Ghoul2 term (~0.28 ms/NPC/frame at LOD0 in the
   code-derived model; the on-hardware scalar-reference measurement that prompted this lane
   is ~6.5 ms/NPC all-in, with the harness-vs-real audit still open — either way, render
   skin is the term that scales with verts × weights, and it is the term that leaves the CPU).
   What replaces it on CPU: palette compose for the subset (the bones are already evaluated
   by the skeleton stage; this is a remap+copy of ≤30 × 48 B ≈ 1.4 KB per surface-draw) plus
   the citro3d uniform upload through the command buffer. At ~10–20 surfaces × 8 NPCs that
   is ~80–160 palette uploads/frame ≈ 115–230 KB of uniform traffic/frame — real, budgeted,
   and roughly two orders of magnitude below the vertex traffic it replaces. Draw calls do
   **not** increase vs the CPU path (one draw per surface either way), except that the
   shadow pass becomes a second cheap draw with the same palette instead of a second full
   CPU skin — task6 §3.2's "shadow re-skin" term also largely evaporates.
5. **The catches:** (a) uniform-upload traffic scales with surfaces × characters, so crowd
   frames pay it at crowd scale — mitigations: skip palette re-upload when the same
   character+surface is drawn again in the frame (shadow pass) via a pointer-keyed cache,
   exactly JAVITA's 64-slot palette cache idea; (b) the skinning shader is a second vertex
   program with its own attribute format, so skinned draws cannot share the GL layer's
   single interleaved format (§4.1); (c) f24 uniform precision — visually fine, never
   feed it back into gameplay (nothing does).

### 2.1 (b) 1-bone rigid on GPU + CPU for multi-weight verts

Split each surface at load into a rigid submesh (verts with one dominant/only bone) drawn
with a per-draw single-bone (or few-bone) transform, and a CPU-skinned remainder.
**Saving:** partial and unpredictable — task6 estimates mean weights/vertex W̄ ≈ 1.3–2.0 for
humanoids, i.e. a large share of verts are already 1-weight, so the rigid share might carry
50–70% of verts; but it pays *both* pipelines' fixed costs, doubles the draw count per
surface, and keeps a CPU skin pass (with its tessellation writeback) alive for every
character. **Catch:** worst complexity-to-saving ratio of the options. Only worth it if
§2.0's micro-test fails — as a degraded fallback it still proves the MOVA path. Not recommended as the plan.

### 2.2 (c) Pre-skinned LOD impostors / half-rate CPU skinning

Not GPU skinning at all: far NPCs re-skinned at 15 Hz (or posed into a small set of
pre-baked frames) while near NPCs skin every frame. This is task6 checklist item 10
(half-rate skinning, size M, no precedent) and it **stacks** with §2.0 rather than competing:
GPU-skin the near/full-rate set, half-rate the far set on whichever path. **Saving:** up to
half the far set's Stage A+B. **Catch:** saber traces must never consume a stale pose —
restrict to non-combatants (task6's own caveat). Keep as a complementary Spike B lever,
not as this lane's answer.

### 2.3 (d) Other hardware shapes considered and rejected

- **Geometry-shader skinning:** PICA200 has a geometry unit, but it shares the same uniform
  file and register model; it buys nothing for per-vertex palette fetch and costs the
  primitive-emit path. No.
- **Palette-as-texture / LUT tricks:** no vertex texture fetch (§1.5). No.
- **Fixed-function "skinning":** PICA200 has none — no matrix-palette fixed function exists
  to fall back to (this much of the folk picture is true). The programmable path in §1.3 is
  the only GPU path, which is why the MOVA fact decides the whole lane.

---

## 3. Precedents

| Claim | Status |
|---|---|
| **Bash-09/3ds-rust (homebrew, public)** — a Rust/citro3d glTF viewer doing GPU skinning on real 3DS hardware. Its README states the model "must have a maximum of 18 bones, as that is the limit I've set in the shader (**physical limit of the GPU with the current implementation is ~20 bones**)", bone influence capped at 3. | **VERIFIED existence + working code** (project README, github.com/Bash-09/3ds-rust via search cache). The ~20-bone figure independently corroborates §2.0's arithmetic: that implementation evidently spends 4 vec4/bone (4×4 matrices: 20×4 = 80, + MVP/lights ≈ 96), where our 3×4 palette buys ~30. This is the strongest precedent: the §1.3 mechanism, running, in public homebrew. |
| **sh23ds (homebrew Silent Hill 2 port, public)** — native 3DS port in C on libctru/citro3d whose renderer carries a dedicated `skin_shbin.h` shader alongside its world shader for skeletal character models (`chr.c`). | **VERIFIED existence of a skin shader in a shipping homebrew port** (project docs/code map via DeepWiki). Its shader internals were not read for this lane, so it is cited as existence, not as a mechanism reference. |
| **JAVITA (Vita)** — the design §2.0 transplants. | Verified from source in task6 §1.3. Not a PICA200 precedent; the architecture reference. |
| **Capcom MT Framework Mobile (Monster Hunter 3U/4, Resident Evil Revelations) "does GPU skinning on 3DS"** | **RUMOUR — NOT VERIFIED, do not cite as precedent.** What is documented: MTF Mobile powers those titles (Wikipedia's MT Framework title table, box-art sourced), and the titles plainly render skinned characters/monsters at high frame rates in stereo. No public Capcom paper, patent, interview, or reverse-engineering write-up found by this lane states *where* skinning runs on the 3DS build. Skinned characters at 60 fps is equally consistent with disciplined CPU skinning on the ARM11 (the route every documented 3DS engine of the era took) — the performance proves the *budget* is survivable, not the *placement*. Treat any "Capcom did GPU skinning on PICA200" claim as folklore until a primary source appears. |
| Commercial 3DS titles generally | No other primary-source GPU-skinning claim was found. The honest summary: GPU skinning on PICA200 is **demonstrated in homebrew, undocumented in commercial titles** — which cuts both ways (no commercial proof it scales to JK crowds; also no commercial team was working under homebrew's citro3d/picasso constraints and disclosure habits). |

---

## 4. Cost to the Spike A plan

### 4.1 Where it lives: behind the Ghoul2 seam, NOT through the GL layer

- Spike A's GL layer is deliberately a fixed-function dialect: it reports **no ARB vertex
  program** (§3.2 of the scope — that is what kills the glow path), and its cross-cutting
  design assumes **one MVP vertex shader and one interleaved vertex format for every draw**
  (scope §2.9). GPU skinning cannot be expressed *through* that GL surface without lying in
  the capability story — and the capability story's honesty is load-bearing for the glow gate.
- So skinning lives **renderer-internal, behind the Ghoul2 seam**: rd-vanilla's Ghoul2
  backend (`RB_SurfaceGhoul` and friends) already decides per surface how verts get
  transformed before submission. The GPU path replaces that per-surface decision — bind the
  skinning program + the surface's static GPU buffer + upload the palette, instead of
  CPU-skinning into the tessellation arrays. The GL layer's only exposure is a narrow
  internal door: "bind alternate vertex program + attribute format for this draw" — a
  backend capability, not a GL extension, not advertised in `GL_EXTENSIONS`, invisible to
  the renderer's capability probes. JAVITA's integration has exactly this shape
  (`RB_GpuSkinAdd` batches beside the normal shade path; eligibility gates are internal).
- Consequence for the GL layer's invariants: §2.9's "one vertex shader / one format" becomes
  "one vertex shader for the GL path; the Ghoul2 backend owns a second program + format."
  That is a sentence change in the scope, not a redesign — the state cache must simply treat
  program/attribute-format as state it can switch and restore, which it already must do for
  any backend-internal pass.

### 4.2 What it does to milestones and price

Spike A's price is 5–7 weeks FTE (scope §7). GPU skinning should **not** be folded into
Spike A's verdict path — Spike A exists to price the *world* renderer, and its M3 already
isolates renderer cost by drawing **static-posed** Ghoul2 models (scope §6, M3) precisely so
animation cost stays Spike B's problem. Recommended accounting:

| Item | Delta |
|---|---|
| **Hardware micro-test** (new, gates everything): one picasso shader, MOVA-from-attribute + relative palette fetch, 4-weight blend, on Nate's hardware; Azahar cross-check. Kills the §1.3 residual risk (MOVA source-operand quirk / f24 surprise) before any design is built on it. | **2–3 days**, can run inside M0/M1 slack; result is a named log line either way |
| Load-time GPU buffer build + surface classification (JAVITA's `R_GpuSkinBuildModel` analogue, resized) | ~0.5–1 wk |
| Skinning shader family (1/2/4-weight variants) + palette upload/cache + per-surface eligibility & CPU fallback wiring behind the Ghoul2 seam | ~1–1.5 wk |
| Crowd validation (6–8 saber NPCs, palette-upload traffic measured in the frame split; shadow-pass reuse) | ~0.5 wk, inside Spike B's crowd work |
| **Total if pursued** | **+2–3 weeks FTE, charged to Spike B**, Spike A's 5–7 wk and its M0–M5 exit criteria **unchanged** |

If Nate instead orders it *inside* Spike A: M3 grows from 0.5–1 wk to ~2.5–3.5 wk
(static Ghoul2 + GPU path + fallback), and the total becomes **~7.5–9.5 weeks** — not
recommended; it couples the world-render verdict to the riskiest single mechanism in the
programme for no evidence benefit, since M3's static-pose measurement plus this audit's
arithmetic already bound the renderer side.

### 4.3 What stays on CPU regardless (do not let the GPU line overclaim)

- **Skeleton evaluation** — bone decompress/blend/compose/hierarchy (task6 Stage A,
  ~0.07 ms/NPC in the model; LOD-invariant). The GPU consumes the skeleton's output;
  it does not evaluate it. JAVITA is identical here.
- **Palette compose + upload** — new, small, per surface-draw (§2.0.4).
- **Collision re-transform** — `G2_TransformModel` / saber traces skin on CPU into the
  trace heap, once-per-frame-guarded (task6 §3.1). GPU vertex output is not readable back
  on this hardware in any usable way, and f24 precision would disqualify it anyway.
  **JAVITA also collides on CPU** — this is the settled shape of the architecture, not a
  3DS compromise. The existing lever stays task6 item 6 (raise trace `useLod`).
- **Gore surfaces** — CPU-baked in JAVITA (gore chains excluded from its GPU path);
  expect the same exclusion here.
- **AI / pmove / ICARUS** (task6 Stage C) — untouched by any of this, and per task6
  possibly co-dominant in real fights. GPU skinning removes the biggest *Ghoul2* term;
  it does not repeal the crowd cliff by itself — items 4/6/10/12/13 of task6's checklist
  remain the rest of the programme.

---

## 5. Verdict

**FEASIBLE-IN-REDUCED-FORM.**

Deciding facts, in order:

1. **Attribute-driven indexed uniform fetch exists** — `MOVA` can take a per-vertex input
   register as its source, and format-1 instructions can add `a0` to a uniform index
   (3dbrew, *GPU/Shader Instruction Set*: MOVA + Relative addressing; picasso supports the
   syntax). JAVITA's core mechanism therefore *does* have a PICA200 expression. The Round 2
   "does not port" warning should be amended to "does not port *at Vita palette size*".
2. **96 float4 uniforms is the whole palette store** (citro3d `C3D_FVUNIF_COUNT 96`;
   3dbrew c0–c95). At 3 rows/bone with MVP in-shader, that is **~29–30 bones per draw** —
   which Ghoul2's own **32-bone-refs-per-surface cap** makes a workable per-surface subset
   scheme with per-surface CPU fallback, rather than a model-level blocker (the 72–86-bone
   humanoid skeleton never needs to be resident at once).
3. **Homebrew precedent exists and its bone limit matches this arithmetic**
   (Bash-09/3ds-rust: working GPU skinning, ~20-bone physical limit at 4 rows/bone).
   The Capcom/MTF-Mobile version of the claim remains **rumour, unverified**.

Recommended next step: the 2–3-day hardware micro-test (§4.2), scheduled with Spike B —
not a Spike A scope change.

---

## Sources

- 3dbrew, *GPU/Shader Instruction Set* — registers (96 float[4] uniforms c0–c95, 4 int[4],
  bools), instruction formats (IDX fields), MOVA, Relative addressing (a0.x/a0.y/aL; uniform
  registers only; worked c8→c11 example), 512-instruction/128-descriptor limits, vs_3_0
  lineage, f24-class float behaviour. https://3dbrew.org/w/index.php?title=GPU/Shader_Instruction_Set&direction=prev&oldid=20748
- citro3d documentation, *uniforms.h* — `C3D_FVUNIF_COUNT 96`, `C3D_IVUNIF_COUNT 4`,
  `C3D_FVUnifMtx3x4`/`WritePtr` API. https://oreo639.github.io/citro3d/uniforms_8h.html
  (identical header in local install: `/opt/devkitpro/libctru/include/c3d/uniforms.h`)
- citro3d, *attribs.h* (local install) — `AttrInfo_AddLoader(regId, format, count)`;
  citro3d-rs error docs — max 12 attributes / 12 buffers.
  https://rust3ds.github.io/citro3d-rs/crates/citro3d/error/enum.Error.html
- devkitPro/picasso issue #24 — relative-address operand syntax `[a.x+1]`.
  https://github.com/devkitPro/picasso/issues/24
- Panda3DS, *Shader System* (DeepWiki) — 96 vec4 float uniforms in f24 format, address
  registers, register banks. https://deepwiki.com/wheremyfoodat/Panda3DS/4.4-shader-system
- Bash-09/3ds-rust README — GPU skinning on 3DS, 18-bone shader limit / ~20-bone physical
  limit, ≤3 bone influences. https://112.cachefly.net/Bash-09/3ds-rust (GitHub project)
- sh23ds project documentation (DeepWiki) — `skin_shbin.h` skeletal shader in a citro3d port.
  https://deepwiki.com/ankushKun/sh23ds
- Wikipedia, *MT Framework* — MT Framework Mobile title list (MH3U, MH4, RE: Revelations).
  Cited only for which titles ran the engine; **no skinning-placement claim is sourced**.
- Local: Spike A scope (`phase1/spike-a-gl-scope.md` §2.9, §3, §6–§7); Round 2 task6
  (§1.3 JAVITA design, §3 cost model, §4 checklist); Jak Spike 2 citro3d/picasso shader
  (`~/workspace/jak-3ds-port/phase0/spike2/source/`); Jak renderer research
  (`~/workspace/research_notes/jak-deep/stream3-renderer-data.md` §3.3, §4 — which had
  flagged the uniform count as UNVERIFIED; this lane verifies it at 96 and its
  "skin on CPU or a handful of matrices per draw" caution is superseded by §1.3/§2.0
  for the per-surface-subset case).
