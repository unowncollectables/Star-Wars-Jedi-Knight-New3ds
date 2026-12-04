# JK M4-3 — Yellow Bar: CONVICTED

**Verdict: the yellow bar is the M4 host loadscreen's progress-bar
fill, left over in the presented frame from the last drawn boot
stage (LOADSTAGE 88%). It is not a menu item, not text, not video
content, and not a UI paint fill. It was drawn by host code —
`m4/source/loadscreen.cpp`, `M4_LoadStage()` — before the menu
existed, and it survives into the menu because the menu frame
never repaints that region opaquely on the panel path (the same
present-path anomaly as hardware-verdict-m4-2 §4: the splash
frame also persists, and the menu's art submits don't reach the
screen).**

Three independent exact matches convict it (details in §2):

1. **Colour:** bar colour in the Azahar digital grab is uniformly
   **(242, 191, 51)**. The loadscreen fill is
   `jkaGLColor4f(0.95f, 0.75f, 0.20f, 1.0f)` = (242.25, 191.25, 51).
   Exact, all three channels.
2. **Geometry:** the loadscreen draws in native top-screen pixels
   (400×240 viewport, ortho 0–400 × 0–240): fill x from 40 to
   40 + 320·pct/100, y 148–164. In menu space (×1.6, ×2) at the
   last drawn stage (88%): **x 64–514.6, y 296–328**. Measured in
   Azahar: **x 64–514, y 292–322** (y within the ±6 menu-px
   screen-origin uncertainty, §1). The fill's right edge is the
   clincher: 88% predicts screen x = 321.6 → screenshot x 761.6;
   measured bar-colour max x = **761**.
3. **Log:** the Azahar `m4boot.log` LOADSTAGE lines are 8 / 24 /
   40 / 72 / **88** / 100, and the 100% line itself says *"log-only:
   in-loop LoadScreen drawing suspended"*. The last stage ever
   **drawn** is 88% — exactly the fill width the bar shows. The
   88% stage (line 938) fires after renderer init (line 39), i.e.
   after `R_Splash`, which is why the bar sits **over** the splash
   background in both screenshots.

---

## 1. Re-measurement of the bar

### 1a. Azahar screenshot (authoritative — a digital grab, no perspective)

Source: `scratch/azahar-m4/evidence-20261204-163259/shot-1.png`
(identical result in shot-2.png and shot-mid.png). Top-screen
content located at screenshot (440, 255)–(840, 495), 400×240 px;
menu space = ((sx−440)/0.625, (sy−255)·2). Calibration anchors in
the same grab: CONTROLS glyph extent → menu x 457–585, y 214–230
(authored rect 456,212,130,24 ✓); EXIT glyph extent → x 294–346,
y 444–458 (authored 255,444,130,24, centred text ✓).

Two colours were separated (earlier measurements lumped them):

| mask | menu-space extent | identity |
|---|---|---|
| **(242,191,51)** — the bar | **x 64–514, y 292–322**; solid 282-shot-px width for y 292–310, eroded below y 312 | loadscreen fill (this doc) |
| (255,174,0) — true forecolor (1,.682,0) | y 214–230 (CONTROLS), y 312–328 (LOAD+SETUP glyphs), y 444–458 (EXIT) | button text |

Bar-colour pixel count: **4,202 px, identical in all three
shots** (shot-mid has 4,203 — one stray pixel in the top-left
object). The bar does not move, fade, or change while the menu
runs.

Uncertainty: x edges are exact to ±2 menu px (x-origin verified
by the loadscreen's x₀=40 landing at screenshot x=480, and by the
CONTROLS/EXIT anchors). The y edges carry ±6 menu px: the
screenshot's screen-top origin is only bracketed to ~3 shot px,
and the loadscreen's predicted y 296–328 sits inside the measured
292–322 ± 6 band. Nothing in the verdict turns on the y edges.

### 1b. Nate's hardware photo (perspective-corrected)

Screen corners fitted by line-fitting the four edges of the
dark-blue screen region in the 1290×1720 photo (fit residuals are
the reason for the error bounds, not pixel noise):

```
TL (210.7, 200.1)   TR (1098.5, 213.7)
BL (285.4, 694.8)   BR (1049.0, 736.2)
```

Homography to 640×480 menu space (warp kept at
`scratch/yellowbar/hw-warp.jpg`, corners at
`scratch/yellowbar/corners.json`). Validation anchors in the
warp: CONTROLS yellow extent x 463–593, y 211–231 (authored
456–586, 212–236 ✓); EXIT x 283–340, y 459–474 (glyph extent;
~+8 px low against the authored row — the photo's bottom-edge
fit is its weakest edge).

Bar in the warp: full-width plateau **y ≈ 308–325, width ≈ 531
menu px**; the one row clear of the LOAD/SETUP glyph row
(y ≈ 305) spans **x ≈ 84–520**; band centroid (287, 316.5).
Edges smear over ~10 menu px each side (photo blur + resampling),
so the photo supports **x ≈ 64–530, y ≈ 296–328 with ±15–20 px
error** — fully consistent with the Azahar measurement and the
loadscreen prediction, and it cannot sharpen them. Bar core
colour in the photo reads (237, 232, 30) median — warm room light
/ camera white balance lifts green; the Azahar grab is the colour
authority.

**Corrections to the record:** the verdict doc's "≈ x 107–588,
y 293–336" and the M4-3 brief's "x 82–588, y 293–341" both
over-read the edges — the right-hand extension to ~588 is the
SETUP button's forecolor glyphs, and the left/lower fringes are
photo smear. Corrected bar: **menu x 64–514, y 292–322 (Azahar;
loadscreen predicts y 296–328, inside the y error band).**

---

## 2. The convicted mechanism — host loadscreen residue

`m4/source/loadscreen.cpp` (M4_LoadStage, `#define
M4_LOADSCREEN_DRAW 1`):

```c
jkaGLViewport(0, 0, 400, 240);
... ortho (0,400) x (0,240), textures disabled, blend disabled ...
/* bar track */  color (0.22,0.24,0.30), rect (40,148)-(360,164)
/* bar fill  */  if (pct > 0) {
    x1 = 40 + 320 * (pct/100);
    jkaGLColor4f(0.95f, 0.75f, 0.20f, 1.0f);
    rect (40,148)-(x1,164)
}
jkaGL_PlatformPresent(0);
```

Stage history in the Azahar log (`m4boot.log` lines 10–957):
8% platform init → 24% Com_Init → 40% FS census → 72% renderer
init → **88% common initialization complete (line 938, drawn)**
→ 100% UI init (line 957, **log-only, drawing suspended**) →
MENU REACHED (line 958). So the final presented loadscreen frame
is the 88% frame: fill to screen x = 40 + 320·0.88 = **321.6**.

Why it is still on screen during the menu:

- The menu frame never clears: census submit #0 is a fullscreen
  quad with vertex colour (0,0,0,0) and blend on — it paints
  nothing. The presented buffer is cumulative (this is already
  proven for the splash frame, verdict §4).
- The submits that *would* cover the bar region (notably census
  #6, fullscreen main_background at texture alpha ≈0.81) are
  precisely the art submits that verdict §4 proved do **not**
  reach the panel. What does reach the screen over the bar is
  the text batch — and indeed the bar's bottom rows (menu
  y 312–322) are visibly **eroded by LOAD/SETUP forecolor glyph
  pixels drawn over them**, with the glyph bottoms continuing
  below the bar to y 328 over the splash background. Draw order
  in the final image: splash → loadscreen fill → menu text.
- The bar is pixel-identical across shot-mid (16:36) and
  shot-1/shot-2 (16:40) while the client ran thousands of frames
  — a static leftover, not a per-frame draw.

**Open sub-question (stated, not papered over):** of the 88%
loadscreen frame, *only* the fill quad's pixels survive in the
final image. Its background quad (0.05,0.06,0.09)=(13,15,23) is
essentially absent from the Azahar top screen (58 noise pixels
vs 71,601 of splash background (1,2,33)), and the unfilled track
remainder (screen x 322–360, colour (56,61,77)) shows no coherent
segment. So at least one present in the splash → loadscreen →
menu chain is selective/partial. That is the same unresolved
present-path anomaly family as verdict §4 (art submits missing,
splash persisting, text landing) — this lane's evidence convicts
the bar's **identity**, and localises its **persistence** to that
already-open present-path question, but does not explain the
selective survival. It does not need to for the fix decision:
the bar's source is host code with an off switch (below).

**Discriminators that settle identity on hardware beyond any
remaining argument** (any one suffices; all are cheap):

1. Build with `M4_LOADSCREEN_DRAW 0` (the switch already exists
   in loadscreen.cpp) → bar must be **gone**; splash + slab text
   unchanged.
2. Change only the fill colour (e.g. to 1,0,1 magenta) → bar
   must turn magenta, same rect.
3. Cap the drawn stages at 50% → bar must end at screen x 200 =
   **menu x 320** instead of 514.

---

## 3. Hypotheses tested and rejected

### 3a. Slab-union of slabbed text — REJECTED

Every authored text element in the band, from `ui/main.menu`
(assets1.pk3, extracted and read in full):

| item | rect | forecolor | visible |
|---|---|---|---|
| loadgamebutton | 36,310,130,24 | 1 .682 0 (255,174,0) | 1 |
| loadgamebutton_undertext | 36,293,130,24 | **.02 0 .33 (dark blue)** | **0** (mouseEnter only) |
| setupbutton | 456,310,130,24 | 1 .682 0 | 1 |
| setupbutton_undertext | 456,292,130,24 | **.02 0 .33 (dark blue)** | **0** (mouseEnter only) |
| button_glow (on focus/hover) | setitemrect 16,308,210,32 / 416,308,210,32 | shader (dark-blue texture) | 0 |

Four independent failures:

- **Colour:** slabbed text takes the item's forecolor. The only
  yellow text is (255,174,0); the bar is (242,191,51). The
  undertexts — the only items authored at y 292–309 — are
  dark blue and hidden; slabbed, they would be dark-blue slabs,
  not yellow.
- **Coverage:** the bar is solid across menu x 166–456 at
  y 292–310, where **no text item exists at all**.
- **Geometry:** the bar's top (y 292) is 18 px above the LOAD/
  SETUP glyph row (310), and its body (292–310) is fully solid —
  glyph slabs have glyph-height extents and inter-item gaps.
- **Stratigraphy:** in Azahar the LOAD/SETUP glyphs (true
  forecolor) are drawn **over** the bar's bottom rows and
  continue below it. The bar underlies the text; it cannot be
  made of the text.

The glyph batch (census #14, 168 verts, union rect
(19,52)–(350,440)) is therefore not the bar's source either —
and note its union rect doesn't even reach the bar's right half.
(Observation, not pursued: the right-side buttons' glyphs visible
in Azahar at x 457–586 are outside #14's union rect, so the
census's per-batch union does not describe all text placement;
irrelevant to the bar, possibly relevant to the text lane.)

### 3b. Video-window / TexSubImage / YUV — REJECTED

- **Geometry:** census #1 (video window) is (107,150)–(448,342).
  The bar starts at x 64 and ends at x 514 — it extends past the
  window on **both** sides. No TexSubImage defect inside tex2056
  can paint outside the only quad that samples it.
- **Statics:** the bar is pixel-identical (4,202 px) across
  three screenshots spanning ~4 minutes while
  `texSubApplied` climbed through the thousands (the RoQ was
  playing). A video-texture defect would move with the frames.
- **Colour:** the bar is (242,191,51) exactly; the video
  texture's census mean is (0.009,0.004,0.008) — a dark planets
  frame. In `cl_cin.cpp`'s `yuv_to_rgb24`/`yuv_to_rgb`
  (ROQ_ tables, chroma centred at 128), a zeroed block
  (y=0, u=v=0) drives the chroma terms strongly negative and
  clamps to a dark blue/black, and a neutral block (0,128,128)
  converts to black — no zeroed/garbage YUV state converts to a
  bright (0.95,0.75,0.20) yellow. Yellow is not in this
  decoder's failure palette.
- **Code:** the layer's `jkaGLTexSubImage2D`
  (gl-layer/src/gl_texture.c:915) bounds-checks the rect against
  the texture, requires a retained CPU copy and matching bpp,
  and merges with correct strides (dst `(yoffset+y)·t->w +
  xoffset`, src `y·width`, both ×bpp) before a full-level
  re-upload through the shared staged path. No partial-row,
  wrong-stride, or wrong-offset mechanism is present in the
  code as written. (A defect *below* that code, in the staged
  upload, would corrupt the video texture's own pixels — still
  confined to the video quad, still animated. Rejected by
  geometry and statics regardless.)

### 3c. UI paint-code colour fills — REJECTED

`Window_Paint` (m4/code/ui/ui_shared.cpp:8470) emits a
colour-only fill (`DC->fillRect(..., w->backColor)`) only for
`WINDOW_STYLE_FILLED` with no background shader, and a gradient
only for `WINDOW_STYLE_GRADIENT`. In `main.menu`, **no item is
FILLED or GRADIENT**: every art item is `WINDOW_STYLE_SHADER`,
every button is `WINDOW_STYLE_EMPTY` (style 0 — `Window_Paint`
returns before any fill), and the only `backcolor` values in the
file are `0 0 0 0` (controls/setup). The menu-level backColor
path (ui_shared.cpp:6056) has no FILLED window to attach to, the
descText sits at descY 426 (and is text, drawn in the glyph
batch), and the focus pulse animates only the glyph batch's
vertex colour (census #14 col0 0.80→1.00→0.93→0.80). Any
fillRect that did fire would also be a submit — the census
contains no colour-only submit in the band. Nothing in the UI
paint path can produce the bar.

### 3d. Texture content (for completeness) — REJECTED

Full-resolution pixel censuses (not samples) of every texture
that covers the band, extracted from assets1.pk3:
`main_background.tga`, `main_ring.tga`, `main_centerwindow.tga`,
`main_leftwindow.tga`, `main_rightwindow.tga`,
`menu_side_text.tga`, `menu_side_text_right.tga`, and
`menu/splash.jpg` (1024×1024) — **zero yellowish texels in every
one**. (This also re-confirms the verdict doc's splash
elimination at full resolution: splash dominant colour is
(1,2,33), which is exactly the Azahar screenshot's background.)

### 3e. Framing correction

The M4-3 brief's premise — "the bar is not a distinct menu
submit in the Azahar stream, therefore it may be hardware-only"
— is superseded by the Azahar screenshots themselves: **the bar
is present, identically, in Azahar**. It is not a menu submit
because it is not part of the menu frame at all; it is a
previously presented host frame showing through a menu frame
that never clears and whose covering art doesn't land. The
census was never going to see it, on either platform.

---

## 4. Summary for the next lane

- **Bar = loadscreen 88% fill.** Fix options are host-side and
  trivial (gate the loadscreen off after boot, clear/present a
  clean frame before MENU REACHED, or set `M4_LOADSCREEN_DRAW`
  off once the menu is up) — this lane makes no code changes.
- The bar's *persistence* is the verdict-§4 present-path anomaly
  wearing a second costume: expect the same class of residue
  from any host frame presented before the menu until that
  anomaly is fixed.
- Discriminator if anyone disputes it: §2, items 1–3.
