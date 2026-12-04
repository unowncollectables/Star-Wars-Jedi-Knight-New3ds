# M3 Ladder Mining — Build 12 log + Nate's 3 photos (Lane C, Dec 4, 2026)

Evidence: `~/workspace/user/files/build11-358200a3.log` — **is** Build 12's
log despite the filename (line 1 and line 1295 both read
`JKA3DS BUILD 12 tag=JKP2-M3LADDER-178`, EXIT clean, 950 frames,
82,790 ms). Design reference: `phase2/m3-redsmear-audit.md` §3 and
`phase2/m2/source/main.cpp` (ladder at lines 298–330, camera at
335–355). Prior verdict: `phase2/hardware-verdict-build7.md`, Build 12
section. This doc mines only what those did not use. Log line numbers
below are this file's.

---

## 1. Timeline reconciliation

### 1.1 The two clocks

The ladder is **time-driven, not frame-driven** (`main.cpp`: 
`ph = ((int)(tSec / 8.0f)) % 4`). The camera is also time-driven:
spawn pan for `t < 20 s`, cut to the NPC group at `t >= 20 s`. Frame
rate differs by ~5× between the two views, so an 8 s phase contains
anywhere from 47 to 265 frames. Any reading that assumes equal frames
per phase is wrong.

### 1.2 Full timeline

| Window | t (s) | Frames | n | ms/frame | Camera | Notes |
|---|---|---|---|---|---|---|
| P-A #1 (lightmap-only) | 0.0–8.0 | 0–46 | 47 | 170.2 | pan | Heaviest pan view (8,802 vrts, chars skinned), r_speeds console spam on, tex 2133 created mid-frame-0 (§3.4) |
| P-B #1 (diffuse-only) | 8.0–16.0 | 47–311 | 265 | 30.2 | pan | Pan rotates into a near-empty view: vrts 8,802 → 299, leafs 49 → 16; Ghoul2 off-screen |
| P-C #1 (stock) | 16.0–24.0 | 312–569 | 258 | 31.0 | pan → **NPC at frame ~545** | r_speeds off after frame 241 (line 1212); camera cut inside this phase (see §1.3) |
| P-D #1 (tc-swap) | 24.0–32.1 | 570–622 | 53 | 152.8 | NPC | First all-NPC phase |
| P-A #2 | 32.1–40.0 | 623–674 | 52 | 151.9 | NPC | |
| P-B #2 | 40.0–48.1 | 675–727 | 53 | 152.8 | NPC | |
| P-C #2 | 48.1–56.0 | 728–778 | 51 | 154.9 | NPC | |
| P-D #2 | 56.0–64.1 | 779–830 | 52 | 155.8 | NPC | |
| P-A #3 | 64.1–72.1 | 831–881 | 51 | 156.9 | NPC | |
| P-B #3 | 72.1–80.1 | 882–932 | 51 | 156.9 | NPC | |
| P-C #3 (partial) | 80.1–82.79 | 933–949 | 17 | 158.2 | NPC | Run ended by Nate (clean exit), not by the ladder |

Cycles 2–3 are metronomic: 51–53 frames per 8 s phase, all phases
within 151.9–156.9 ms/frame. **Ladder phase has no measurable effect
on frame cost** — P-A/P-B/P-C/P-D cost the same in the NPC view.

### 1.3 Where the camera cut actually lands

The `CAMERA phase B` line (1217) sits between the P-C STATELOG
(1214–1216) and `FRAME 546 t=20.2s` (1218), with no per-frame lines
in between (r_speeds was already off). In `main.cpp` the summary
block runs at the end of the same loop iteration whose start first
sees `tSec >= 20`, and `FRAME 546` is printed after that iteration's
render with the incremented counter. So **frame 545 (the 546th
frame) is the first NPC-view frame**: pan = frames 0–544, NPC =
545–949. P-C #1 therefore straddles the cut (312–544 pan, 545–569
NPC); every other cycle-1 phase is single-view.

### 1.4 Apparent inconsistencies, explained

- **P-A #1 at 170 ms/frame vs P-B #1 at 30 ms/frame.** Not a phase
  effect. P-A #1 holds the densest pan view (8,802 vrts, 8,839 tris,
  all three characters on-screen and skinning), pays per-frame
  r_speeds console printing, and includes frame 0's extra work. As
  the pan yaw advances the view empties (by frame ~230: 299 vrts,
  16 leafs, Ghoul2 culled), so P-B #1 and the pan half of P-C #1 run
  at ~18–30 ms/frame. Sub-rates inside FRAMET window 2 confirm it:
  frames 102–311 average 28.6 ms/frame, frames 312–545 average
  17.9 ms/frame (the cheapest stretch starts exactly when r_speeds
  printing stops at frame 241 — console I/O was part of the cost,
  which is why line 1212 says "timings from here are clean").
- **FRAMET windows do not align with ladder phases.** FRAMET/G2COST
  are 10 s wall-clock summary windows (t ≈ 10.0, 20.2, 30.2, 40.4,
  50.4, 60.6, 70.6, 80.7). Each straddles two ladder phases, and
  window 2 (444 frames, wall 22.84 ms/frame) straddles the tail of
  the cheap pan *and* the camera cut — its `ghoul2=0.57` and
  `surfs(w/g/o)=119.9/0.2/0.0` are averages over a window that was
  ~99% empty-pan frames, not evidence the NPC view is cheap. Only
  windows 3–8 (64–66 frames, wall 152–158 ms/frame,
  ghoul2 ≈ 125–128) are pure NPC view.
- **`FRAME`/`SUMMARY` averages are cumulative over the whole run.**
  The run average falls 98.29 → 36.93 ms/frame during the cheap pan
  stretch, then climbs back to 87.15 (SUMMARY, line 1292). That
  87.15 figure describes neither view; do not quote it as a rate.
- **STATELOG submit counts differ (144 / 144 / 36 / 108).** The
  STATELOG captures the *first* multitexture submit after the phase
  change, not a representative one: 144 verts in the dense early pan
  view (P-A/P-B #1), 36 in the emptied pan view (P-C #1), 108 in
  every NPC-view phase. Same mechanism, different first surface.

---

## 2. Photo attribution

Method: the bottom screen is the same console stream as the log.
r_speeds printed exactly one line per frame for frames 0–240 (241
lines, lines 956–1211), so a photo's last visible r_speeds lines
identify its frame directly; after frame 241 the only new console
lines are NOTE/LADDER/STATELOG/FRAME, which are even more specific.

### Photo 1 — `EC3313E0-…-BDB95F0D-….jpg` → **P-A #1, pan view, frame ≈ 10**

Bottom screen, top to bottom: STATELOG unit1
`boundTex=2080 allocLevels=5 texEnvMode=0x1e01 tptr=0x338780
tcSwap=0`, STATELOG submit `count=144 tc0 s=[-1.5000,2.9141]
t=[-1.0000,2.5000] | tc1 s=[0.0039,0.9805] t=[0.0039,0.9961]`,
the StencilOpSeparate line, then r_speeds lines `55/285 … 7784 vrts
8773/8773 tris 7.35MB` followed by `56/285 … 7831 vrts 8802/8773
tris 6.01MB` with leafs falling 49 → 47. That is log lines
959–960 and 962–~972 verbatim — the first ~11 frames of the run.
**Attribution: certain.** Phase P-A (r_lightmap=1), spawn pan,
t ≈ 1.5–2 s.

### Photo 2 — `F71F4874-…-75790D36-….jpg` → **P-A #1, pan view, frame ≈ 35**

Bottom screen: r_speeds lines `56/287 … 7840 vrts 8807/8778 tris
6.01MB` (log 980–987), then `56/301 … 7900 vrts 8839/8810 tris
6.01MB` with leafs falling 47 → 45 (log 988–~997). Speeds ordinal
≈ 34–36, still inside P-A #1 (frames 0–46), t ≈ 6 s, pan view.
**Attribution: certain** (the 287→301 srfs step plus the leafs
sequence 47/46/45 occurs nowhere else in the log).

### Photo 3 — `6B668B6E-…-0CC7E6C0-….jpg` → **P-B #1's last frame (311), at the P-B→P-C boundary, pan view**

Bottom screen: r_speeds lines `29/131 … 577 vrts 306/306 tris
1.02MB` (log 1182+, speeds ordinal 211+), then `29/121 … 534 vrts
284/284 tris 1.02MB` (log 1205+, ordinal 234+), then the final
speeds lines, then `NOTE r_speeds off after frame…` (line 1212),
then the wrapped `LADDER P-C stock-multitexture begin …` line
(1213) at the very bottom edge. So the photo was taken after the
P-C ladder line printed (frame 312's iteration had begun) but
**before any P-C STATELOG line reached the console** — and
STATELOG prints during frame 312's first multitexture draw,
before that frame can present. In every scenario consistent with
the console state, the frame on the top screen is therefore the
last presented frame, **frame 311 = the final P-B
(diffuse-only) frame**, pan view, t ≈ 16.0 s. Caveat, stated
honestly: this is a one-frame boundary call. It rests on the
absence of the P-C STATELOG lines (1214–1216) from the photo;
if STATELOG output could lag a present, the frame could be 312
(P-C stock). No other evidence in the log suggests such a lag.
**Attribution: pan view and boundary — certain; P-B (vs first
P-C frame) — high confidence, not absolute.**

No photo shows the NPC view, P-D, or any cycle-2/3 phase. All
three photos are cycle-1 pan frames. There is **no photographic
evidence about P-D at all** — Nate's "still corrupt" verdict for
Build 12 rests on these pan frames plus his live viewing, which
the log cannot reconstruct.

### 2.1 What the photos prove about the noise

All three top screens show the same signature: red/pink
flat-shaded shapes with correct perspective, and large surfaces
covered in fine multicolour static.

- **Photo 1 + 2 (P-A, lightmap-only).** By design (`main.cpp`
  303–305) r_lightmap=1 skips non-lightmap stages and the lightmap
  stage runs TexEnv=REPLACE (STATELOG confirms: unit1 = tex 2080,
  mode 0x1e01). The effective world-surface texture is the
  lightmap. Lightmap texel content is verified grey/green-grey
  (LIGHTMAPDUMP, line 186: (75,75,75), centre (98,101,80)).
  **Saturated red/pink and rainbow static cannot be lightmap
  texels.** In P-A the sampler is delivering data that is not the
  bound lightmap's content — wrong data, wrong layout, or wrong
  address — on large world surfaces.
- **Photo 3 (P-B, diffuse-only).** r_fullbright=1 binds
  *whiteimage on unit1 (STATELOG: tex 2050, 8×8, 1 level); the
  effective texture is diffuse × white. The same static is
  present. So the noise is **not lightmap-specific** either.
- **Combined:** the noise appears under two mutually exclusive
  texture configurations (lightmap-REPLACE vs diffuse×white),
  with different unit-1 textures (2080 vs 2050) and different
  unit-1 texenv modes. Whatever is broken is in a path **shared
  by both**: the layer's texture-data path itself (upload /
  swizzle / mip layout / level addressing) — not one family's
  texel content, and not a multitexture combine step, because
  neither photo's configuration depends on a two-texture combine
  for its effective colour.

---

## 3. Everything else the log offers

### 3.1 STATELOG census (all 11 phase changes)

Identical at every occurrence; the first submit of each phase:

| Phase | unit0 | unit1 | texEnv u0/u1 | tcSwap | submit | tc0 range | tc1 range |
|---|---|---|---|---|---|---|---|
| P-A (×3) | 2097, 6 lvl | 2080, 5 lvl | 0x2100 / 0x1e01 (REPLACE) | 0 | 144 pan / 108 NPC | wide ([-1.5,2.91]×[-1,2.5] pan; [-1.02,2.91]×[-1,2.5] NPC) | subrange [0.004,0.98]×[0.004,0.996] |
| P-B (×3) | 2097, 6 lvl | **2050, 1 lvl** (*whiteimage) | 0x2100 / 0x2100 | 0 | 144 / 108 | same as P-A | same as P-A |
| P-C (×3) | 2097, 6 lvl | 2080, 5 lvl | 0x2100 / 0x2100 | 0 | 36 pan / 108 NPC | same | same |
| P-D (×2) | 2097, 6 lvl | 2080, 5 lvl | 0x2100 / 0x2100 | **1** | 108 | **exactly P-C's tc1 range** | **exactly P-C's tc0 range** |

Facts this nails down:

- The two client texcoord pointers are **distinct in every
  phase** (tptr 0x336840 vs 0x338780, size=2, stride=0 both) —
  no CPU-side cross-feed.
- tc0 is always the wide diffuse-style set and tc1 the [0,1]
  lightmap-style set in P-A/P-B/P-C — correctly oriented.
- P-D's swap produces an **exact numerical exchange** of the two
  ranges at submit time. The layer's swap mechanism works as
  designed, end to end at the submit boundary.
- Unit 0's texEnvMode is **0x2100 (GL_MODULATE) in every phase,
  including stock P-C** — never inherited ADD or anything else.
- Only 11 STATELOGs for 11 ladder changes: the instrumentation
  fired exactly once per phase, as armed. No phase was skipped
  and no extra phase ran.

### 3.2 Texture creation census

The log carries **no image names** — the GL layer logs only ID,
size, format. Any "name" for a texture ID would be invention;
the census is by ID, in creation order. 83 creations, IDs
2048–2133, **all RGBA8, all `linear-mipmap`**:

- **2048–2074 (27 textures, lines 31–186): pre-world defaults/UI.**
  2048 (256×256, 6 lvl), 2049 (16×16), 2050 (8×8 — later proven
  *whiteimage by P-B's STATELOG), 2051 (8×8), 2055–2071 (mostly
  16×16), 2072 (64×64), 2073 (256×32), 2074 (32×32). **IDs
  2052–2054 were never created** — a 3-ID gap in the default
  block, unexplained by anything else in the log (see §3.4).
- **2075–2096 (22 textures, lines 187–318): the lightmap block.**
  All 128×128, 5 levels, data pointers dense and monotonic
  (0x144f5b00 → 0x146b5400, stride 0x15500). Count matches
  LIGHTMAPDUMP count=22 exactly. **Zero BEYOND-chain events for
  the whole block** (lightmaps are uploaded L0-only, as the
  red-smear audit predicted).
- **2097–2107 (11 textures, lines 319–513): the first world
  diffuse textures after the lightmap block** — ten 256×256
  (2097–2106, 6 levels each) plus 2107 (64×64, 4 levels), all
  created inside LoadWorld (which completes at line 514). 2097
  is the first of them and is the unit-0 texture in **every**
  STATELOG of the run — the single most-sampled world texture
  in the evidence.
- **2108–2132 (25 textures, lines 518–939): post-LoadWorld** —
  created during the three G2CHAR creations (Kyle line 664,
  Luke 799, Reborn 936): a mix of 256×256, 256×128, 128×256,
  128×128, 64×64, 32×64. Character/skin textures.
- **2133 (128×128, line 940): created after the ladder started**
  — see §3.4.

### 3.3 Dropped beyond-chain mips (Build 12's Suspect-1 fix, quantified)

**122 BEYOND events, each immediately followed by "upload
dropped" — zero beyond-chain writes were performed in this
build.** By family:

| Family | Textures affected | Dropped levels |
|---|---|---|
| Pre-world defaults (2049, 2074) | 2 | 6 |
| Lightmaps 2075–2096 | 0 | **0** |
| World diffuse 2097–2107 | 11 (all of them) | 33 (3 each: levels 6,7,8 on 256×256) |
| Post-LoadWorld 2108–2133 | 26 (all of them) | 83 (3 each; 4 each on 2109/2114/2119/2126 — 256×128 / 128×256 — and 2121, 32×64) |
| **Total** | **39 of 83 textures** | **122** |

Accepted upload lines: 523. Every mipmapped non-lightmap texture
in the run attempted beyond-chain writes; in Build 12 every one
was dropped. **The Build 11 overflow-write mechanism did not
operate in Build 12, and the photos show the noise unchanged in
kind.** (Caveat: the in-chain caller levels were still uploaded
twice — layer chain then caller chain overwriting levels
1…maxLevel — exactly as in Build 11. Only the past-the-end tail
changed.)

### 3.4 Anomalies

1. **Tex 2108's data pointer equals tex 2048's** (both
   0x14489c00, lines 518 and 31). Every other creation has a
   unique, roughly monotonic pointer. 2048 is the first default
   256×256; 2108 is the first post-LoadWorld texture. Either
   2048's storage was freed and legitimately reused (nothing in
   the log logs a free), or two live textures alias one
   allocation. Worth a direct check before trusting any
   adjacency theory.
2. **Tex 2133 is created mid-frame-0** (line 940 — after the
   P-A LADDER line 938 and the DrawBuffer line 939, before the
   first r_speeds line 956). A 128×128 texture first referenced
   during the first render, not during registration or G2CHAR
   creation. Registration was not actually complete when
   rendering began; whichever surface owns 2133 was textured
   late, inside the measured frame.
3. **IDs 2052–2054 never created.** A clean 3-ID gap between
   2051 and 2055 in the default-image block. No error line
   accompanies it. Minor, but it means three default images the
   renderer presumably requested do not exist in the layer.
4. **FRAMET window 1 resid=12.71 ms/frame** (line 1068) vs
   1.47–1.53 in every NPC window and 4.08 in window 2. The
   unaccounted section is ~8× its steady-state value during the
   r_speeds/console-spam window — consistent with console I/O
   living in "resid", and a warning that window 1's other
   sections are contaminated too.
5. **Duplicate shader entries ×26** (lines 118–143) during
   shader init — stock renderer noise, but it includes Yavin
   entries (`models/map_objects/yavin/plant`,
   `plant_b`) for the very map being rendered. Not implicated
   in the static (which is texture-shaped, not shader-shaped);
   recorded because nobody had counted them.
6. **Once-only layer lines, complete list** (everything in the
   log that is not a texture upload, r_speeds line, STATELOG,
   LADDER, FRAME/FRAMET/G2COST or NOTE): capability leak
   Enable(GL_TEXTURE_RECTANGLE_ARB) ×1 with BindTexture
   unsupported target 0x84f5 ×3 and the matching Disable ×1
   (lines 52–56, init only); TexParameter with no texture bound
   ×1 (116); DrawBuffer(0x405) recorded ×1 (939, first frame);
   LockArraysEXT bookkeeping ×1 (957, first frame);
   StencilOpSeparate two-pass split ×1 (961, first frame —
   logged once, but the split presumably applies to every
   stencil draw thereafter; the log cannot say). ARB glow skip
   (117) is the Build 8 fix working as designed. **No warning
   of any kind fires after line 1212** — the entire NPC-view
   half of the run (frames 545–949) is warning-free.
7. **ri mem live is frozen at 3,398,456 bytes** from FRAME 102
   to SUMMARY — no allocation growth across 848 frames, three
   ladder cycles and a camera cut. Whatever corrupts the image
   is not a leak or a growing overwrite.

### 3.5 G2COST skinopt A/B (the M3 PATCH 04 experiment, quantified)

The NOTE lines alternate r_g2SkinOpt per summary window
(1,0,1,0,1,0 after the first). In the pure NPC windows the
character vertex counts are identical (2599 / 1895 / 2003 per
frame), so the A/B is clean:

| Window (end frame) | skinopt | Kyle skin | Luke skin | Reborn skin | Σ skin |
|---|---|---|---|---|---|
| 612 | 1 | 5.623 | 4.367 | 4.843 | 14.83 |
| 678 | 0 | 6.627 | 5.041 | 5.703 | 17.37 |
| 744 | 1 | 5.620 | 4.383 | 4.844 | 14.85 |
| 809 | 0 | 6.587 | 5.075 | 5.650 | 17.31 |
| 874 | 1 | 5.640 | 4.394 | 4.867 | 14.90 |
| 938 | 0 | 6.562 | 5.080 | 5.634 | 17.28 |

- **skinopt=1 saves ≈ 2.45 ms/frame of skinning (≈14%)**,
  consistently, per character ≈ 0.95 / 0.68 / 0.82 ms/frame
  (Kyle/Luke/Reborn), i.e. ≈2.16 µs/vert vs ≈2.55 µs/vert.
  Skeletal cost is noise (0.008–0.010 ms/frame) in both modes.
- **But skinning is only ~15–17 of the ~126 ms/frame Ghoul2
  section.** Even deleting skinning entirely would leave
  ~110 ms/frame of Ghoul2 cost unexplained by G2COST — the
  dominant Ghoul2 cost is in surface submission/rendering, not
  in the skinning the A/B toggles. Optimisation effort aimed
  at skinning alone is capped at ~2% of frame time by this
  evidence.
- Window 1's G2COST (skinopt=1, partial views: 1121/799/943
  verts, Σ skin 6.57) gives the same ≈2.2 µs/vert, so the
  per-vertex rate is view-independent.

---

## 4. Bottom line — suspect ranking update (from existing evidence only)

Against the red-smear audit's ranking:

- **Suspect 1 (beyond-chain mip writes corrupt neighbours) —
  KILLED as the Build 12 noise cause, and demoted for Build 11.**
  Build 12 dropped all 122 beyond-chain uploads (§3.3); the
  overflow never happened, and Nate's photos show the same
  noise. If Build 11's noise and Build 12's noise are the same
  phenomenon (same signature, same map, same view), the
  overflow-write theory is dead for both. What survives of
  Suspect 1 is only its in-chain sibling: the caller chain still
  overwrites the layer's chain at levels 1…maxLevel, and
  sub-8×8 levels are still staged raw, unswizzled (audit §2.1).
- **Suspect 2 (tc-set swap at GPU attribute fetch) — KILLED as
  the noise cause.** Log side: CPU wiring is provably correct
  and P-D's deliberate swap exchanges the ranges exactly
  (§3.1). Photo side, decisively: a tc permutation in P-A
  would sample lightmap texels with diffuse coords (grey tiling)
  and in P-B would sample diffuse texels with lightmap coords
  (a stretched smear) — **neither can produce multicolour
  per-texel static, and neither can produce saturated red in
  lightmap-only mode.** A permutation may still exist as a
  second, lesser defect, but it cannot be the static. (No P-D
  photo exists, so the audit's "P-D will look correct" test
  was never actually performed on hardware — that
  discriminator is still unrun, not failed.)
- **Suspect 3 (unit-0 texenv inherited) — KILLED by the log
  alone.** Unit 0 is GL_MODULATE (0x2100) at every STATELOG,
  including stock P-C (§3.1).
- **Suspect 4 (sky dominance) — not supported.** The static
  covers the large *lower* surfaces in all three photos while
  sky-region areas show the flat red/pink shapes; and the
  noise follows the phase changes of the world-surface
  texture configuration (§2.1), which a sky texture would not.
- **PROMOTED — in-chain texture-data layout/addressing in the
  GL layer** (the part of the texture path both photo
  configurations share): mip level content/layout (layer chain
  vs caller chain double-upload, raw-memcpy sub-8×8 levels,
  which mip a distant surface actually samples under
  GL_LINEAR_MIPMAP_LINEAR + r_picmip=1), or level base-offset
  addressing inside the allocated chain. This is the only
  ranked family consistent with all of: noise in P-A *and*
  P-B, non-lightmap colours in lightmap-only mode, per-texel
  static (texels present but wrong — data exists, placement
  wrong), Build 9's small-texture scenes being clean, and the
  noise surviving the beyond-chain fix unchanged.
- **New flag, unranked:** the tex 2108 / tex 2048 pointer
  alias (§3.4.1). If real and live, aliasing is a second
  data-path defect in the same family as the promoted suspect;
  it should be confirmed or cleared before the next build's
  results are interpreted.

**Net:** the existing evidence already convicts the texture
*data* path (in-chain) and clears the texcoord, texenv, and
overflow-write theories. No new hardware run is needed to reach
that conclusion — the next build should instrument/fix mip
content and level addressing, and re-check the 2108/2048 alias,
rather than re-litigating swap or texenv.
