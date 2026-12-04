# M1 Audit — StencilOpSeparate Two-Pass Split (clean-room GL layer)

Scope: `gl-layer/src/gl_core.c` (`jkaBackend_Submit`, `emitState`, `gpuCullFor`,
`mapStencilOp`), `gl-layer/src/gl_state.c` (stencil setters),
`gl-layer/src/jka_gl_internal.h` (state layout), `docs/implementation-status.md`
(stencil rows), cross-checked against the renderer's live usage in
`phase2/m2/rd-vanilla/tr_shadows.cpp:342,353–357` and `tr_backend.cpp:129–141`
(`GL_Cull`).

Headline: the split itself — trigger, pass construction, cull math, op mapping,
slot fidelity — is **correct**, and the renderer's one-drawcall Carmack's-reverse
path lands in exactly the branch it needs. One latent **BUG** found in
`jkaGLStencilFunc` (point 1): it clears the op-separation flag, which GL
semantics forbid. It is not reachable from any current renderer call sequence,
but it silently breaks two-sided stencil for the first caller that sets a
stencil func between the two `StencilOpSeparate` calls and a draw.

---

## 1. Split trigger — CORRECT, with one BUG in `jkaGLStencilFunc`

**Split computation — CORRECT.**
`gl_core.c:706–708`:

```c
split = jkaState.stencilTest && jkaState.stencilSeparate &&
        (jkaState.stFail != jkaState.stFailB || jkaState.stZFail != jkaState.stZFailB ||
         jkaState.stZPass != jkaState.stZPassB);
```

All three conditions are required and sufficient: stencil test on, the layer
believes front/back ops are separate, and at least one of the three op slots
actually differs. The inequality re-check is redundant given how
`stencilSeparate` is maintained (below) but harmless — belt-and-braces, and it
makes the trigger self-evidently right at the use site.

**`jkaGLStencilOpSeparate` sets the flag exactly when front≠back — CORRECT.**
`gl_state.c:209–222`: front triple written iff `face == GL_FRONT ||
GL_FRONT_AND_BACK`, back triple iff `face == GL_BACK || GL_FRONT_AND_BACK`,
then the flag is recomputed from scratch:

```c
jkaState.stencilSeparate =
    (jkaState.stFail != jkaState.stFailB || jkaState.stZFail != jkaState.stZFailB ||
     jkaState.stZPass != jkaState.stZPassB) ? GL_TRUE : GL_FALSE;
```

Because it is a recompute (not a set-on-write), a second call that equalises
the faces (e.g. `FRONT_AND_BACK`) correctly clears it. Invalid ops are
rejected before any mutation; an invalid `face` mutates nothing and returns
with `GL_INVALID_ENUM` before the recompute — also correct, since state did
not change.

**`jkaGLStencilOp` reset — CORRECT.**
`gl_state.c:200–207`: writes the same triple to both faces and clears
`stencilSeparate`. That is exactly GL semantics: plain `glStencilOp` applies
to front and back, so afterwards front==back by construction.

**`jkaGLStencilFunc` reset — BUG (latent, not live in the renderer).**
`gl_state.c:183–188`:

```c
void jkaGLStencilFunc(GLenum func, GLint ref, GLuint mask)
{
    ...
    jkaState.stencilSeparate = GL_FALSE; /* plain StencilFunc resets both faces */
}
```

The comment is wrong. In GL, `glStencilFunc` sets the stencil *test* for both
faces; it does not touch the stencil *ops* at all — op state and func state
are independent. Here `stencilSeparate` tracks **op** separation (it is read
only by the split trigger, which compares ops), so clearing it desynchronises
the flag from the stored ops: `stFail != stFailB` can remain true while
`stencilSeparate == GL_FALSE`, the split never fires, and the non-split path
(`emitState(NULL, -1)` → `&jkaState.stFail`) silently applies the **front**
ops to back faces too. The redundant inequality re-check in `Submit` does
not rescue this, because it is ANDed with the cleared flag.

Fix sketch (one line): delete the `stencilSeparate = GL_FALSE;` line from
`jkaGLStencilFunc`. Nothing else is needed — the func/ref/mask are shared
single fields in this layer anyway, so "applies to both faces" is already
the only behaviour available. (Consistency evidence: `jkaGLStencilMask`,
`gl_state.c:224`, already — correctly — leaves the flag alone.)

Why it is latent, verified against every renderer stencil sequence in
`phase2/m2/rd-vanilla`:

- `tr_shadows.cpp:342` `StencilFunc` → `:356–357` `StencilOpSeparate` ×2 → draw (func precedes op-separation).
- `tr_shadows.cpp:433/612` `StencilFunc` → `:435/613` `StencilOp` (which legitimately resets both faces).
- `tr_shade.cpp:2009–2010`, `tr_cmds.cpp:404–407`: same Func→Op pattern.

No sequence calls `StencilFunc` after `StencilOpSeparate` before a draw, so
the Carmack path is unaffected today. Fix it anyway: it is a one-line
landmine on the exact path this audit exists to protect.

**Related CAVEAT — no separate func/mask entry points.** The layer's public
header (`include/jka_gl.h:363–366`) has no `StencilFuncSeparate` /
`StencilMaskSeparate`, so front/back stencil *test* (func/ref/mask) and write
mask are shared by construction. That matches the hardware story (the split
only needs to work around the single op register) and the renderer never
calls either entry point (no `qgl.h` define for them; only `glext.h`
declarations exist). If a future caller probes for them, it gets nothing —
honest absence, not a silent wrong answer.

## 2. Pass construction — CORRECT

**No-user-cull branch — CORRECT pairing.**
`gl_core.c:739–745`:

```c
emitState(&jkaState.stFailB, (int)gpuCullFor(GL_FRONT, jkaState.frontFace)); /* draw back faces, back ops */
drawChunks(verts, count);
emitState(&jkaState.stFail,  (int)gpuCullFor(GL_BACK,  jkaState.frontFace)); /* draw front faces, front ops */
drawChunks(verts, count);
```

Pass 1 culls front faces ⇒ only back faces rasterise, with the back op
triple. Pass 2 culls back faces ⇒ only front faces, with the front triple.
The two passes are fragment-disjoint (a triangle is front- or back-facing,
never both), and for wrap ops the increments/decrements commute mod 256, so
back-first ordering is immaterial. This is an exact reproduction of
two-sided stencil, not an approximation.

**`gpuCullFor` truth table — CORRECT for both front-face settings.**
`gl_core.c:368–372`:

```c
int physicalFront = (glFaceToCull == GL_FRONT) == (frontFace == GL_CCW);
return physicalFront ? GPU_CULL_FRONT_CCW : GPU_CULL_BACK_CCW;
```

Reading `GPU_CULL_FRONT_CCW` as "cull the face class that is front under the
CCW convention" (i.e. cull CCW-winding triangles) and `GPU_CULL_BACK_CCW` as
cull CW-winding triangles:

| Request | frontFace=CCW | frontFace=CW |
|---|---|---|
| cull GL_FRONT | FRONT is CCW → `CULL_FRONT_CCW` (culls CCW) ✓ | FRONT is CW → `CULL_BACK_CCW` (culls CW) ✓ |
| cull GL_BACK | BACK is CW → `CULL_BACK_CCW` (culls CW) ✓ | BACK is CCW → `CULL_FRONT_CCW` (culls CCW) ✓ |

All four cells cull exactly the intended winding class. The layer's
framebuffer tilt (`clip.x = GL y row`, `clip.y = −(GL x row)`,
`gl_core.c` header + `jkaClipRows`) is a proper rotation (determinant +1),
so it does not flip winding and no extra correction is owed here. The CCW
column is the same code path as the normal (non-split) cull emission in
`emitState` (`gl_core.c:510`), which Build 6 P4 verified on hardware; the
CW column is verified by this truth table only — **CAVEAT:** no hardware
verdict yet for `GL_CW` + split, worth one state-scene quad if CW is ever
exercised (the renderer defaults to CCW).

**User-cull branches — CORRECT.**
`gl_core.c:727–737`:

- `cullFace && cullMode == GL_FRONT`: only back faces survive the user's
  own cull. Single pass, `emitState(&jkaState.stFailB, -1)` — back ops, and
  `cullOverride = -1` makes `emitState` re-derive the user's cull from
  state, so the surviving class is unchanged. ✓
- `cullFace && cullMode == GL_BACK`: symmetric, `&jkaState.stFail`. ✓

Both branches correctly refuse to "helpfully" un-cull the removed class —
the user's cull wins, and the surviving class keeps **its own** ops.

Branch selection edge cases, all handled: `cullFace` disabled with a stale
`cullMode` falls through to the two-pass branch (correct — `cullMode` is
inert while culling is disabled, per GL); `cullFace && GL_FRONT_AND_BACK`
never reaches the split at all because `jkaBackend_Submit` suppresses the
draw earlier (`gl_core.c:694–698`, log-once), which is the GL-correct
outcome for cull-both.

**The renderer's actual path lands in the two-pass branch — verified.**
`tr_shadows.cpp:355` calls `GL_Cull(CT_TWO_SIDED)`, which is
`qglDisable(GL_CULL_FACE)` (`tr_backend.cpp:138–141`), so at the shadow
draw `cullFace == GL_FALSE` and the split takes the no-user-cull branch.
✓ (Cosmetic only: the dead `static const GLenum backFirst` at
`gl_core.c:740` is a leftover no-op; not a defect.)

## 3. State hygiene — CORRECT (sufficient), re-emission side effects harmless

**Post-split invalidation — CORRECT and sufficient.**
`gl_core.c:747`: after a split submit, `jkaEmittedValid = GL_FALSE` and
`jkaEmitted` is deliberately *not* updated. On the next `Submit`,
`stateChanged = !jkaEmittedValid || memcmp(...)` (`gl_core.c:703`) is
therefore true regardless of whether the app changed any state, so the next
draw does a full `emitState(NULL, -1)` with the shadow state's own
(front/default) ops and the state's own cull — no residue of either
override pass can leak into it. `jkaBackend_BeginFrame` also forces
`jkaEmittedValid = GL_FALSE` per frame, as a second net.

**What the `stOps` override touches — exactly one register.**
In `emitState` (`gl_core.c:495–560`) the `stOps` parameter is consumed at
exactly one site (`:540–543`, the `C3D_StencilOp` call). Everything else —
viewport, scissor, depth test/func/write-mask, alpha test, stencil
*test* (func/ref/masks via `C3D_StencilTest`), blend, fog, texture binds,
TEV stages — is read from `jkaState` and is therefore identical across both
passes, which is precisely what two-sided stencil requires (only the ops
and the cull differ per face). The `cullOverride` parameter likewise
touches only the `C3D_CullFace` call (`:505–510`).

**Side effects of emitting twice — harmless.**
`emitState` is unconditional (no internal diffing), so a split draw
programs every register twice. All of those calls are idempotent register
writes — none clears, fences, or consumes anything — so the only cost is
command-buffer space/time for one draw. Two specific interactions checked:

- `fogEmit` consults `jkaEmitted`/`jkaEmittedValid` to decide whether a
  `GPU_NO_FOG` write is needed (`gl_core.c:424–428`). During a split,
  `jkaEmitted` is stale (pre-split). Worst case is a redundant or an
  already-satisfied NO_FOG write; it cannot produce a wrong fog mode,
  because the fog-on path writes mode/colour/LUT unconditionally and the
  fog-off state of the GPU already matches `jkaEmitted` whenever the
  write is skipped.
- `drawChunks` re-copies the vertex range into the linear VBO for pass 2.
  Wasteful, not incorrect; tess batches are <1,000 verts (status doc open
  item 6), so this is nowhere near the chunking path in practice.

## 4. Op mapping — CORRECT, all 8 ops

`mapStencilOp`, `gl_core.c:344–357`:

| GL op | GPU op | GL semantics check |
|---|---|---|
| `GL_KEEP` | `GPU_STENCIL_KEEP` (via `default`) | ✓ |
| `GL_ZERO` | `GPU_STENCIL_ZERO` | ✓ |
| `GL_REPLACE` | `GPU_STENCIL_REPLACE` | ✓ |
| `GL_INCR` | `GPU_STENCIL_INCR` | Saturating at max — matches GL `INCR` (clamp), distinct from wrap ✓ |
| `GL_DECR` | `GPU_STENCIL_DECR` | Saturating at 0 — matches GL `DECR` (clamp) ✓ |
| `GL_INVERT` | `GPU_STENCIL_INVERT` | ✓ |
| `GL_INCR_WRAP` | `GPU_STENCIL_INCR_WRAP` | Real hardware wrap op, not emulated with saturating INCR ✓ |
| `GL_DECR_WRAP` | `GPU_STENCIL_DECR_WRAP` | Real hardware wrap op ✓ |

8/8, no mismatches. `GL_KEEP` reaching the `default` arm is safe because
every setter validates ops through `validStencilOp` (`gl_state.c:191–198`)
before storing, so no unvalidated value can arrive here. The status doc's
stencil-op row ("All 8 ops map 1:1, including the wrap ops — emitted for
real") is accurate.

## 5. ZFAIL-slot fidelity — CORRECT, no slot mix-up

**Per-slot independence — CORRECT.** The split trigger compares the three
slots pairwise (`stFail`/`stZFail`/`stZPass` vs their `B` counterparts), so
a difference in *any single slot* — including zfail alone — fires the
split, and each pass emits its face's full triple, preserving the other
two slots from the correct face.

**Contiguity the pointer arithmetic relies on — verified.**
`emitState` takes `ops = &stFail` or `&stFailB` and indexes `ops[0..2]`
as {fail, zfail, zpass} (`gl_core.c:541–542`). The struct declares exactly
that layout (`jka_gl_internal.h:59–60`):

```c
GLenum stFail, stZFail, stZPass;                 /* front / default */
GLenum stFailB, stZFailB, stZPassB; GLboolean stencilSeparate;
```

Three consecutive same-type (`GLenum`) members per triple: no padding can
intervene between same-alignment members, and `stFailB` starts a fresh
triple. `C3D_StencilOp(ops[0], ops[1], ops[2])` receives them in
fail/zfail/zpass order. No slot mix-up.

**The renderer's real usage, traced end to end — CORRECT.**
`tr_shadows.cpp:356–357` (under `_STENCIL_REVERSE`,
`doStencilShadowsInOneDrawcall`):

```c
qglStencilOpSeparate(GL_FRONT, GL_KEEP, GL_INCR_WRAP, GL_KEEP);
qglStencilOpSeparate(GL_BACK,  GL_KEEP, GL_DECR_WRAP, GL_KEEP);
```

- After both calls: front = {KEEP, INCR_WRAP, KEEP}, back = {KEEP,
  DECR_WRAP, KEEP}; they differ **only in the zfail slot** — and the
  trigger's `stZFail != stZFailB` term catches exactly that. ✓
- Pass 1 emits the back triple ⇒ back-facing fragments that fail the depth
  test apply `DECR_WRAP`; pass 2 emits the front triple ⇒ `INCR_WRAP`.
  That is Carmack's reverse as specified. ✓
- Depth test is genuinely on for this draw (renderer sets `GL_LESS` at
  `tr_shadows.cpp:352`; the layer emits it flipped, `GPU_GREATER`, per
  its inverted-depth convention, identically in both passes since
  `emitState` reads it from shared state). The zfail slot is a hardware
  decision at rasterisation; the layer's only obligation is passing the
  right op into the right slot per pass, which it does. ✓
- Stencil test setup is the shared `StencilFunc(GL_ALWAYS, 1, 255)` from
  `tr_shadows.cpp:342`, emitted identically per pass — matching GL, where
  this renderer never separates the func. ✓

**Status doc check.** The `jkaGLStencilOpSeparate` row in
`docs/implementation-status.md` ("splits the draw into two cull-separated
passes… reproduces two-sided stencil exactly… the one-drawcall
Carmack's-reverse path is live and works via the split") is accurate as
written, including the honest either-way note about the GLimp proc probe.
No doc change owed. (The doc does not mention the point-1 `StencilFunc`
flag bug; worth one line there when the fix lands.)

---

## Verdict summary

| # | Point | Verdict |
|---|---|---|
| 1 | Split trigger / flag maintenance | **CORRECT**, except **`jkaGLStencilFunc` clearing `stencilSeparate` is a BUG** (latent; one-line fix: drop the line at `gl_state.c:187`). Caveat: no `StencilFuncSeparate`/`StencilMaskSeparate` — shared test/mask by design, unused by the renderer. |
| 2 | Pass construction + `gpuCullFor` | **CORRECT** — pairing and all four cull truth-table cells verified; CW-front-face cell is logic-verified only, not hardware-verified (caveat). |
| 3 | State hygiene | **CORRECT** — forced `jkaEmittedValid = GL_FALSE` is sufficient; `stOps` override touches only the stencil-op register; double emission is idempotent/harmless. |
| 4 | Op mapping | **CORRECT** — 8/8, wrap ops are real hardware ops, INCR/DECR saturating as GL requires. |
| 5 | ZFAIL-slot fidelity | **CORRECT** — slots compared and emitted independently per face; contiguity verified in the struct; the renderer's zfail-only difference triggers and executes exactly. |
