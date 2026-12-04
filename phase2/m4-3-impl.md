# M4-3 Implementation — Full-Frame Submit Census (Dec 4, 2026)

Lane: M4-3 implementation. Scope: replace M4-2's failed one-shot
labels probe with a census that names EVERY submit in a menu frame,
so the three open menu defects from Nate's M4-2 hardware photo can
be convicted from data: (1) none of main.menu's shader-art items
reach the screen (the once-presented R_Splash frame shows through),
(2) font text renders as solid text-colour slabs (glyph coverage
lives in the font texture's alpha and isn't reaching the
framebuffer), (3) a wide yellow bar at menu space
≈(107,293)-(588,336) is unidentified. Capture only — no rendering
fix attempted. Tag: **M4BOOT3**, title slot UniqueId **0x4A4C2**
(after M4-2's 0x4A4C1; ProductCode stays CTR-P-JKM4). Log on
target: `sdmc:/jka/m4boot.log`. Build script:
`phase2/build-m4-3.sh`. Card: `builds/test-card-m4-3.md`.

## Why the census (M4-2 probe post-mortem)

M4-2 armed the layer's one-shot CLIPLOG/STATELOG arms at MENU
REACHED. Each arm clears on its FIRST submit — which is always the
frame's fullscreen background quad — so neither the Azahar run nor,
by construction, the hardware run ever captured an art or glyph
submit. The census has no one-shot semantics: it logs a fixed
number of consecutive submits, each fully identified.

## Changes

1. **`gl-layer/src/gl_texture.c`** — new
   `int jkaTexDebugMean(GLuint name, float outRGBA[4], int *outW, int *outH)`:
   looks the texture up with `texFind`; if it has a retained level-0
   `cpuCopy`, computes the mean colour sampling every 97th texel.
   The CPU copy is in GPU pixel format — RGBA8 texels are
   [A,B,G,R] in memory (emitted back in GL order r,g,b,a), RGB565
   unpacks 5/6/5 with a=1. Returns 1 on success, 0 if no texture /
   no CPU copy. Declared in `gl-layer/src/jka_gl_internal.h` next to
   `jkaTexDebugBoundName`.
2. **`gl-layer/src/gl_core.c`** — submit census next to the
   existing debug arms, hooked in `jkaSubmitInternal` beside the
   CLIPLOG/STATELOG checks:
   `static int jkaCensusLeft` + exported
   `void jkaGLDebugArmCensus(int submits)` (declared in
   `gl-layer/include/jka_gl_platform.h`; no-op stub in the
   `JKA_GL_NO_BACKEND` host-check section, same pattern as the
   other arms). While armed, each submit logs ONE line:
   `jkaGL CENSUS #<idx> count=<censusVerts> rect=(x0,y0)-(x1,y1)
   tex0=<name> <W>x<H> mean=(r,g,b,a) col0=(r,g,b,a) tex2d=<0/1>
   texEnv=0x<mode> blend=<0/1> src=0x<s> dst=0x<d> aTest=<0/1>
   aFunc=0x<f> aRef=<r> depthTest=<0/1>`. The rect is the submit's
   bounds mapped to menu space (x=(ndc+1)/2·640, y=(1−ndc)/2·480),
   computed from the submitted verts through `jkaClipRows` exactly
   as `clipLogSubmit` does; verts with w≤0 are skipped and the rect
   is marked approximate with a trailing `~`. `col0` is verts[0].col;
   tex0 identity is `jkaTexDebugBoundName(0)` + `jkaTexDebugMean`
   (mean −1s and 0x0 dims when no CPU copy is retained). When the
   count is exhausted it logs `jkaGL CENSUS DONE submits=<idx>`.
   Inert unless armed — harness builds' behaviour is unchanged;
   only the M4 host arms it.
3. **`m4/platform3ds/client_boot.cpp`** — at MENU REACHED, the
   CLIPLOG/STATELOG arming is replaced by
   `jkaGLDebugArmCensus(80);` plus the HLog marker
   `M4 CENSUS ARMED: next 80 submits logged with rect/tex/mean/colour (M4-3)`.
   The comment block records why (one-shot arms consumed by the
   first submit — the fullscreen background quad).
4. **Build plumbing** (M4-2 pattern cloned exactly):
   `phase2/build-m4-3.sh` (dir=m4 target=jka3ds_m4boot3
   tag=M4BOOT3, same `JKA_GL_FLIP_UPLOAD_ROWS=1` gate — the flip is
   hardware-proven and is NOT removed); `m4/Makefile` TARGET /
   APP_TITLE / APP_DESCRIPTION → M4BOOT3; `m4/jka-178.rsf` Title →
   M4BOOT3, UniqueId → 0x4A4C2; `m4/source/main.cpp` BUILD_TAG →
   "M4BOOT3".

## Azahar verification (plain Azahar 2127.0.1, CIA-install route)

Isolated dir `phase2/scratch/azahar-m4/` (own display :96), CIA
installed into its virtual SD (title 04a4c200), NCCH booted via
`scratch/azahar-jk.sh`. Evidence:
`scratch/azahar-m4/evidence-20261204-163259/` (m4boot.log copied
in; 1,164 lines).

- `--- Common Initialization Complete ---` (line 939). ✓
- `M4 MENU REACHED state=CA_DISCONNECTED frames=300 fps=14.1
  keyCatchers=0x2` (line 958). ✓
- Flip line present at line 6 (as M4-2). ✓
- `M4 CENSUS ARMED` at line 959; **80 CENSUS lines**, perfectly
  periodic at **17 submits/frame** (4 full frames #0–#67 pattern
  repeats + 12 submits of the fifth), `jkaGL CENSUS DONE
  submits=80` at line 1040. ✓ No rect needed the `~` approx mark —
  every vertex projected cleanly.
- TexSubImage2D healthy all run: `texSubApplied=5689
  texSubDropped=0` at the last frame report; guest ran 5,766
  frames at ~16 fps, no EB-ERROR / FATAL lines.
- Exit: the injected START keypress did not land (the known
  Azahar window-focus quirk — same as M4-2 run 1), so the log ends
  mid-run at the script's kill. Acceptable per the M4-2 run-1
  precedent; M4-2 run 2 already proved this client line exits
  clean, and M4-3 changes no exit-path code.

**No orientation/appearance verdict is claimed from Azahar** —
its present path is known-unreliable for what reaches the panel
(M4-1 impl doc). The census is submit-side data: what the client
hands the layer, with the layer's own records of texture content.
Nate's hardware run produces the same census from the real panel's
build; his photo cross-checks it.

## The census — one menu frame (Azahar, submits #0–#16)

All submits: tex2d=1, texEnv=0x2100 (MODULATE), aTest=0,
aFunc=0x207, aRef=0. Blend src/dst are 0x302/0x303
(SRC_ALPHA / ONE_MINUS_SRC_ALPHA) unless noted.

| # | verts | rect (menu space) | tex | size | mean RGBA | col0 | blend | depthTest |
|---|-------|-------------------|-----|------|-----------|------|-------|-----------|
| 0 | 6 | (0,0)-(640,480) | 2050 | 8x8 | (1.000,1.000,1.000,1.000) | (0,0,0,0) | 1 | 1 |
| 1 | 6 | (107,150)-(448,342) | 2056 | 256x256 | (0.009,0.004,0.008,1.000) | white | 0 | 1 |
| 2 | 6 | (0,0)-(640,120) | 2087 | 64x256 | (0.007,0.004,0.150,1.000) | white | 0 | 1 |
| 3 | 6 | (0,0)-(640,120) | 2088 | 64x256 | (0.009,0.000,0.157,0.110) | white | 1 | 1 |
| 4 | 6 | (0,360)-(640,480) | 2087 | 64x256 | (0.007,0.004,0.150,1.000) | white | 0 | 1 |
| 5 | 6 | (0,360)-(640,480) | 2089 | 64x256 | (0.009,0.000,0.157,0.101) | white | 1 | 1 |
| 6 | 6 | (0,0)-(640,480) | 2090 | 256x256 | (0.008,0.007,0.165,0.812) | white | 1 | 1 |
| 7 | 6 | (105,145)-(447,337) | 2091 | 256x256 | (0.043,0.037,0.203,0.076) | white | 1 | 1 |
| 8 | 6 | (115,117)-(435,357) | 2092 | 256x256 | (0.049,0.049,0.240,0.039) | white | 1 | 0 |
| 9 | 6 | (120,0)-(440,240) | 2093 | 256x256 | (0.030,0.030,0.187,0.366) | white | 1 | 0 |
| 10 | 6 | (120,240)-(440,480) | 2094 | 256x256 | (0.031,0.031,0.221,0.368) | white | 1 | 0 |
| 11 | 6 | (480,80)-(629,401) | 2095 | 256x64 | (0.151,0.213,0.361,0.609) | white | 0 | 1 |
| 12 | 6 | (480,80)-(629,401) | 2096 | 256x256 | (0.646,0.646,0.646,1.000) | (1,1,1,0.247) | 1 | 1 |
| 13 | 6 | (480,80)-(629,401) | 2095 | 256x64 | (0.151,0.213,0.361,0.609) | white | 1 | 1 |
| 14 | 168 | (19,52)-(350,440) | 2083 | 256x128 | (1.000,1.000,1.000,0.124) | grey ≈0.80–1.00 (all four, varies per frame) | 1 | 0 |
| 15 | 6 | (576,0)-(640,36) | 2085 | 128x128 | (0.693,0.557,0.173,0.121) | white | 1 | 1 |
| 16 | 6 | (576,0)-(640,36) | 2086 | 128x128 | (0.037,0.031,0.011,1.000) | grey, fading 0.741→0.212 over the census | 1 (src=0x1 dst=0x1, additive ONE/ONE) | 1 |

Frames repeat identically except #14's col0 (0.804 → 0.996 →
0.929 → 0.800) and #16's col0 fade — both are per-frame animation
in the vertex colours, i.e. the client is alive and animating its
menu state, not redrawing a frozen frame.

## What the census convicts

**(a) The shader-art submits are PRESENT and sane.** Every
art-class item the menu draws is submitted every frame with a real
texture, plausible content, white vertex colour, and correct
blend state: top/bottom bands (#2–#5, dark-blue textures 2087–
2089), a fullscreen dark-blue layer (#6, tex 2090, mean alpha
0.812), the window glow stack around the video rect (#7, #8 —
mean alphas 0.076 / 0.039, i.e. mostly-transparent glow art), the
two centre-column halves (#9, #10), the right-side panel drawn
three times (#11–#13, incl. a grey texture 2096 pass at vertex
alpha 0.247), and the top-right corner item (#15, gold-ish mean
(0.693,0.557,0.173), plus its additive fade pass #16). The video
window itself is #1 (tex 2056, 256x256, near-black mean — the RoQ
frame texture). **Nothing is missing at submit time.** Whatever
keeps the art off Nate's panel happens at or below the layer's
emit/sample stage, not in the client's draw list — the census
exonerates the client and the submit stream. (Which named menu
element each numbered texture is — ring vs logo stage vs window —
is NOT proven by the census; it gives rects and content means, not
shader names.)

**(b) The glyph submit is textbook-correct; the slab fault is
below submit.** All text in the frame is ONE batch: #14, 168
verts (28 quads), rect (19,52)-(350,440) — the menu item list
area. Its texture (2083, 256x128, the font atlas) has mean RGB
**(1,1,1) with mean alpha 0.124 in the retained CPU copy** — pure
white glyphs whose coverage lives entirely in alpha, exactly the
anewhope.tga signature, and the alpha demonstrably SURVIVES into
the layer's retained copy. Vertex colour is an honest white-grey
(col0 ≈ 0.8–1.0, alpha equal), blend is on with
SRC_ALPHA/ONE_MINUS_SRC_ALPHA, texEnv is MODULATE, alpha test off,
depth test off. If hardware shows solid slabs, the alpha is being
lost between this submit and the framebuffer (emit/texenv/GPU
sampling stage) — texture content, vertex colour, blend state and
submit presence are all exonerated by this data.

**(c) No submit is the yellow bar.** No submit in any of the 80
has rect (107,293)-(588,336), overlaps it as its own bounds, or
carries a yellow mean colour at that location. The bar's area is
covered only by: #1 the video window (107,150)-(448,342) — shares
x0=107 and contains y 293–336 but ends at x=448; #6 the fullscreen
dark-blue layer; and the side-panel submits #11–#13 (x 480–629,
y 80–401). The only yellow/gold mean in the frame is #15's
(0.693,0.557,0.173) at (576,0)-(640,36) — top-right corner, wrong
place, mean alpha 0.121. **Conviction: the yellow bar is not a
menu draw item.** It must be content inside a texture that covers
that area (the video frame is the only coloured-content candidate
for x 107–448) or an artefact of a stage the census does not see
(present/composite). The bar's extension to x=588 — past the
video window's 448 — is NOT explained by any submit; that part
stays unproven until the hardware census + photo are compared.

**(d) No submit is the top-left object.** Nothing is submitted at
≈(11,9)-(61,65). That area is covered only by the top band
(#2/#3, fullscreen-width bands (0,0)-(640,120)), the fullscreen
submits (#0, #6), and the glyph batch's union rect (#14 starts at
(19,52) — its individual glyph quads are inside the batch and the
census does not split them). **There is no dedicated top-left
item in the draw stream**; whatever Nate's photo shows there is
band-texture content, a glyph quad inside batch #14, or a
present-stage artefact — the census cannot distinguish those
three, and does not claim to.

## Files changed

- `gl-layer/src/gl_texture.c` — `jkaTexDebugMean()`.
- `gl-layer/src/jka_gl_internal.h` — its declaration.
- `gl-layer/src/gl_core.c` — census arm + `censusLogSubmit()` +
  hook in `jkaSubmitInternal` + host-check no-op.
- `gl-layer/include/jka_gl_platform.h` — `jkaGLDebugArmCensus`
  declaration.
- `m4/platform3ds/client_boot.cpp` — census arming at MENU
  REACHED (CLIPLOG/STATELOG arming removed), comment updated.
- `m4/Makefile` — TARGET `jka3ds_m4boot3`, M4BOOT3 title/desc.
- `m4/jka-178.rsf` — UniqueId 0x4A4C2, M4BOOT3 title.
- `m4/source/main.cpp` — BUILD_TAG `M4BOOT3`, banner lines.
- `build-m4-3.sh` — new (pattern of build-m4-2.sh, flip gate
  unchanged).

## ABI flag-day + frozen title identity (folded in after the census build)

Two programme-support audits landed while M4-3 was in flight; both
were folded into this build before it ships (full rebuild +
repackage; the census code and Azahar gate above are unaffected —
the census evidence was captured with the identical source, only
the enum ABI and packaging changed).

### -fno-short-enums (abi-audit.md JK-1/JK-2b — Sam's hazard, caught on paper)

The entire JK tree was building with **1-byte enums** (devkitARM
default): the ABI audit proved it from DWARF in the shipped
`q_shared.o` (`DW_TAG_enumeration_type` entries with
`DW_AT_byte_size : 1`, e.g. `EPointType`). The live crossing is
the savegame boundary: whole-struct raw writes of enum-bearing
structs (`g_shared.h` `write<>(ps)`, `write<>(teamState)`) against
a desktop x86-64 fixture with 4-byte enums — Sam's five-build saga,
pre-empted here.

- Fix: `-fno-short-enums` added to CFLAGS in `m4/Makefile`
  (CXXFLAGS inherits it) **and** to every harness Makefile
  (`phase1/probe`, `phase1/skinbench`, `phase1/skinbench3`,
  `phase2/smoke`, `phase2/smoke5`, `phase2/smoke6`,
  `phase2/smoke9`, `phase2/m2`) — one flag-day, one ABI across all
  JK trees. Landed BEFORE savegames are a supported feature, so no
  live ARM save exists to invalidate; any save written by a
  pre-flag build would be layout-incompatible.
- **DWARF verification in the shipped objects** (post-rebuild,
  `arm-none-eabi-readelf --debug-dump=info`): `q_shared.o` — all 4
  enumeration types now `DW_AT_byte_size : 4`, including the
  audit's named witness **EPointType = 4** (was 1).
  `ojk_saved_game.o` (the savegame boundary object) — every
  enumeration type at 4, zero at 1. No 1-byte enum remains in
  either object.

### Frozen title identity (fbi-alignment.md)

- **UniqueId `0x4A4C2` and product code `CTR-P-JKM4` are FROZEN
  for the M4 line** — title `0x0004000004A4C200`. Never increment
  again; future M4 builds install over this title and the FBI
  port updater tracks it by this ID.
- The build number rides in the CIA title-version field. The
  audit's suggested `(1<<10)|(N<<4)` encoding does **not** survive
  the shipped makerom binary: empirically it drops the minor and
  micro fields of `-ver` (1072 → 1024, 48 → 0, 2048 → 2048 —
  major field only). The build number therefore rides in the
  **major** field: `-ver N<<10`, displaying as `N.0.0`. M4-3
  ships `-ver 3072`.
- **CIA verification** (TMD parsed from the shipped file):
  title_id `0x0004000004A4C200`, title version **3072 → 3.0.0**.
  The earlier same-day M4BOOT3 package (version 0, pre-flag ABI)
  is superseded by this one; it was never hardware-tested.
