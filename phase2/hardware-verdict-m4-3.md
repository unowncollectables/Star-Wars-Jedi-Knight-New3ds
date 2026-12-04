# JK M4-3 hardware verdict — Nate's log, Dec 4, 2026

**Evidence** (Nate's hardware log):
`~/workspace/user/files/m4boot-0f545283.log` — 1,223 lines, tag
`M4BOOT3`. **No photo has arrived for this run** — every verdict
below is log-side; the eyes facts that remain open are listed in
§8 and are not guessed.

**Build under verdict:** M4-3 (tag M4BOOT3, **frozen title
0x0004000004A4C200**, UniqueId 0x4A4C2, product CTR-P-JKM4,
**version 3.0.0**) — M4-2's content (row flip + real
TexSubImage2D + console mutex) plus the **full-frame submit
census** and the **`-fno-short-enums` flag-day**. Full record:
`phase2/m4-3-impl.md`, card: `builds/test-card-m4-3.md`.

**Corrections to the test brief, from the records:** M4-3 shipped
**no yellow-bar fix and no label-position fix** — it is a
capture-only build ("this build diagnoses, it does not fix" —
test card). And the M4-2 one-shot labels probe was replaced, not
re-armed: its post-mortem (`m4-3-impl.md`) showed each one-shot
arm clears on the frame's first submit (always the fullscreen
background quad), so it could never capture a glyph submit. The
census is the labels/yellow-bar instrument for this run.

**Headline:** clean boot to menu, census captured 80/80 submits
on hardware with values identical in structure to Azahar's,
TexSubImage2D live with zero drops, START exit clean — the
clean-exit streak (M4-1, M4-2, M4-3) holds. The yellow bar's
identity was already convicted by the M4-3 yellowbar lane
(loadscreen residue, `m4-3-yellowbar.md`); this log corroborates
its mechanism on hardware (§4).

---

## 1. Boot → MENU REACHED — clean

- Line 1: `JKA3DS tag=M4BOOT3 rsf-SystemModeExt=178MB`;
  `APPMEMALLOC limit = 186646528 bytes … MATCHES 178MB PROFILE`;
  `MODEL new3ds=1`.
- LOADSTAGE walks 8 → 24 → 40 → 72 → 88 → 100 with no gaps;
  `--- Common Initialization Complete ---` at line 1013.
- Line 1029: `M4 MENU REACHED state=CA_DISCONNECTED frames=300
  fps=12.6 keyCatchers=0x2` — the watchdog state, same as M4-1/2.
- Zero `EB-ERROR`, zero `M4 FATAL` in the whole log.

**Menu fps:** the `fps=` figures are cumulative averages from
boot, so they climb all run as cheap menu frames dilute the slow
init: 12.6 at MENU REACHED (M4-2's Azahar run showed 14.0 at the
same marker; M4-2's hardware photo showed 15.3 at frame 10,027),
13.8 at frame 695 (50.4 s), 17.3 at frame 1042 (60.4 s), and
22.8 overall at exit (frame 1600, 70.1 s). Interval rates from
the log's own counters: ≈34.7 fps across 50.4→60.4 s and
≈57 fps across the final 60.4→70.1 s window — the late windows
are far faster than the boot-diluted averages, plausibly the
menu settling post-cinematic. **No perf regression vs M4-2; at
the comparable early marker M4-3 sits in the same band.**

Draw profile note: the per-report submit/vertex counts jump at
the frame-695 report (verts 39,864 → 153,816 per window) and
again at frame 1042 (164,184) — the full menu draw set is
submitting; nothing anomalous accompanies the jump (no errors,
fps rising through it).

## 2. TexSubImage2D — live, zero drops

`texSubApplied` climbs monotonically in every frame report —
56 → 134 → 191 → 269 → 353 → **395** (last report, frame 1042)
— with **`texSubDropped=0` in every single report**. No report
prints in the final ~10 s window, so 395 is a floor, not the
final count. The M4-1 frozen-first-frame behaviour stays dead on
hardware.

## 3. Labels — the census speaks; positioning was already settled

The census (armed at line 1030, `M4 CENSUS ARMED`; `CENSUS DONE
submits=80` at line 1111) captures a repeating 17-submit frame
cycle. The text submit is **census #14, present in every cycle**:

- `count=168` (28 glyph quads batched), rect union
  **(19,52)–(350,440)**, tex0=**2083** (256×128 font page),
  retained-copy mean (1,1,1,**0.124**) — white glyphs, coverage
  in alpha, exactly the font's known pixel census.
- `texEnv=0x2100` (MODULATE), blend SRC_ALPHA /
  ONE_MINUS_SRC_ALPHA (0x302/0x303), aTest=0, depthTest=0 —
  textbook-correct at submit time, matching the text-slab lane's
  static read (`m4-3-textslab.md` §0).
- `col0` pulses across cycles — 0.867 → 0.941 → 0.843 → 0.996 —
  the focus-pulse animation modulating the batch's vertex
  colour, i.e. the text path is alive and animating, not stuck.

**Positioning:** the M4-2 verdict (§6) already settled this
against `ui/main.menu` ground truth — **no global UI offset**;
EXIT sits at its authored bottom-centre rect, and the earlier
"labels at the bottom edge" read conflated EXIT with the
splash's fine print. M4-3 contains no position fix because none
was warranted. What remains open for text is the **slab**
problem (glyphs rendering as solid colour), whose convicted
mechanism is now the font texture's mip defect — built
mipmapped despite the renderer's NoMip registration, with
`maxLevel` re-pinned to 4 on every bind, so glyph alpha is
mip-attenuated at menu scale (`m4-3-textslab.md` §5). The
census carries no maxLevel field, so this log neither adds to
nor subtracts from that conviction; its fix belongs to the next
build, not this one.

One census observation carried over from the yellowbar lane:
#14's union rect covers the left-side buttons only; the
right-side buttons' glyphs (visible in Azahar at x 457–586)
fall outside it — the per-batch union does not describe all
text placement. Noted for the text lane; not a defect claim.

## 4. Yellow bar — identity already convicted; this log corroborates

The bar was convicted by the M4-3 yellowbar lane
(`m4-3-yellowbar.md`) from the Azahar grabs + Nate's M4-2 photo:
**it is the M4 host loadscreen's 88% progress-fill, left in the
presented frame** — colour (242,191,51) = the fill's
(0.95,0.75,0.20) exactly; geometry x 64–514, y 292–322 (menu
space) matches the 88% fill rect; it is not a menu submit at
all, which is why no census could ever see it as one.

This hardware log corroborates the mechanism at both ends:

- **Stage history matches:** LOADSTAGE drawn stages end at
  **88%** (line 1012); the 100% line (1028) reads *"log-only:
  in-loop LoadScreen drawing suspended"* — on hardware, as in
  Azahar, the last loadscreen frame ever drawn is the 88%
  frame whose fill the bar is.
- **The census contains no yellow submit:** across all 80
  submits, no wide horizontal band carries a yellow mean. The
  fullscreen/centre submits are dark blue (bands #2–#5 mean
  ≈(0.007,0.004,0.150); fullscreen #6 ≈(0.008,0.007,0.165) at
  alpha 0.812). The only gold-family mean in the census is #15
  (tex 2085, mean (0.693,0.557,0.173)) — a 64×36 element at the
  top-right corner (576,0)–(640,36), not the bar.
- **Census #0** is the fullscreen quad with vertex colour
  (0,0,0,0) and blend on — it paints nothing, i.e. the menu
  frame never clears, which is the persistence half of the
  conviction (the §4 present-path anomaly family of the M4-2
  verdict).

Whether the bar was visible on the panel in *this* run is an
eyes fact (§8) — but per the conviction it should be, identical
and static, until the host-side fix (gate the loadscreen off /
present a clean frame before MENU REACHED) lands in a later
build. M4-3 attempted no such fix, by design.

## 5. START exit — clean; the streak holds

- `IN: START pressed -> exit requested`
- `M4 EXIT requested (START/HOME): frames=1600 elapsed=70123 ms
  — leaving client loop cleanly`
- `M4 host: GL layer shutdown done`
- `JKA3DS tag=M4BOOT3 EXIT clean`

No crash dump, no hang. M4-1 (hardware), M4-2 (Azahar + photo
run), M4-3 (hardware): **three for three clean START exits.**

## 6. Enum ABI — no sign of trouble; scope of that statement

Nothing in the log suggests ABI trouble: the client booted
through its own Com_Init/CL_Init to its menu on the
`-fno-short-enums` build (flip + flag lines present; init log
line 6 confirms the M4 build configuration), ran 1,600 frames,
and exited clean. Honest scope: **a menu run neither writes nor
loads a savegame**, so this run cannot prove the flag-day at
the boundary it protects. The proof remains the rung-5 fixture
load (the desktop-written reference save) in the M5 plan —
unchanged by this verdict.

## 7. Errors, warnings, firsts

- **Errors:** none. Zero `EB-ERROR`, zero `M4 FATAL`, zero stub
  drops (`texSubDropped=0` throughout; the only `STUB` line is
  the documented `Sys_SetProcessorAffinity` no-op).
- **Warnings, all benign/expected:** 9× `^3WARNING: Can't
  locate precache sound Line #32 of File 'ui/main.menu'` —
  sound is baked off (`s_initsound 0`), the menu file still
  tries to precache; the GL-extension "not found" lines are the
  engine's normal capability probing against the layer's
  advertised subset; `couldn't exec autoexec_sp.cfg` is stock.
- **Firsts:** first M4 hardware run on the **frozen title**
  (0x4A4C2, v3.0.0 — future M4 builds update this title in
  place); first hardware run of the **flag-day build**; first
  **census captured on hardware** (80/80, `CENSUS DONE`), with a
  frame cycle structurally identical to Azahar's — the census
  is now a platform-independent instrument.

## 8. Eyes facts still open (photo not yet received)

The M4-3 test card asked for one menu photo as a census
cross-check. It has not arrived with this log, so the following
remain **unproven for M4-3 specifically** and are not guessed:

1. Splash/menu upright on the panel in this run (proven for
   M4-2 by photo; M4-3 changes no rendering, but the photo is
   the witness, and it is outstanding).
2. The yellow bar's presence on the panel in this run
   (identity convicted, §4; per-run visibility is eyes-only).
3. Text slabs' appearance in this run (mechanism convicted
   statically, §3; the panel is the witness).
4. Cinematic on-screen orientation — still by-construction
   only (flipscope audit, `m4-3-flipscope.md`: the flip is a
   single choke point, every upload path flips exactly once in
   M4 builds; the log carries no orientation evidence and
   cannot).

Per the no-retest rule these fold into the next M4 build's run,
not a re-run of M4-3.

---

## Bottom line

M4-3 did everything it was built to do on hardware: the frozen
title boots the real client to its menu, the census captured
the full menu frame (and matches Azahar submit-for-submit in
structure), TexSub stays at zero drops, the flag-day build runs
clean, and START exits clean for the third M4 run in a row. The
three visible menu defects are no longer mysteries — splash
persistence and the yellow bar are the present-path/loadscreen
residue pair, and the text slabs have a convicted mip defect —
all three now belong to fix builds, not diagnosis builds.

---

## 9. Photo verdict — §8 items 1–3 closed (photo received Dec 4, 2026)

Nate's M4-3 menu photo (`281C4425-…-C970BC7A….jpg`) arrived
after the log verdict above was filed. It is the eyes half of
this run's record; per the no-retest rule everything below rides
forward into M4-4, nothing here asks for an M4-3 re-run.

1. **Splash upright — CONFIRMED on the panel this run** (§8.1
   closed). The lockup reads correctly, third M4 build in a row
   for the flip (M4-2, M4-3 log-side, now M4-3 eyes).
2. **Yellow bar — PRESENT** (§8.2 closed), same band, same
   character as M4-2, including the step at its right end where
   the LOAD/SETUP glyph rows erode the fill's bottom edge.
   Fully consistent with the convicted identity (§4 +
   `m4-3-yellowbar.md`): the host loadscreen's 88% progress
   fill persisting because the menu frame never clears.
   **M4-4 fix (already specified): clear/present a clean frame
   at menu entry so no loadscreen residue survives.**
3. **Labels — present, alive, and slabbed** (§8.3 closed).
   NEW and EXIT sit at their authored bottom-row positions and
   **EXIT is focus-highlighted — the focus pulse works**, so the
   client is navigating, not frozen. The glyphs themselves are
   **smeared slabs**: horizontally streaked, with faint repeated
   glyph ghosts along the NEW/EXIT and desc rows — the panel
   witness for the textslab conviction (`m4-3-textslab.md`):
   the batch submits perfectly (census §3) but the font texture
   is built mipmapped despite its NoMip registration, maxLevel
   re-pinned to 4, so glyph alpha is attenuated/smeared at
   sampling time. The slab is the font texture, not the submit.
   **M4-4 fix per `m4-3-textslab.md`.** The CONTROLS slab again
   overlaps the splash's "KNIGHT:" at its authored rect — same
   mechanism, not a new defect.
4. **Cinematic orientation (§8.4) — still open.** The video
   window does not visibly draw in this photo either, so the
   panel still cannot witness it; by-construction only
   (`m4-3-flipscope.md`). Rides to M4-4 with the art-absence
   arms.

### 9a. NEW: garbled static block, top-left corner

Not in the log verdict; first filed here. A hard-edged block at
the top screen's top-left corner: photo-measured at roughly
**menu (3,3)–(79,111)** (±~15 menu px; the screen is
photographed near-square-on, corners as reference frame). At
native resolution it is **not** uniform noise: a solid black
rectangle inset at its top-left, with dense glyph/atlas-like
debris — rows of tiny marks — to the right and below it in an
L. A smaller, more structured object sat at the same corner in
the M4-2 photo; in M4-3 it is larger and fully garbled.

What the census/log already says about that corner:

- The only **discrete** menu submits touching the corner are
  the cursor pair, census **#15/#16**, authored **(0,0)–(48,48)**
  (`UI_DrawHandlePic(...,48,48,Assets.cursor)`,
  `m4-3-artabsence.md`). The hardware census in this run's log
  carries them identically: #15 tex 2085 128×128, mean
  (0.693,0.557,0.173,0.121); #16 tex 2086 — **256×256 on
  hardware vs 128×128 in Azahar**, mean ≈ (0.031,0.026,0.009,1),
  additive (ONE/ONE), col0 pulsing 0.302→0.369 (the cursor is
  animating). The 2086 size divergence between hardware and
  Azahar is noted, unexplained, and may be relevant.
- The block **overflows** the cursor rect (~76×108 measured vs
  48×48 authored), so the cursor alone is **not** convicted as
  the whole block. The overflow area is covered only by the
  fullscreen submits (#0/#6) and the left side-strip pair
  **#2/#3** (`background_text`, authored (0,0,160,480)) — a
  glyph-strip texture, and the debris's character (rows of tiny
  glyph-like marks) is consistent with strip/atlas content
  sampling wrongly. But the art items are otherwise
  proof-absent on hardware (§-artabsence), so a partial landing
  of the strip would itself be new information. Unconvicted.
- **Ruled out:** loadscreen elements (`m4/source/loadscreen.cpp`
  draws a fullscreen background, the progress bar, and stage
  text — no corner element exists to leave behind; its one
  convicted residue is the bar, already accounted for);
  splash content (menu/splash.jpg's corner is plain dark);
  the consoles (the host console renders on the bottom screen —
  visible in this same photo, showing census lines #77/#78 —
  and the client console draws nothing while closed).

**M4-4 discriminators (ride forward, no retest):**
(a) **D-pad moves the UI cursor** (`IN_Init`: dpad=cursor) —
if the block's top-left cell follows D-pad input on the next
run's photo, that cell is the cursor; what stays behind is the
second source. (b) The art lane's **CENSUS2** arm logs tc
ranges for #2/#3/#15/#16 — a tiling or out-of-range tc on the
strip or cursor convicts the debris source directly.
(c) Fallback: a hide-cursor arm (skip #15/#16 for a few frames)
— the block shrinks by exactly the cursor cell, or it doesn't.

### 9b. Block identification — Nate's hypothesis, UPHELD

Filed after §9a, on Nate's own read of the photo, which he
stated before any of this analysis: *"that moving changing
block in the corner is the same thing it always is and it's
some kind of effect or video or something not properly
mapped."* **The identification came from Nate**; the crew's job
was to test it, and it holds on every check:

**The block is the menu's background-video texture — the ja01
RoQ cinematic (layer tex 2056) — reaching the screen at the
top-left corner, at a fraction of its size, instead of
visibly at its authored window. Nate's mechanism call
(a video/effect element with a wrong rect/UV mapping) is the
conviction.**

Evidence chain:

1. **The M4-1 photo is the key witness.** In M4-1 the corner
   object is a clean, recognizable still: a bright round body
   over horizontal banded glow, above a dark speckled field.
   ja01.roq (512×512, extracted and decoded for this check) is
   a planet scene — an orange planet over a blue-white
   atmosphere limb on a starfield — the only space-scene video
   anywhere in the menu's assets, and the still's three
   elements are its three elements. (Stated honestly: a strong
   content match, not a pixel match — the still is a small
   photographed LCD region and its planet reads yellow where
   the file's is orange.)
2. **The animation tracks TexSubImage's liveness exactly.**
   M4-1 had no working TexSubImage (calls dropped): the corner
   object is a frozen still. M4-2 made TexSubImage real: from
   that build on, Nate observes the block moving/changing
   live. The only texture in the client whose *content*
   updates per frame is the cinematic texture (this run's log:
   texSubApplied climbing throughout, zero drops). Every other
   animated menu element animates UVs or vertex colour over a
   static texture (ring rotate, side-text scroll, env-logo
   sheen, cursor wave) — and none of them sits at the corner
   with matching content: the strip's glyphs are sparse and
   blue (extracted and compared), the cursor is a 48×48 gold
   hilt icon (extracted and compared), the ring is a blue
   annulus (extracted and compared).
3. **The mapping is wrong in exactly Nate's sense.** The
   census proves the client submits tex 2056 once per frame,
   at the correct authored window rect (200,144)–(456,400) —
   and that draw does not visibly land there (art-absence,
   `m4-3-artabsence.md`: submit #1 is proof-absent; the
   splash's logo shows through its rect). The same texture's
   pixels instead appear at the corner at roughly
   (0,0)–(79,111). Client-side rect: correct. Where the pixels
   land: wrong. That is a layer-side misplacement of the
   cinematic submit, not a menu-content error.
4. §9a's eliminations stand and support this: the cursor
   alone underfills the block's rect, the loadscreen draws no
   corner element and no texture at all, and no other menu
   submit touches the corner discretely.

**What remains unproven (stated plainly):** the exact
transform that displaces the submit — whether the emitted
GPU state for submit #1 diverges from the census-computed
clip rows at emit time (the art lane's S3 frame-discipline
suspect is the natural home), or whether a second draw of the
same texture outside the census's 5-frame window is the
carrier. The corner block and the missing window video are
one submit's two symptoms, so this is the art-absence
defect seen from the other side.

**M4-4 arms (ride with the art-absence build, alongside the
clear-at-menu-entry fix and the font maxLevel fix):**
(a) CENSUS2 logs the *emitted* clip rows / MVP for the
tex-2056 submit, not just the submitted-vert computation —
a divergence convicts the emit path directly.
(b) A **cinematic-freeze arm**: skip TexSub re-uploads for
one window mid-run — if the corner picture freezes while the
rest of the menu continues, the identity is hardware-proven
in the same run that fixes it.
(c) The fix itself is whichever of the art lane's keyed
candidates the arms select; success is read off one photo:
video playing in its centre window, corner clean.
