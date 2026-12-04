# M1 Audit — Clear-Depth Word Layout (clean-room GL layer)

Scope: `jkaBackend_Clear` depth-word packing, inversion, rounding, the
deferred-clear path, and the depth/stencil mask mapping in
`phase2/gl-layer/src/gl_core.c`. Read-only audit; no layer sources modified.

Code under audit (`gl-layer/src/gl_core.c:296-311`):

```c
void jkaBackend_Clear(GLbitfield mask)
{
    C3D_ClearBits bits = 0;
    u32 depthWord;
    if (!jkaTarget || !jkaInFrame) return;
    if (mask & GL_COLOR_BUFFER_BIT) bits |= C3D_CLEAR_COLOR;
    if (mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT)) bits |= C3D_CLEAR_DEPTH;
    if (!bits) return;
    depthWord = ((u32)((1.0 - jkaState.clearDepth) * 16777215.0) << 8) |
                (u32)(jkaState.clearStencil & 0xFF);
    C3D_RenderTargetClear(jkaTarget, bits, packRGBA8(...), depthWord);
}
```

Target is `GPU_RB_DEPTH24_STENCIL8` (`gl_core.c:219`).

---

## 1. Packing — CORRECT

**Claim:** `(depth24 << 8) | stencil8` is the word `C3D_RenderTargetClear`
expects for a DEPTH24_STENCIL8 target.

**Evidence chain:**

- The installed citro3d header declares `C3D_RenderTargetClear` as a static
  inline that forwards `clearDepth` **unchanged** to `C3D_FrameBufClear`
  (`/opt/devkitpro/libctru/include/c3d/renderqueue.h:72-75`). The header does
  not document any packing of its own — because there is none.
- The citro3d implementation confirms it: `C3D_FrameBufClear`
  (`~/workspace/toolchain/src/citro3d/source/framebuffer.c:71-93`) passes
  `clearDepth` **verbatim** as the fill value of a `GX_MemoryFill` over the
  depth buffer. The parameter is therefore the raw per-pixel depth-buffer
  word, exactly as it will sit in memory — citro3d does no transformation.
  For DEPTH24_STENCIL8 the fill control is `dfs = depthFmtSizes[3] = 2`,
  i.e. a 32-bit fill, so all four bytes of the word (depth + stencil) are
  written.
- The buffer is a single combined word: `C3D_FrameBufDepth` sets
  `depthMask = 0x3` for `GPU_RB_DEPTH24_STENCIL8` vs `0x2` for plain
  `GPU_RB_DEPTH24` (`/opt/devkitpro/libctru/include/c3d/framebuffer.h:62`),
  and `C3D_CLEAR_DEPTH` is the only depth/stencil clear bit
  (`framebuffer.h:17-22`) — there is no separate stencil clear in the API.
- In the PICA200 DEPTH24_STENCIL8 memory layout the 32-bit word holds the
  24-bit depth value in the top 24 bits and the 8-bit stencil in the low 8
  bits. The layer's `(depth24 << 8) | (stencil & 0xFF)` matches that layout.

Note on evidence strength: neither the installed headers nor the citro3d
source spell out the in-word bit split in a comment; the verdict rests on
(a) citro3d passing the word through verbatim as a memory fill (proven
above), so the caller's packing *is* the memory layout, and (b) the
hardware D24S8 layout (depth high, stencil low). If (b) were ever doubted,
a one-pixel readback test on hardware would settle it, but nothing in the
SDK contradicts the layer's packing.

Usage corroboration: every devkitPro GPU example on this system
(`/opt/devkitpro/examples/3ds/graphics/gpu/*/source/main.c` — both_screens,
composite_scene, cubemap, lenny, textured_cube, etc.) creates a
`GPU_RB_DEPTH24_STENCIL8` target and clears it with
`C3D_RenderTargetClear(..., C3D_CLEAR_ALL, CLEAR_COLOR, 0)` — depth word 0
as the far clear under the PICA convention, matching §2 below. (All pass 0,
so they corroborate the far=0 end but are silent on the stencil byte
position.)

## 2. Inversion — CORRECT

**Setup.** Default `clearDepth = 1.0` (`gl_state.c:41`), clamped to [0,1]
by `jkaGLClearDepth` (`gl_core.c:111-116`). The layer's depth convention
(`gl_core.c:13-19` header comment): the MVP Z row is remapped so buffer
depth is `-z/w` — **1.0 at the near plane, 0.0 at the far plane** — and
depth-test functions are emitted flipped: `mapDepthFunc`
(`gl_core.c:326-336`) maps GL_LESS → GPU_GREATER, GL_LEQUAL → GPU_GEQUAL,
GL_GREATER → GPU_LESS, etc.

**The word.** clearDepth 1.0 (GL far) → `(1.0 - 1.0) * 16777215 = 0` →
buffer depth 0, which under this layer's convention *is* far. clearDepth
0.0 → `0xFFFFFF` → buffer depth max = near. The inversion in the clear
word is exactly the same inversion the flipped test functions assume;
the two are consistent.

**Fragment walk-through** (default state: clearDepth 1.0, GL_LESS):

1. Clear: buffer depth = 0 (far), stencil = clearStencil.
2. A near fragment arrives, buffer depth ≈ 0.9 (≈ `0xE66666`). Emitted
   test is GPU_GREATER: pass iff frag > stored → `0xE66666 > 0` → **PASS**,
   depth written. (GL reference: window depth ≈ 0.1 < clear 1.0 → pass.
   Same verdict.)
3. A far fragment at the same pixel, buffer depth ≈ 0.05: `0.05 > 0.9`
   false → rejected, correctly occluded. (GL: 0.95 < 0.1 false → rejected.
   Same verdict.)
4. Edge consistency: a fragment exactly on the far plane has buffer depth
   exactly 0, equal to the cleared value; GL_LEQUAL → GPU_GEQUAL passes it,
   matching GL (window depth 1.0 ≤ clear 1.0). The flip preserves the
   equality cases, not just the strict ones.

Verdict: a default clear to buffer-depth 0 is the correct "far" clear for
this layer.

## 3. Rounding — CORRECT (no material off-by-one)

`(1.0 - d) * 16777215.0`, computed in double, truncated by the `(u32)` cast
(`gl_core.c:306`).

- d = 1.0: `1.0 - 1.0` is exactly 0.0 → word depth **exactly 0**. ✓
- d = 0.0: `1.0 * 16777215.0` = 16777215.0, exactly representable in both
  double and float → **exactly 0xFFFFFF**. ✓ Crucially the scale is
  2²⁴ − 1, not 2²⁴, so the far/near extreme cannot overflow into
  `0x1000000` and wrap to 0 after the `<< 8` — the classic clear-depth
  overflow bug is absent by construction.
- Interior values: truncation biases the result down by < 1 LSB
  (< 6×10⁻⁸ in GL units) versus round-to-nearest. For a *clear* value this
  is immaterial: it shifts the clear plane by less than one depth LSB, and
  the only fragments that could change verdict are ones whose depth is
  within 1 LSB of the clear value — a measure-zero case no renderer
  depends on. No fix warranted. (rd-vanilla in practice only ever clears
  with depth 1.0 — see §4 — so even this is theoretical.)

## 4. Deferred clear path — CAVEAT (real divergence in principle, zero impact on rd-vanilla)

**The mechanism.** `jkaGLClear` outside a frame only ORs the mask into
`jkaPendingClear` (`gl_core.c:119-127`); the clear *values* are not
snapshotted. At the next `jkaGL_PlatformBeginFrame`, `jkaBackend_Clear`
runs and reads `jkaState.clearColor / clearDepth / clearStencil` **at
apply time** (`gl_core.c:155-162`, `296-311`).

**The scenario in the brief:** `ClearDepth(0.5); Clear(DEPTH)` outside a
frame; `ClearDepth(1.0)`; `BeginFrame` → the depth buffer is cleared to
**1.0**, not 0.5.

**Is that a GL divergence?** Yes, strictly. In GL, `glClear` is an
operation in the command stream: it executes with the clear values in
effect *at the call*. Clear values are state, but the operation consumes
them when issued — a conforming implementation may defer the work only if
it also defers (snapshots) the operands. This layer defers the operation
but re-reads the operands, so an intervening state change leaks into an
earlier clear. The honest counter-argument — "values are just state,
applied when the clear executes" — fails because there is no GL notion of
a clear "executing later": outside a frame there is no drawable at all in
this layer, so *some* deferral is forced by the platform, but deferring
the mask without the values is a choice, not a necessity.

**Fix sketch (cheap, do it if the layer ever serves a second client):**
snapshot alongside the pending mask in `jkaGLClear`'s else-branch:

```c
jkaPendingClear |= mask;
jkaPendingColor = *(u32*)jkaState.clearColor-ish; /* or store the 4 floats */
jkaPendingDepth = jkaState.clearDepth;
jkaPendingStencil = jkaState.clearStencil;
```

and have the BeginFrame apply path use the snapshot. ~6 lines. (Multiple
outside-frame clears with different values would still collapse into one
clear with the last snapshot — also a divergence, but a far deeper rabbit
hole; per-clear queueing is not worth it here.)

**Does rd-vanilla ever clear outside a frame?** Yes — exactly one real
case, and it is safe:

- `R_Splash()` (`rd-vanilla/tr_init.cpp:292-300`, called from `R_Init` at
  `tr_init.cpp:786`, before the frame loop) does
  `qglClearColor(0,0,0,1); qglClear(GL_COLOR_BUFFER_BIT)` when the splash
  image is missing. That clear goes through the deferred path. The harness
  knows about this: `RiWINPresent` (`m2/source/ri.cpp:573-582`) comments
  "The renderer presents the splash during R_Init, outside the harness's
  per-frame begin: give it its own frame pair" and calls
  `jkaGL_PlatformBeginFrame()` itself, which applies the pending clear.
  No clear-value state changes intervene between the splash `Clear` and
  its application, so the value that lands is the intended one.
- Every other clear is in-frame: the harness wraps
  `re->BeginFrame / RenderScene / EndFrame` inside
  `jkaGL_PlatformBeginFrame … Present` (`m2/source/main.cpp:239-246`), and
  all scene clears (`RB_BeginDrawingView`'s `qglClear(clearBits)`,
  `tr_backend.cpp:530`; the dissolve clear, `tr_draw.cpp:507-508`) execute
  inside `RenderScene`.
- The intervening-state-change pattern never occurs: the only
  `qglClearDepth` writes in the renderer are `1.0f` at
  `tr_init.cpp:1193` (`GL_SetDefaultState`) and `tr_draw.cpp:507`,
  the latter immediately before its own in-frame clear. clearDepth is
  effectively a constant 1.0 for this client.

Verdict: **CAVEAT** — spec divergence, no observable effect with the
current (only) client. Snapshot fix sketched above if it is ever
generalised.

## 5. Mask mapping (depth/stencil combined) — BUG vs GL spec, platform-forced; practical risk for rd-vanilla: nil

**The behaviour.** `gl_core.c:301`: either GL bit sets the single
`C3D_CLEAR_DEPTH`, and the fill word always carries *both* fields. So:

- `Clear(GL_STENCIL_BUFFER_BIT)` alone also rewrites **depth** with the
  current clearDepth. GL forbids this: clearing stencil alone must not
  touch depth.
- Symmetrically, `Clear(GL_DEPTH_BUFFER_BIT)` alone also rewrites
  **stencil** with the current clearStencil. GL forbids this too.
- Secondary, same family: the clear ignores the GL write-mask state
  (`glDepthMask(GL_FALSE)` should suppress a depth clear; stencil write
  mask likewise). `jkaBackend_Clear` never consults `jkaState.depthMask`
  or the stencil mask. (The engine defends itself here the same way it
  would on desktop GL: `RB_BeginDrawingView` forces `GL_State(GLS_DEFAULT)`
  with the comment "ensures that depth writes are enabled for the depth
  clear", `tr_backend.cpp:460`.)

**Why it's platform-forced, not carelessness:** with a combined
DEPTH24_STENCIL8 buffer, citro3d's only clear primitive is the
`GX_MemoryFill` full-32-bit-word fill (§1) — there is no partial-word or
stencil-only fill in the API. A GL-exact stencil-only clear would require
a fullscreen GPU pass (depth writes off, stencil REPLACE with the clear
value), which the layer does not implement. Rated **BUG** against the GL
spec, with the platform constraint recorded; a fix is a feature
(fullscreen-pass clear), not a one-liner.

**Practical risk for rd-vanilla: nil, verified by grep** over
`phase2/m2/rd-vanilla` and `phase2/m2/source`:

- `GL_STENCIL_BUFFER_BIT` is set in exactly one place:
  `tr_backend.cpp:470`, OR'd into `clearBits` that is initialised to
  `GL_DEPTH_BUFFER_BIT` (`tr_backend.cpp:445`, `RB_BeginDrawingView`).
  Stencil is **never cleared alone** — depth is always in the same mask,
  clearDepth is 1.0 at that point (the value that clear writes anyway),
  and `qglClearStencil(0)` (`tr_cmds.cpp:405`, the overdraw-measurement
  setup) sets the stencil half of the same combined word. The depth
  "clobber" writes exactly what the same call intended to write.
- The closest real case of the reverse direction: the dissolve transition
  clears depth alone (`tr_draw.cpp:508`, `GL_DEPTH_BUFFER_BIT` only),
  which also zeroes stencil (clearStencil is 0 everywhere — the only
  `qglClearStencil` call in the renderer passes `0U`). Dissolve is a
  full-screen 2D effect; no stencil state is live across it, and any scene
  that needs stencil re-clears it via the combined clear above before
  use. No observable effect.

Verdict: **BUG (spec) / no action needed for this client.** Revisit only
if a future client clears stencil alone mid-scene while depth must
survive (e.g. a portal/mirror pass) — at that point implement the
fullscreen-pass stencil clear.

---

## Summary table

| # | Point | Verdict |
|---|-------|---------|
| 1 | Depth/stencil packing `(d24 << 8) \| s8` | **CORRECT** — citro3d passes the word verbatim as the GX_MemoryFill value (`framebuffer.c:71-93`); packing matches the PICA200 D24S8 layout |
| 2 | Inversion (GL far 1.0 → buffer 0) | **CORRECT** — consistent with flipped test funcs (`mapDepthFunc`); fragment walk-through passes; equality cases (LEQUAL→GEQUAL) preserved |
| 3 | Rounding / extremes | **CORRECT** — d=1.0 → exactly 0, d=0.0 → exactly 0xFFFFFF; scale 2²⁴−1 makes overflow impossible; truncation error < 1 LSB, immaterial |
| 4 | Deferred clear reads values at apply time | **CAVEAT** — real GL divergence in principle (snapshot fix sketched); rd-vanilla's only outside-frame clear is the `R_Splash` colour clear, which lands correctly; clearDepth is a de-facto constant 1.0 |
| 5 | Depth+stencil share one clear bit/word | **BUG vs GL spec, platform-forced** (no partial fill in citro3d); rd-vanilla never clears stencil alone and its only depth-only clear (dissolve) has no live stencil to lose — practical risk nil |
