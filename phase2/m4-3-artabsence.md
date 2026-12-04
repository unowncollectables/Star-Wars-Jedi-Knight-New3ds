# JK M4-3 ART-ABSENCE lane — why main.menu's shader-art submits don't land

**Lane:** analysis only. No code edited, no build, no Azahar run.
**Evidence used:** M4-3 Azahar census (`scratch/azahar-m4/evidence-20261204-163259/m4boot.log`,
80 CENSUS lines, 17 submits/frame, periodic); Nate's M4-2 hardware photo
(`hardware-verdict-m4-2.md` §4/§7); the same run's Azahar screenshot
(`evidence-20261204-163259/shot-1.png` — it shows the *same* absence as
hardware, so the fault is in the guest command stream / layer state, not a
hardware-only PICA quirk); `assets1.pk3` contents extracted and censused
(`ui/main.menu`, `shaders/ui.shader`, `gfx/menus/*`, `menu/splash.jpg`);
layer source (`gl-layer/src/gl_core.c`, `gl_draw.c`, `gl_texture.c`,
`gl_state.c`); rd-vanilla source (`m2/rd-vanilla/tr_backend.cpp`,
`tr_shader.cpp`, `tr_init.cpp`, `tr_cmds.cpp`); M4 client UI
(`m4/code/ui/ui_main.cpp`, `ui_shared.cpp`, `m4/code/client/cl_scrn.cpp`);
frame plumbing (`m4/platform3ds/sys_3ds_window.cpp`,
`m4/source/loadscreen.cpp`, harness `m2/source/ri.cpp`).

---

## 0. Headline

1. **Every art submit is identified, and 10 of the 13 are PROOF-absent** —
   on a correct renderer they must visibly change the splash (two are
   opaque, one is a fullscreen 0.81-alpha layer, one is a bright-blue
   ring, one a bright window frame). Their absence is not subtlety.
   (§2 table.)
2. **The census rects are in tilted framebuffer space, not menu space.**
   `censusLogSubmit` (gl_core.c, census section) computes its "x" from
   `jkaClipRows` row 0 — which is the GL **Y** row — and its "y" from
   row 1 — the negated GL **X** row (gl_core.c:695ff, header comment
   lines 10–22). Authored (menu) rect = transpose:
   `itemX = censusY / 0.75`, `itemY = (640 − censusX) × 0.75`. With that
   correction every census group matches a `main.menu` item rect
   *exactly*, in menu-file order — identities the M4-3 impl doc said
   were "NOT proven" are proven here. This also corrects two earlier
   records (§6).
3. **The "unidentified top-left object" is identified: it is the mouse
   cursor** — submits #15/#16, authored rect (0,0)–(48,48),
   `UI_DrawHandlePic(cursorx, cursory, 48, 48, Assets.cursor)`
   (ui_main.cpp:542–544), cursor at its default (0,0). It is visible in
   both Nate's photo and the Azahar screenshot at exactly that corner.
   **So #15/#16 LAND on hardware — and they carry depthTest=1.** That
   one fact kills several theories at once (§3, §4).
4. **Depth, as logged, is mathematically exonerated** (§3): every UI
   vertex sits at z=0 under `RB_SetGL2D`'s ortho(0,640,480,0,0,1), i.e.
   clip-z = −w exactly, buffer depth = 1.0, the maximum. With the
   renderer's depthFunc for these stages (LEQUAL; GL_State only ever
   selects EQUAL/LEQUAL, tr_backend.cpp:221–233) flipped by the layer
   to GPU_GEQUAL, a fragment at 1.0 passes against *any* stored depth
   ≤ 1.0. Depth can only be guilty if the *emitted* GPU state deviates
   from the shadow state the census logged — the census never logged
   depthFunc, depthMask, colour mask, scissor, cull, unit-1, fog, or z.
5. **Cull is exonerated at file/line level** (§5): in 2D,
   `GL_Cull` returns early (tr_backend.cpp:139–142) and `RB_SetGL2D`
   disables GL_CULL_FACE (tr_backend.cpp:1080); every menu submit —
   art and glyph alike — is emitted with the layer's cullFace = false.
   Winding is also identical: art quads and glyph quads are both
   tess StretchPic quads with index pattern {3,0,2, 2,0,1}
   (tr_backend.cpp RB_StretchPic).
6. **No target/present split exists in menu steady state** (§4): the
   layer has exactly one render target and one DrawOn call site; no
   FBO path exists; the only mid-frame Present/Begin source
   (LoadScreen via the Sys_Print stage watcher) fires each boot stage
   at most once, all before the menu. The splash's persistence is
   *expected*, not a present bug: **menu frames are never cleared —
   colour or depth** (RB_DrawBuffer, tr_backend.cpp:1490–1555, clears
   only under world-fog / `r_clear` conditions; its own comment:
   "don't clear during menus").
7. **What is NOT convicted:** a single mechanism that kills #1–#13
   while sparing #14 (glyphs, depthTest=0), #15 and #16 (cursor,
   depthTest=1) in the *same presented frame*. No state the census
   logged separates the victims from the survivors. The survivors are
   the **last three submits of the frame**; the victims are the first
   thirteen (plus #0, invisible by alpha either way). M4-4 must be a
   bisection probe, not another census (§7).

---

## 1. Census-rect correction and submit identities

Census → authored mapping (derived in §0.2; verified against every
item rect in `ui/main.menu` and every stage count in
`shaders/ui.shader`):

| Census | Authored rect | Identity (main.menu item / shader) | Stages |
|---|---|---|---|
| #0 | (0,0)–(640,480) | Menu fullscreen background fill — `Menu_Paint` fullScreen branch, whiteShader, backColor (0,0,0,0) (ui_shared.cpp Menu_Paint) | 1 |
| #1 | (200,144)–(456,400) | `background_video` — `gfx/menus/videologo` (videoMap video/ja01) | 1 |
| #2,#3 | (0,0)–(160,480) | `background_text` — `gfx/menus/menu_side_text` (stage0 `menu_side_text_b.jpg` opaque; stage1 blend, tcMod scroll) | 2 |
| #4,#5 | (480,0)–(640,480) | `background_text_b` — `gfx/menus/menu_side_text_right` (same 2-stage shape) | 2 |
| #6 | (0,0)–(640,480) | `background` — `gfx/menus/main_background` (blend SRC_ALPHA) | 1 |
| #7 | (193,145)–(449,401) | `ring` — `gfx/menus/main_ring` (clampmap, tcMod rotate 5) | 1 |
| #8 | (156,154)–(476,394) | `centerwindow` — `gfx/menus/main_centerwindow` (no .shader entry → implicit image shader) | 1 |
| #9 | (0,150)–(320,390) | `leftwindow` — `gfx/menus/main_leftwindow` (implicit) | 1 |
| #10 | (320,150)–(640,390) | `rightwindow` — `gfx/menus/main_rightwindow` (implicit) | 1 |
| #11,#12,#13 | (107,8)–(535,120) | `starwars` — `gfx/menus/jediacademy` (stage0 map opaque; stage1 `env_logo`, alphaGen const 0.25, tcMod scroll; stage2 map blend) | 3 |
| #14 | union (69,218)–(587,466) | Font glyph batch (all menu text, one submit, 168 verts) | 1 |
| #15,#16 | (0,0)–(48,48) | **Mouse cursor** — `Assets.cursor`, 48×48 at (cursorx,cursory)=(0,0) (ui_main.cpp:542–544) | 2 |

Corroboration: the explicit-.shader items (#1,#2–#7,#11–#13) all carry
census depthTest=1; the implicit-image items (#8,#9,#10) and the font
(#14) carry depthTest=0 — exactly the split expected from
`GL_State`/`RB_SetGL2D` defaults vs implicit-shader stage bits. Draw
order in the census is menu-file order, then glyphs, then cursor —
the client's paint order (`Menu_PaintAll` → cursor in `_UI_Refresh`).

Sampled subrects (from the renderer code path): `UI_DrawHandlePic`
samples tc (0,0)–(1,1) — the **whole texture** — for every item above.
Exceptions: #7 ring (tcMod rotate about (0.5,0.5); the annulus is
rotationally centred, rotation cannot move it off the quad; clampmap
edges are a=0 texels), #3/#5 (tcMod scroll 0 0.025; a t-shift of a
full-length text strip — same content class), #12 (tcMod scroll;
whole env map, shifted). So the whole-texture file censuses in §2 are
the right predictor for every submit except the ring, where the
annulus census is used instead.

---

## 2. Per-submit visibility table

Texture content is the **source-file census** (extracted from
assets1.pk3, PIL, RGBA); the census's retained-copy means match the
file means to downscale error in every case (e.g. tex2090
(0.008,0.007,0.165,0.812) vs file (0.011,0.010,0.169,0.813)), so the
layer's copies carry the same content. "Beneath" = splash everywhere
(menu frames are never cleared, §4), plus earlier submits of the same
frame. Splash reference: `menu/splash.jpg` — navy (≈(0.004,0.008,0.129))
with a bright teal/white logo whose strokes cross most of the screen,
fine print at the bottom, **no** top-left object, **no** yellow.

| # | Content class (file census) | Blend / depthTest | Should it show over the splash? | Verdict |
|---|---|---|---|---|
| 0 | 8×8 white, col0=(0,0,0,0) | blend SRC_ALPHA / 1 | No — effective alpha 0 everywhere | **LEGIT-INVISIBLE.** (Its depthMask is inferred FALSE — blended stage, tr_shader.cpp:1447 clears depthMaskBits for blend stages without `depthWrite`; not logged, §7 P1.) |
| 1 video | RoQ frame tex, mean ≈(0.009,0.004,0.008,1) — near-black frame of ja01 | **blend=0 (opaque)** / 1 | **Yes** — an opaque ~black 256×256 block at (200,144) must erase the bright "JEDI ACADEMY" strokes crossing it | **PROOF-ABSENT.** Photo/screenshot: strokes intact. |
| 2 side_text stage0 | `menu_side_text_b.jpg` 256×1024, opaque, mean (0.006,0.005,0.149) | **blend=0** / 1 | Colour alone ≈ splash navy — near-invisible. **But** it must *erase* the bright "J" fragment of splash's JEDI at authored x≈12–87, y≈154–262 | **PROOF-ABSENT (by occlusion).** J fragment intact in photo. |
| 3 side_text stage1 | `menu_side_text.tga`: 87.2% a=0; 9.0% a>128 with RGB (0.025,0.007,0.365) | blend / 1 | Blue-on-blue over stage0 (b 0.149→~0.36 on 9% of texels): a faint scrolling strip | **NOT PROOF.** Could legitimately be near-invisible in a photo. |
| 4 side_text_b stage0 | same file class as #2 (right strip uses same `_b` image) | **blend=0** / 1 | Must erase splash's ":" colon at authored x≈620–640, y≈180–230 | **PROOF-ABSENT (by occlusion).** Colon intact. |
| 5 side_text_b stage1 | as #3 | blend / 1 | faint | **NOT PROOF.** |
| 6 background | `main_background.tga` 1024²: 81.2% of texels a>128 (mean a 0.812), RGB (0.011,0.010,0.172); graphic is a dark-blue frame with bright-blue linework (viewed) | blend / 1 | **Yes, fullscreen** — splash logo (≈0.9 peak) drops to ≈0.19·logo + 0.81·(0.01,0.01,0.17): a ~4–5× dimming plus the frame linework appearing | **PROOF-ABSENT.** Logo at full brightness, no linework, in both photo and screenshot. |
| 7 ring | `main_ring.tga` 512²: 91.1% a=0; **7.1% a>128, RGB (0.398,0.402,0.921)** — a bright-blue annulus | blend / 1 | **Yes** — a bright-blue ring Ø≈256 at (193,145), standing on dark ground left/right of the logo | **PROOF-ABSENT.** No ring. (Whole-texture mean a=0.076 in the census *understates* this: the annulus texels are near-opaque.) |
| 8 centerwindow | `main_centerwindow.tga` 512²: 93.0% a=0; **4.4% a>128, RGB (0.389,0.389,0.915)** — a bright window frame/border | blend / **0** | **Yes** — a bright-blue rectangular frame at (156,154)–(476,394) | **PROOF-ABSENT.** No frame. Thinnest of the proofs (frame texels only 4.4%), but they are near-opaque and bright on dark ground. |
| 9 leftwindow | `main_leftwindow.tga` 512²: 63.3% a=0; **36.7% a>128, RGB (0.063,0.063,0.252)** — a contiguous dark-blue panel | blend / **0** | **Yes** — panel texels replace splash with (0.06,0.06,0.25); the "JEDI KNIGHT" strokes crossing (0,150)–(320,390) must be erased where the panel is opaque | **PROOF-ABSENT.** Strokes intact across the full width. |
| 10 rightwindow | `main_rightwindow.tga`: same distribution (36.7% a>128, RGB (0.062,0.062,0.281)) | blend / **0** | As #9, right half | **PROOF-ABSENT.** |
| 11 starwars stage0 | `jediacademy.tga` 1024×256, mean RGB (0.144,0.203,0.354); viewed: bright blue-grey "STAR WARS / JEDI KNIGHT: JEDI ACADEMY" lockup + rules on dark blue | **blend=0 (opaque)** / 1 | **Yes** — an opaque rectangle at (107,8)–(535,120), far brighter than splash navy, lockup occupying authored y≈23–103 where the splash is blank navy (its own STAR WARS starts ≈y96, at a different scale) | **PROOF-ABSENT.** Top band is uniform splash navy. Strongest single proof in the frame. |
| 12 starwars stage1 | `env_logo.jpg`: opaque grey, mean 0.649; effective a = alphaGen const 0.25 × col a 0.247 ≈ 0.25 | blend / 1 | **Yes (moderate)** — a ≈+0.13–0.15 grey lift with env-map structure across the (107,8) rect, over whatever is beneath | **PROOF-ABSENT (moderate).** No sheen rectangle. Independent of #11: it blends over the splash directly. |
| 13 starwars stage2 | jediacademy again, blended by its alpha (63.0% a>128) | blend / 1 | **Yes** — re-draws the lockup blended at (107,8); same top-band argument as #11 | **PROOF-ABSENT.** (Partially redundant with #11/#12, but it is a separate submit with a separate texture bind.) |
| 14 glyphs | font atlas 256×128, RGB (1,1,1), coverage in alpha (mean a 0.124) | blend / 0 | Text — and it **does** appear (as slabs; the slab fault is the other lane's) | **LANDS.** |
| 15 cursor stage0 | tex2085 128×128, mean (0.693,0.557,0.173, a=0.121) — gold cursor art, mostly transparent | blend / 1 | A small gold cursor at (0,0)–(48,48) | **LANDS** — the photo/screenshot top-left object (see §0.3). |
| 16 cursor stage1 | tex2086 128×128, mean RGB (0.037,0.031,0.011); col RGB fading 0.741→0.212 across the census | blend ONE/ONE additive / 1 | Own contribution ≤0.74×0.037 ≈ 0.03 — sub-visible by itself | **LANDS (as #15's pair)** but **LEGIT-NEAR-INVISIBLE** on its own. |

**Summary of the table:** proof-absent = #1, #2, #4, #6, #7, #8, #9,
#10, #11, #12, #13 (11 submits, spanning opaque/blended,
depthTest 1 *and* 0, explicit and implicit shaders, textures
64×256…256×256). Not proof = #3, #5 (faint by content), #0 and #16
(invisible by arithmetic). Lands = #14, #15, (#16).

---

## 3. The depth hypothesis — tested, and it fails as logged

**The pattern to explain:** absent includes depthTest=1
(#1,#2,#4,#6,#7,#11,#12,#13,#15-class) and depthTest=0 (#8,#9,#10);
present includes depthTest=0 (#14) *and* depthTest=1 (#15,#16).

**The arithmetic that exonerates depth-as-logged:**

- All 2D submits share `RB_SetGL2D`'s projection: ortho(0,640,480,0,
  **0,1**) (tr_backend.cpp:1072), and every tess vertex has z=0.
- In the layer's fold (jkaClipRows, gl_core.c:695ff): a=(1−0)/2=0.5,
  b=−(0+1)/2=−0.5, so clip-z = 0.5·(−2·0−1) − 0.5·1 = **−w exactly**
  (all dyadic — exact in float). Buffer depth = −z/w = **1.0, the
  maximum representable**.
- DepthFunc for every one of these stages: `GL_State` can only select
  GL_EQUAL or GL_LEQUAL (tr_backend.cpp:221–233); no menu shader
  specifies `depthFunc equal`, so **LEQUAL**. The layer flips it to
  GPU_GEQUAL (mapDepthFunc, gl_core.c). A fragment at depth 1.0 with
  GEQUAL passes against *any* stored value ≤ 1.0 — and stored depth
  cannot exceed 1.0.
- Therefore no depthTest=1 submit in this frame can be depth-killed
  *by the state the census shadow-tracks*, no matter what stale depth
  the never-cleared depth buffer holds (§4). And #15/#16 landing with
  depthTest=1 is the empirical confirmation.
- #8/#9/#10 (depthTest=0) need no depth story at all — §2 proves
  their content is *not* invisible (panel/frame texels are
  near-opaque), so a second, non-depth mechanism is required for them
  regardless. **A single depth mechanism cannot explain the frame.
  Convicted: depth-as-logged is NOT the mechanism.**

**What survives of the depth idea** — only as an *emitted-state
deviation*: if the GPU's emitted depth func/mask at art-submit time
differed from jkaState (e.g. func emitted as GPU_GREATER, against
depth 1.0 stored by an earlier opaque stage — strict GREATER vs
equal 1.0 fails, permanently, because menu depth is never cleared),
the depthTest=1 victims die while #15/#16… would also die. They
didn't. So even the deviation variant must be *time-varying within
the frame* (wrong for #1–#13, right by #15). That is indistinguishable
from suspect S1 (§7) and is exactly what M4-4 P1/P2 discriminate.
Note the one-way-ratchet property that makes any such deviation
*fatal and permanent* rather than transient: opaque stages #1, #2/#4
stage0, #11 stage0 have depthMask TRUE (tr_shader.cpp:1209 default,
restored at :1675/:1767 for ONE/ZERO blends; blended stages clear it
at :1447), all UI fragments write depth 1.0, and **nothing ever
clears depth in the menu state** — the depth channel is the only
state in the frame with cross-frame memory. Structural conviction,
mechanism unproven.

---

## 4. Frame / target flow audit (task item 3)

- **One target, ever.** `jkaTarget` is the layer's only render target
  (gl_core.c:244), created once (gl_core.c:276–279, 400×240 RGBA8 +
  DEPTH24_STENCIL8, output GFX_TOP/GFX_LEFT). There is no FBO /
  offscreen path in the layer (no BindFramebuffer implementation
  exists in gl-layer/src). The only `C3D_FrameDrawOn` call site is
  `jkaBackend_BeginFrame` (gl_core.c:325–332). A per-submit target
  split would require a BeginFrame between art and glyph submits of
  the same client frame.
- **No such split exists in menu steady state.** Within a client
  frame, submits are produced by `RB_ExecuteRenderCommands` ending in
  `RB_SwapBuffers` → `WIN_Present` — after *all* submits (art, glyphs,
  cursor alike). The other Present/Begin source, `M4_LoadStage`
  (m4/source/loadscreen.cpp:30,77,80), is driven only by the
  Sys_Print stage watcher (sys_3ds.cpp StageWatch), whose four
  needles are boot lines, each firing at most once — all long before
  MENU REACHED. The host's bottom-screen console is libctru
  `consoleInit(GFX_BOTTOM)` (m4/source/main.cpp:84), a separate
  framebuffer, driven between client frames, and the harness does the
  same while its world renders fine.
- **The splash was presented by the same path.** `R_Splash`
  (tr_init.cpp:292ff) draws one quad and calls `WIN_Present`; M4's
  `WIN_Present` (sys_3ds_window.cpp:53–67) special-cases it with a
  leading BeginFrame. It landed and is still on screen — because
  nothing since has overwritten those pixels, not because later
  frames go elsewhere: #14/#15/#16 prove later frames *do* reach the
  same panel.
- **Real difference from the harness, unproven as mechanism:** the
  harness's `RiWINPresent` (m2/source/ri.cpp:573–583) is Present-only
  and leaves *no* frame open; the harness loop begins each frame
  once. M4's `WIN_Present` presents, then calls
  `jkaGL_PlatformBeginFrame()` **twice** — the second call lands
  inside an already-open citro3d frame, where `jkaBackend_BeginFrame`
  unconditionally calls `C3D_FrameBegin(C3D_FRAME_SYNCDRAW)` +
  `C3D_FrameDrawOn` again and resets `jkaEmittedValid` (gl_core.c:
  325–332), despite the comment in sys_3ds_window.cpp:60–64 claiming
  BeginFrame "is a state re-emit when a frame is open" — the layer
  code has no such guard, and it ignores `C3D_FrameBegin`'s bool
  return. This double-begin happens *before* the next frame's draws,
  so by itself it cannot select art-vs-glyph; it is a documented
  divergence to A/B in M4-4 (P4), not a conviction.
- **No-clear conviction (structural):** menu frames clear neither
  colour nor depth (RB_DrawBuffer, tr_backend.cpp:1490–1555 — clears
  only with a world global fog, LA goggles, or `r_clear`; comment at
  :1505 "don't clear during menus, wait for real scene";
  `RB_BeginDrawingView`'s clear is world-only). Splash persistence is
  therefore the *expected* background of the menu state. Any M4-4
  photo must be read as "splash + whatever landed", exactly as §2
  does.

---

## 5. emitState audit (task item 4)

`emitState` (gl_core.c:596ff) is skipped when
`memcmp(&jkaState,&jkaEmitted)==0` and both bound texture names match
(jkaSubmitInternal). Per channel:

- **Cull / winding — EXONERATED.** Renderer side: `GL_Cull` early-
  returns in projection2D (tr_backend.cpp:139–142: "don't care, we're
  in 2d when it's always disabled") and `RB_SetGL2D` calls
  `qglDisable(GL_CULL_FACE)` (tr_backend.cpp:1080); `GL_State` never
  touches cull. So jkaState.cullFace=false for every menu submit, and
  the layer emits GPU_CULL_NONE (gl_core.c:613–615). The clip-row
  tilt therefore has no cull to invert against. Winding is identical
  for victims and survivors anyway (same StretchPic index pattern,
  §0.5). A backface mechanism cannot kill fullscreen art quads while
  sparing glyph/cursor quads *in this state* — dead end, closed.
- **Alpha test — EXONERATED by the census itself:** aTest=0 on all 17.
- **Blend — EXONERATED as a killer:** three victims are blend=0
  opaque (#1,#2,#4 — and #11); blend-off draws cannot be blended away.
- **TEV passthrough — EXONERATED as a killer:** if a stage's texture
  were "unusable", `tevStage` (gl_core.c) substitutes REPLACE of the
  primary colour — that draws a *white* quad, not nothing. (The
  inverse failure — sampled alpha ≈ 0 — is the slab lane's problem
  for glyphs, and cannot touch the blend=0 victims.)
- **Texture data/binds — EXONERATED at the layer's own records:**
  every victim texture is RGBA8, full mip chain uploaded, retained
  CPU copy's mean matches the source file (§2); `jkaTexReassert`
  rewrites the C3D_Tex fields from records at every emit
  (gl_core.c emitState loop; gl_texture.c jkaTexReassert). The
  harness's world textures land through the identical path.
- **NOT logged by the census, therefore NOT exonerated:** depthFunc,
  depthMask, colorMask (emitState's write mask, gl_core.c:618–624),
  scissorTest + scissor rect (gl_core.c:602–608), viewport, fog
  enable, unit-1 bound name / tex2d[1] / texEnv[1] (tevStage(1,1)
  multiplies stage 0 when usable), stencilTest, and per-vertex clip-z.
  These are the only channels left that could differ between victim
  and survivor submits without contradicting any evidence in hand.
  M4-4 P1 logs all of them (§7).

**The survivor pattern, stated plainly:** victims = submits #1–#13;
survivors = #14, #15, #16 — the frame's last three, spanning both
depthTest values, both shader classes, and texture sizes 128–256.
No logged or code-visible per-submit state separates the two sets
except *position in the frame* and *identity of the drawing call*
(menu items vs text/cursor). Any proposed mechanism that is constant
across a frame (target, present, cull, viewport, TEV programme,
texture format) is refuted by the survivors; any mechanism that is
per-submit must name a channel from the unlogged list above.

---

## 6. Corrections this lane makes to the earlier record

1. **m4-3-impl.md census table / §(c) / §(d):** the rects printed are
   tilt-space (§1). In authored space, the yellow-bar area
   (107,293)–(588,336) is covered not only by #1/#6/#11–#13 but also
   by #7 (ring), #8, #9, #10 — the bar is still not a submit (no
   submit has that rect or a yellow mean there; the only yellow-mean
   submit is the cursor's, at (0,0)), but the "covered only by"
   claim does not survive the correction. The bar remains the slab
   lane's open item; this lane adds only that the bar's x-extent
   (≈107–588) sits inside the glyph batch's authored union
   (69–587) and the LOAD/SETUP row band, per hardware-verdict §7.
2. **hardware-verdict-m4-2.md §7 / m4-3-impl.md §(d):** the
   "unidentified top-left object" is **identified as the cursor**
   (#15/#16, authored (0,0)–(48,48), §1). It is a real submit, it
   lands, and m4-3-impl §(d)'s "no dedicated top-left item in the
   draw stream" is wrong in authored space. Downstream: any M4-4
   photo already contains one known-good art-class submit to use as
   a landing witness.
3. **m4-3-impl.md §(a):** "which named menu element each texture is
   is NOT proven" — now proven (§1), by rect + stage-count + order.

---

## 7. Ranked suspects and the M4-4 probe/fix design

### Ranked suspects (none convicted; ordered by fit to the survivor pattern)

- **S1 — Emitted-state deviation in an unlogged channel, early-frame
  only.** The GPU state actually emitted for #1–#13 differs from
  jkaState in one of: depthFunc/depthMask, colorMask, scissor,
  viewport, unit-1 TEV, or fog — and is correct by #14. Fits: the
  emit-diffing in jkaSubmitInternal trusts a shadow copy; BeginFrame
  resets `jkaEmittedValid` but a mid-boot interleave (LoadScreen's
  Begin/Present/Begin inside client frames, sys_3ds_window.cpp /
  loadscreen.cpp) is exactly the kind of path that could desync
  shadow-vs-GPU once per frame. Discriminator: P1 (log the emitted
  side, not the shadow side) + P3 (force re-emit every submit).
- **S2 — Depth ratchet with a stricter-than-LEQUAL emitted func.**
  Sub-case of S1 restricted to depth: stored depth 1.0 (written by
  opaque stages, never cleared) + emitted GPU_GREATER = permanent
  kill of every depthTest=1 victim. Refuted for #15/#16 unless the
  deviation is early-frame-only — hence ranked below S1, and P2
  kills or convicts it in one arm.
- **S3 — Frame-discipline divergence (double BeginFrame / present-
  then-open vs harness Present-only).** Documented difference (§4),
  no selection mechanism known. Discriminator: P4 A/B build.
- **S4 — Per-texture sampling failure for the 2087–2096 family.**
  Refuted as a *sole* mechanism by the blend=0 victims (#1,#2,#4,#11
  would draw black/dark rectangles if they rasterised with dead
  samples; they draw nothing) and by #15/#16's textures being the
  same RGBA8/mipmap class. Kept only as a possible *contributor* for
  the blended victims. Discriminator: P5 (isolate #6; if a lone #6
  with a known-good texture swap — e.g. bind the font atlas — still
  fails, S4 is dead entirely).

### M4-4 design — one build, three arms, one hardware run (plus one Azahar check)

Reuse the census arm point (MENU REACHED, client_boot.cpp). Arms
trigger on successive menu frames so a single ~2-minute run
discriminates S1/S2 and the emit path; Nate runs each build once —
all arms are inside the one build, sequenced by frame count, no
re-test of M4-3 needed.

- **P1 (log-only, frame A) — CENSUS2:** extend the census line with
  depthFunc, depthMask, colorMask[4], scissorTest + scissor[4],
  viewport[4], cullFace/frontFace, fog, stencilTest, unit1 bound
  name + tex2d[1] + texEnvMode[1], and v0's clip (cx,cy,cz,cw) from
  the CLIPLOG math. *Decision:* any field that differs between
  #1–#13 and #14–#16 in a killing direction names the channel; if
  all fields are clean, S1/S2 in shadow form are dead and the fault
  is below the shadow (citro3d emit), pushing P3/P4.
- **P2 (frame B) — depth kill-switch:** while armed, `emitState`
  forces depthTest=false for every submit. *Decision:* art appears
  in frame B's photo region ⇒ depth channel convicted (P1's func/z
  fields then say which sub-variant; fix = correct the emitted func
  / clear depth per menu frame). Art still absent ⇒ **depth is
  fully dead, including S2** — close the depth line permanently.
- **P3 (frame C) — emit-everything:** while armed, force
  `jkaEmittedValid = GL_FALSE` before every submit (full emitState
  per submit, no diffing). *Decision:* art appears ⇒ emit-diffing
  convicted (fix = find the desync field via P1 diff, or ship
  emit-always for 2D submits — 17 submits/frame is cheap). Still
  absent ⇒ the fault is in draw submission / citro3d frame handling
  itself ⇒ P4.
- **P4 (separate build only if P1–P3 all negative) — harness frame
  discipline A/B:** `WIN_Present` = Present-only (harness
  ri.cpp:573–583 semantics; no trailing BeginFrames, no double
  Begin), with the client loop beginning frames the harness way.
  *Decision:* art appears ⇒ frame discipline convicted; fix is the
  discipline change itself.
- **P5 (fallback, same build as P1–P3 if budget allows) — submit
  isolation:** while armed, drop all submits except #6 (fullscreen
  background, blend, depthTest=1, a=0.812 — the highest-signal
  victim) for one frame. *Decision:* #6 alone lands ⇒ inter-submit
  interference (earlier submits poison later ones — look at #0/#1's
  side effects, incl. the mid-backend TexSubImage re-upload of the
  video texture during #1's stage iteration). #6 alone absent ⇒
  per-submit channel, and P1's fields for #6 are the whole suspect
  list.
- **Azahar cheap check (no hardware cost):** in Azahar, move the
  mouse — if #15/#16's authored rect tracks the cursor and the
  top-left object moves with it, the cursor identification (§0.3)
  is confirmed experimentally; the same run's CENSUS2 log (P1) is
  readable without waiting for hardware.

**Fix candidates keyed to outcomes (design only, not attempted):**
depth ⇒ emit mapDepthFunc correction and/or a real depth clear in
`RB_DrawBuffer`'s menu path; emit-diffing ⇒ emit-always for 2D or a
targeted shadow fix; frame discipline ⇒ adopt the harness pairing;
isolation-positive ⇒ audit #1's videoMap stage path
(RE_UploadCinematic's mid-backend TexSubImage2D → C3D_TexLoadImage /
TexFlush inside an open frame) as the poison candidate.

---

## Appendix — evidence anchors

- Census frame: m4boot.log lines 960–976 (frame 1 of 80; pattern
  repeats at 17/frame). Texture upload records: lines 263–484
  (2080–2099 all RGBA8 linear-mipmap, full chains).
- File censuses (this lane, PIL over assets1.pk3 extractions):
  main_background 1024² a>128 81.2% RGB(0.011,0.010,0.172);
  main_ring 512² a>128 7.1% RGB(0.398,0.402,0.921), a=0 91.1%;
  main_centerwindow 512² a>128 4.4% RGB(0.389,0.389,0.915), a=0 93.0%;
  main_leftwindow 512² a>128 36.7% RGB(0.063,0.063,0.252);
  main_rightwindow 512² a>128 36.7% RGB(0.062,0.062,0.281);
  jediacademy 1024×256 mean RGB(0.144,0.203,0.354), a>128 63.0%;
  menu_side_text_b.jpg 256×1024 opaque (0.006,0.005,0.149);
  menu_side_text.tga 256×1024 a>128 9.0% RGB(0.025,0.007,0.365), a=0 87.2%;
  env_logo.jpg 512² grey mean 0.649, opaque.
- Shader definitions: `shaders/ui.shader` — videologo :770,
  main_ring :786 (clampmap, tcMod rotate 5), menu_side_text :798,
  menu_side_text_right :812, jediacademy :826 (3 stages),
  main_background :876. No .shader entries exist for
  main_centerwindow / main_leftwindow / main_rightwindow (implicit).
- Key code: gl_core.c:325–342 (BeginFrame/Present), :358–374 (Clear),
  :596–624 (emitState viewport/scissor/cull/depth), :695ff
  (jkaClipRows); sys_3ds_window.cpp:53–67 (WIN_Present);
  m2/source/ri.cpp:573–583 (harness Present); tr_backend.cpp:1064–1086
  (RB_SetGL2D), :130–165 (GL_Cull), :221–233 (depthFunc selection),
  :1490–1555 (RB_DrawBuffer no-clear); tr_shader.cpp:1209,1447,1675,
  1767 (depthMaskBits); tr_init.cpp:292ff (R_Splash);
  ui_main.cpp:542–544 (cursor); ui_shared.cpp Menu_Paint (fullscreen
  background fill).
