# Floor lane F2 — GL state desync: unit0 `tex2d=0` in Build 15

**VERDICT: REAL REGRESSION, introduced by Build 15's LoadScreen — not a
measurement artifact, and not unrelated. It is also NOT a candidate cause of
rainbow static: with unit0 disabled the diffuse texture is never sampled at
all, so this batch renders flat / lightmap-only. Side effect that matters
more: Build 15's visual floor verdict is invalid — tex 2097 could be perfect
(and FLOORLOG/TEXLIVE say it is: all MATCH) and still never appear.**

Log facts: every Build 15 STATELOG for the floor batch (13 occurrences)
reads `unit0 … tex2d=0`, `unit1 … tex2d=1` (build15.log:1213-1214 and
repeats). Builds 13/14 read `unit0 tex2d=1` on the identical batch
(build13.log:998, build14.log:1205; 20 and 17 occurrences respectively).

---

## 1. Every writer of `jkaState.tex2d[]`, and who enables/disables per unit

Layer side — exactly one writer:

- `gl-layer/src/gl_state.c:96` — `setCap()`: `case GL_TEXTURE_2D:
  jkaState.tex2d[jkaState.activeUnit] = on;` reached only via
  `jkaGLEnable/jkaGLDisable` (gl_state.c:118-119). Reset value is 0
  (`jkaStateReset`, gl_state.c:13-15, memset). Reader for TEV:
  `gl-layer/src/gl_core.c:543`.

Renderer/harness callers of `qglEnable/qglDisable(GL_TEXTURE_2D)`
(qgl.h:47,52 map these to the layer functions):

| Site | Unit context | Effect |
|---|---|---|
| `rd-vanilla/tr_init.cpp:1209` `GL_SetDefaultState` | unit0 (after unit1 disabled at :1205) | **the only unconditional unit0 enable in the world path**; runs once, from `R_Init` (tr_init.cpp:785,791) |
| `rd-vanilla/tr_shade.cpp:476` `DrawMultitextured` | unit1 only (after `GL_SelectTexture(1)`) | enables unit1 every multitexture draw |
| `rd-vanilla/tr_shade.cpp:494` `DrawMultitextured` tail | unit1 (still selected) then `GL_SelectTexture(0)` | disables unit1 after the draw — balanced by :476 next draw |
| `rd-vanilla/tr_shade.cpp:931,944` and `:1278,1290` | unit1 in the two dlight/projective helpers | same enable-then-disable-unit1 pattern |
| `rd-vanilla/tr_init.cpp:1205` `GL_SetDefaultState` | unit1 | disables unit1 at init (its resting state) |
| `rd-vanilla/tr_backend.cpp:1427-1468, 1853-1956, 1987-2041`; `tr_image.cpp:1335-1370` | rectangle-ARB / pixel-shader toggle paths | disable-then-re-enable pairs on the then-active unit; not taken in this harness (no RECT/ARB-program path live) and self-restoring anyway |
| `rd-vanilla/tr_WorldEffects.cpp:1444` | active unit | enable only |
| **`m2/source/main.cpp:272,274` `LoadScreen` (NEW in Build 15)** | unit0, then unit1 | **disables BOTH units, restores neither** |

The stage-iteration code for the floor's multitexture surface,
`RB_StageIteratorGeneric` → `DrawMultitextured` (tr_shade.cpp:458-497),
**never enables unit0**. It does `GL_State` (:463), `GL_SelectTexture(0)`
(:468), binds bundle[0] — and relies on unit0's tex2d still being whatever
`GL_SetDefaultState` left at init. Unit1 it manages explicitly
(enable :476, `GL_TexEnv` :480-482, disable :494). Single-texture stages
(the `else` branch, tr_shade.cpp:~1988+) likewise never touch unit0 tex2d.
So in stock flow unit0 tex2d is a **write-once-at-init, read-forever**
flag — any later disable is permanent for the whole run.

## 2. LoadScreen audit (m2/source/main.cpp:261-…) — the desync

`LoadScreen` draws through the GL layer at 8 stage boundaries
(calls at main.cpp:321,334,342,363,373,378,382,399; log LOADSTAGE lines
build15.log:14…1186). Mutations of layer state the renderer also owns:

- `jkaGLViewport` (:264) — renderer re-sets viewport per frame; harmless.
- Disables DEPTH_TEST / BLEND / ALPHA_TEST / STENCIL_TEST / FOG /
  CULL_FACE (:265-270) — renderer re-derives these through its own
  diffing (`GL_State`, `GL_Cull`), whose caches were not changed, so the
  first differing `GL_State` call re-issues them. Mostly self-healing.
- **`jkaGLDisable(GL_TEXTURE_2D)` on unit0 (:271-272) and unit1
  (:273-274), active unit restored to 0 (:275) — NOT restored, and
  tex2d is not part of any renderer diff.** `GL_State` stateBits contain
  no texture-enable bit; the renderer's own caches (`glState.currenttmu`,
  `glState.texEnv[]`, tr_backend.cpp:84-124,175-204) still believe unit0
  is enabled (set at `GL_SetDefaultState`, tr_init.cpp:1209), so nothing
  in the renderer ever re-enables it. Unit1 survives only because
  `DrawMultitextured` re-enables it on every draw (tr_shade.cpp:476).
  That asymmetry is exactly the log signature: unit0=0, unit1=1, forever.
- Bound textures / texEnvMode: LoadScreen binds nothing and calls no
  TexEnv — those are untouched (STATELOG confirms: unit0
  texEnvMode=0x2100=GL_MODULATE, unit1 phase-correct, in all phases).
- Matrices: LoadIdentity/Ortho on both matrix modes (:276-280) — the
  renderer uploads its own MVP per submit; harmless.

The safety claim in the LoadScreen header comment (main.cpp:257-260 —
"the renderer's first frame re-emits all state (jkaEmittedValid is reset
at BeginFrame), so the load screen's disables/matrices cannot leak") is
**wrong for tex2d**. `jkaBackend_BeginFrame` (gl_core.c:328) only forces
`emitState` to re-run; `emitState` faithfully re-emits the *current*
`jkaState` — it restores nothing. Re-emission propagates the poisoned
`tex2d[0]=0` into `tevStage(0,0)` (gl_core.c:658), it does not cure it.
Ordering seals it: the last LoadScreen (100%, build15.log:1186) runs
*after* `GL_SetDefaultState` (during renderer init, before LOADSTAGE
24%), and the first ladder STATELOG follows at build15.log:1213 already
showing tex2d=0. Build 15's other new features are innocent here:
`jkaTexReassert` (gl_texture.c:202, called gl_core.c:654) writes only
C3D_Tex struct fields, never `jkaState`; FLOORLOG/TEXLIVE are read-only.

## 3. STATELOG measurement point — unchanged vs Build 14

`stateLogSubmit` is invoked at the top of `jkaSubmitInternal`
(gl_core.c:1004), before the state-change test / `emitState` / draw, and
prints live `jkaState.tex2d[u]` (gl_core.c:810-812). Format and fields
are identical in the Build 13/14 logs, and the Build 15 source copy in
`phase2/scratch/perf-candidate/orig/gl_core.c:925` has the call in the
same position. No moved measurement point: the printed value is the
state `tevStage` will consume in that same submit (if nothing changed,
the memcmp at gl_core.c:1011 includes tex2d, so the previously emitted
TEV already reflects it). **The 0 is real GPU-facing state, not an
instrumentation artifact.**

## 4. What the floor batch's TEV actually becomes (tex2d[0]=0, tex2d[1]=1)

`tevStage` (gl_core.c:536-600): `usable = tex2d[unit] &&
jkaTexBoundHasImage(unit)` (:543); unusable ⇒ passthrough REPLACE of the
previous value (:546-553). Stage0's "previous" is GPU_PRIMARY_COLOR
(vertex colour); stage1's is stage0's output. `emitState` calls
`tevStage(0,0)` then `tevStage(1,1)` (gl_core.c:658-659) — note it still
*binds* tex 2097 via `C3D_TexBind` (:654-656); binding is not sampling.

STATELOG env modes for this batch (all phases): unit0 = 0x2100
(GL_MODULATE); unit1 = 0x1e01 (GL_REPLACE) in P-A, 0x2100 (GL_MODULATE)
in P-B/P-C/P-D.

| Phase | Stage0 (unit0, diffuse 2097) | Stage1 (unit1) | Net floor colour | vs intended |
|---|---|---|---|---|
| P-A lightmap-only (unit1=2080 lightmap, REPLACE) | passthrough → vertex colour | REPLACE → **lightmap texel (tc1)** | pure lightmap | **Identical to intended** — stock P-A also ends in stage1 REPLACE, discarding stage0. P-A is the one phase this regression cannot change. |
| P-B diffuse-only (unit1=2050 white, MODULATE) | passthrough → vertex colour | MODULATE: vertex × white | **flat vertex colour** (fullbright white-ish) | intended: diffuse × white. Diffuse detail gone. |
| P-C stock (unit1=2080 lightmap, MODULATE) | passthrough → vertex colour | MODULATE: vertex × lightmap(tc1) | **lightmap-shaded flat colour, no diffuse detail** | intended: diffuse × lightmap. |
| P-D tc-swapped (unit1=2080, MODULATE, tc sets swapped in fetch) | passthrough (its swapped tc0 never used) | MODULATE: vertex × lightmap sampled at the *diffuse-range* coords now in tc1 (s −1.0…2.9) | **mottled lightmap-atlas colour** — wrong-coords sampling of a smooth atlas: blotchy shading, still no diffuse | intended: diffuse(lightmap coords) × lightmap(diffuse coords) — itself a deliberate wrong-coords probe, but of the diffuse texture. |

**Rainbow static: no phase can produce it from this batch.** Static
requires per-pixel garbage sampling of a texture; with tex2d[0]=0 the
only texture ever sampled is unit1's (lightmap atlas / white image),
both smooth/low-frequency, and in P-A/P-B/P-C it's sampled with its own
correct tc1 set. Every phase's output is flat, lightmap-toned, or
(at worst, P-D) smoothly mottled. If Build 15's floor still showed
static on hardware, that static did **not** come through this batch's
TEV — it would have to arrive via a different draw/surface, or the
photo predates/mismatches this batch. Conversely, a Build 15 floor that
looked *flat or lightmap-only* would be fully explained by this bug
alone, with the original static cause still untested.

Corollary for the floor hunt: Build 15's FLOORLOG/TEXLIVE verdicts on
2097 remain valid as memory/struct evidence (pre/post all DATA-MATCH,
TEXLIVE L0-L5 all MATCH, build15.log:1216-1223) — but the *visual*
experiment is void: `jkaTexReassert` could be a perfect fix and the
floor would still show no diffuse, because TEV stage0 never samples it.

## Fix direction (for the parent lane, not applied here)

Any one of: (a) LoadScreen saves/restores tex2d per unit (re-enable
unit0 — and unit1's prior state — before returning); (b) LoadScreen
doesn't disable GL_TEXTURE_2D at all (its quads are untextured only if
stage0 is passthrough — with tex2d left on and no valid bound image,
`jkaTexBoundHasImage` already forces passthrough; or bind texture 0);
(c) renderer-side: `DrawMultitextured`/single-stage path explicitly
enables unit0 like it does unit1. (a) is smallest and keeps the
harness/renderer contract ("whoever borrows layer state restores it").
