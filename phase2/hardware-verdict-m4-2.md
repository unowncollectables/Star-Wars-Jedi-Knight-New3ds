# JK M4-2 hardware verdict — Nate's photo, Dec 4, 2026

**Evidence** (Nate's hardware photo):
`~/workspace/user/files/30D82D01-DDDA-43D9-946F-C00CACAD1833-photo-4BD2BBED-3D8C-4E58-ADF2-7E16B988D1F6.jpg`
— the M4-2 run. The `m4boot.log` for this run has not arrived; the
photo's bottom screen carries the counters, and every verdict below
that the photo can prove is proven from the photo. Where the photo
cannot witness a claim, that is stated plainly.

**Build under verdict:** M4-2 (tag M4BOOT2, UniqueId 0x4A4C1) — the
four convicted items from the M4-1 hardware-verdict investigation,
nothing speculative. Full record: `phase2/m4-2-impl.md`. In short:
(1) texture row flip implemented once in the layer's staging path
(shared `uploadStagedLevel()` helper in gl_texture.c), gated by
`JKA_GL_FLIP_UPLOAD_ROWS` and compiled in only by the M4 build;
(2) TexSubImage2D implemented for real; (3) HLog serialised through
a std::mutex; (4) labels instrumentation only (CLIPLOG+STATELOG
one-shot armed at MENU REACHED).

**Headline:** three of the four M4-2 items are FIXED on hardware —
the row flip, TexSubImage2D, and the console mutex. The screen the
photo shows is nevertheless still the splash, not the live menu,
and menu text renders as solid slabs. Those two are the M4-3
questions, and both are localised below.

---

## 1. Row flip — FIXED on hardware

The upright image in the photo is `menu/splash.jpg` drawn once by
`R_Splash` (rd-vanilla/tr_init.cpp, R_Init → WIN_Present) — the
image-content match is exact, including the legal fine print
visible at the bottom of Nate's photo. The M4-1 upside-down
presentation is gone.

### Correction to the earlier record — tex 2056

**CORRECTION:** tex 2056 (M4-1 log) is the SPLASH downscaled to
256×256 by the layer's `MAX_TEXTURE_SIZE=256`, **NOT** "the RoQ
cinematic scratch image" as the M4-1 investigation claimed. The
M4-1 record is corrected on this point.

### Flip scope — what is proven, and what is not

- **Proven:** static image uploads through the shared staging
  helper (`uploadStagedLevel`) — the splash is upright on
  hardware.
- **By construction, not witnessed:** TexSubImage re-uploads share
  that same helper, so the cinematic flips identically BY
  CONSTRUCTION — but the videologo window is not visible in the
  photo, so the cinematic's on-screen orientation is not directly
  witnessed.
- **Open:** harness/world builds do not compile the flip in (macro
  off) — world-texture orientation remains an open harness
  question, NOT settled by this photo.

## 2. TexSubImage2D — LIVE on hardware

Bottom-screen counters in the photo: `texSubApplied=5040`,
`texSubDropped=0`, `frames=10,027` at `fps=15.3`, `state=1` — the
menu background cinematic (videologo shader = `videoMap video/ja01`,
drawn in the background_video item's 256×256 centre window) updates
continuously. The M4-1 frozen-first-frame behaviour is gone:
sub-uploads are applied, none are dropped.

The repeating `ENG HACK: approxmimating cinematic for Rage Pro or
Voodoo` line is RoQ_init's notice (the maxTextureSize<=256 clamp);
it prints per cinematic (re)open. It is expected output under the
layer's advertised texture size, not a new fault.

## 3. Console mutex — FIXED

The bottom-screen log in the photo is fully legible, with zero
interleave garbling — contrast the M4-1 photo. The HLog mutex
serialisation works on hardware: worker-thread and main-loop
writers no longer interleave mid-line.

## 4. The screen is still the splash, not the live menu

The menu IS running: MENU REACHED `state=CA_DISCONNECTED`
`keyCatchers=0x2`; ~17–19 submits/frame in Azahar reports,
consistent with the full main.menu item census. But NONE of
main.menu's `WINDOW_STYLE_SHADER` art items reach the screen:

- background `gfx/menus/main_background`
- ring
- centerwindow
- leftwindow
- rightwindow
- `background_text` / `_b` side strips
- starwars logo
- background_video window

The once-presented R_Splash frame shows through everywhere the
menu doesn't draw. Only font-text items appear — and they appear
as SOLID TEXT-COLOUR SLABS (see §5).

Draw order note: `SCR_DrawScreenField` draws UI over the state
field; the splash persists only because the art items don't draw
(this section), not because of draw order.

## 5. Text renders as solid slabs

Proven from the photo at native resolution: EXIT is a solid yellow
slab (glyph quads merged, only vestigial seams); the small yellow
artifact overlapping the splash's "KNIGHT:" colon is the CONTROLS
button text at its authored rect.

**Mechanism localised:** the menu fonts carry glyph coverage
ENTIRELY in the texture ALPHA channel (anewhope.tga pixel census:
empty texels (0,0,0,0), glyph texels (255,255,255,coverage)) — that
coverage is not reaching the framebuffer in the layer's text path.

**Exonerated:** the layer's `convertPixels` (the RGBA8 path
preserves alpha; 565 is only for caller-packed uploads).

**Remaining suspects (UNCONVICTED — they go to the M4-3 census):**

- TEV alpha combine for these draws
- blend-factor translation
- vertex-alpha handling
- the bound texture at glyph submits

No suspect is convicted by this photo; the census decides.

## 6. Label positions — NO global UI offset

Against `ui/main.menu` ground truth (assets1.pk3):

- EXIT (rect 255 444 130 24) sits exactly at its authored
  bottom-centre position in the photo.
- The CONTROLS slab overlays its authored rect (456 212 130 24).
- NEW/LOAD/SETUP share rows y=212/310.

The earlier "labels cropped at the bottom edge" read conflated
EXIT + the splash's own fine print. The labels problem is the
text-rendering problem (§5), not positioning.

## 7. Yellow bar — NOT CONVICTED (eliminations on record)

The wide yellow bar under the logo (menu space ≈ x 107–588,
y 293–336) is NOT:

- **the button_glow texture** — `gfx/menus/menu_buttonback.jpg` is
  a dark-BLUE gradient; wrong colour and shape.
- **splash content** — `menu/splash.jpg` contains no yellow
  element.
- **RoQ content** — all 14 RoQs frame-scanned: openinglogos =
  LucasArts/Raven logos, ja01 = planets, ja02–ja12 + jk0101_sw =
  story/crawl — none matches.
- **jediacademy.tga content** — 2-line lockup, no bar.

It shares the text colour family (forecolor/descColor 1 .682 0)
and spans the LOAD/SETUP row band (buttons y 310–334, undertexts
y 292–317) but is continuous across the centre where no item
exists. **Identity deferred to the M4-3 full-frame submit census.**

**Also unidentified:** the small picture-like object at the
top-left of the photo matches NO main.menu item rect
(uis.debugMode debug text is gated off; reflection and a misplaced
videologo draw are both unproven) — the census will catch it if it
is a submit.

---

## Open items / next step

1. **M4-3 full-frame submit census** — the next step. It owns:
   the §5 text-slab suspects (TEV alpha combine, blend-factor
   translation, vertex-alpha handling, bound texture at glyph
   submits), the §4 missing `WINDOW_STYLE_SHADER` art items, the
   §7 yellow bar's identity, and the unidentified top-left object
   if it is a submit.
2. **Cinematic on-screen orientation** — by construction only
   (§1); not directly witnessed until the background_video window
   itself draws.
3. **World-texture orientation in harness builds** — the flip
   macro is off there; an open harness question, not settled by
   this photo.
4. **This run's `m4boot.log`** — has not arrived; the verdict
   above rests on the photo and its bottom-screen counters.
