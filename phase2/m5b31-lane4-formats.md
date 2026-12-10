# JEDI KNIGHT — M5B31 Lane 4: Texture Format / Conversion Path Audit

**Scope:** PACK16 state and reach, the ETC1 encode path (timing, cost, win),
which format each texture class actually lands in (M5B30 hardware log),
the RGBA5551 / two-level-alpha opportunity, and mipmap cost. No build
code was edited.

## 0. Tree discrepancy — read first

The lane brief points at `m45-build-tree/`, but that tree is a **stale
snapshot**: its `gl-layer/src/gl_texture.c` is 1,325 lines, still has the
VRAM-first allocation and the M4-era demote machinery, and contains
**zero** ETC1 or PACK16 code (`grep -c "ETC1|PACK16"` = 0). It did not
build M5B30 and cannot answer this lane's questions.

The tree `phase2/build-m5-30.sh` actually compiles is:

- GL layer: `phase2/gl-layer/` (`src/gl_texture.c`, 2,137 lines;
  `src/etc1_codec.{c,h}`)
- Renderer: `phase2/m4/rd-vanilla/` (vendored `tr_image.cpp` etc.)

Everything below is audited from that live tree plus
`~/workspace/user/files/m5b30.log` (7,507 lines). Where the project
verdicts say textures fail to get a "VRAM home", the log's reality is:
**all current-policy textures are linear-heap allocations**
(`C3D_TexInit` / `C3D_TexInitMipmap`; data pointers in the log are
FCRAM-range, e.g. `0x14000000`, `0x165a9c00` — the VRAM-first route was
removed in the M5 combined build). They compete for the 48 MiB linear
heap against the boot carves (log: MAPGLA 11,534,336 B, IMAGESLOT
8,388,608 B, MUSIC 12,582,912 B → **11,363,328 B linear free** after
zone init, at one point `LINEAR free=768`).

## 1. What actually landed, per class (M5B30 log, parsed in full)

335 successful texture builds, **24.37 MiB** of cumulative allocation:

| Format | Builds | Bytes (chain incl. mips) | Class |
|---|---|---|---|
| ETC1 | 159 | 6,926,368 (6.61 MiB) | mipmapped, all-opaque alpha |
| ETC1A4 | 43 | 3,260,352 (3.11 MiB) | mipmapped, any real alpha |
| RGBA8 mipmapped | 3 | 1,048,576 (1.00 MiB) | ETC escapes (see §3) |
| RGBA8 single-level | 73 | 7,053,312 (6.73 MiB) | NoMip, alpha-bearing, < 512×512 px |
| RGB565 single-level | 51 | 4,115,456 (3.92 MiB) | NoMip opaque (PACK16) + native-565 sources |
| RGBA4 single-level | 6 | 3,145,728 (3.00 MiB) | NoMip alpha, ≥ 512×512 px (PACK16) |

Failures: **605 `C3D_TexInit* failed` lines, 373 distinct texture ids**
(232 mipmapped ids each logging an ETC attempt + an RGBA8 fallback
attempt, 140 NoMip ids, 1 extra plain-mipmap failure). Only 1 failed id
ever succeeded later. Failures interleave with successes from early in
the run (first failure at log line 635; 279 successful builds come
*after* it, including 512×512 ETC builds late in the load) — so the
failure mode is **linear-heap contiguity/fragmentation at the moment of
the ask, not a simple total-bytes wall**: 32×32 textures (4–8 KiB)
fail while larger later asks succeed.

Would-be demand of the failed set, at current policy:

- 140 NoMip: 15.49 MiB at RGBA8; 7.74 MiB if every one had packed to
  16-bit (PACK16 already ran on them before the failed init — see §2 —
  so the true figure is between the two). Size histogram is dominated
  by 90× 128×128, plus 8× 512×512.
- 232 mipmapped: level-0 alone is 4.52 MiB as ETC1 / 9.04 MiB as
  ETC1A4; with chains (×~1.33) ≈ **5.9–11.7 MiB** depending on the
  alpha mix (successful-set mix suggests ~7–9 MiB).

## 2. PACK16 — where it is, and its exact reach

`gl_texture.c`, `texMaybePack16()` (JK M5B22, on by default,
`-DJKA_GL_PACK16=0` opts out). Called **only** in `texBuild()`'s
`!wantMips` branch, immediately before `C3D_TexInit`:

- Gate: `bpp == 4`, has CPU copy, not already 565.
- It scans every texel's alpha (`allOpaque()`): **opaque → RGB565**;
  **non-opaque only if ≥ 512×512 pixels** (`JKA_PACK16_RGBA4_MINPIX`
  = 262,144) **→ RGBA4**. Anything else stays RGBA8.
- It packs the retained CPU copy too (halving both homes), sets
  `packed16`, and `jkaGLTexSubImage2D` re-packs sub-rects the same way.
- Receipt: `jkaGL PACK16 rgb565=.. rgba4=.. saved=.. bytes`.

M5B30 receipts: final line `rgb565=75 rgba4=6 saved=11609472 bytes`.
Note the counter counts **pack events, including textures whose
TexInit then failed**: 81 packs vs 57 successful 16-bit builds
(51 RGB565 + 6 RGBA4) — **24 packed textures still failed to
allocate**, and the 11.09 MiB "saved" is therefore an overstatement
of the realised saving.

**Can PACK16 extend to world textures? No — and it shouldn't.**
World textures are mipmapped-intent, so they never reach the
`!wantMips` branch; they take the ETC path (§3), which is strictly
better: an ETC1 chain is 0.5 B/texel ×~1.33 vs a hypothetical RGB565
chain at 2 B/texel ×1.33 (4× worse), ETC1A4 1 B/texel vs RGBA5551's
2 B/texel (2× worse). PACK16's unclaimed territory is not the world —
it is the **sub-threshold NoMip alpha class** (§4).

## 3. ETC1 encode path

**When:** at texture *build* time, on the load path — never at build/
packaging time, no SD cache. The build is deferred until intent is
known (first level>0 `TexImage2D`, `MIN_FILTER` parameter, bind, or
TexSub), then `texBuild()` (`gl_texture.c`, `JKA_GL_ETC1=1` default):

1. Eligibility: `wantMips && !gpuFmt565 && bpp == 4` and the SD-marker
   A/B arm is A (`sdmc:/jka/etc-ab-armb` absent; M5B30 log line 127
   confirms `arm=A`).
2. Alpha policy from the retained level-0 copy: **any texel alpha
   ≠ 255 → ETC1A4, else ETC1** (one linear scan).
3. Level 0 is encoded first (`etc1_codec.c`: per-4×4-block search —
   both flips × {differential 5-5-5, individual 4-4-4} × 8 modifier
   tables, integer SSE, span-guided order with early-out) and its
   round-trip RMSE checked: **RMSE > 10.0 → quality escape**, the ETC
   object is deleted and the texture builds uncompressed RGBA8.
4. Remaining levels are CPU box-downsamples of the level above, each
   encoded on the fly. Caller-supplied mip levels (rd-vanilla's own
   `R_MipMap` chain) are **re-encoded on arrival** and overwrite the
   layer-generated levels — i.e. much of the chain is encoded twice.

**Size win** (per level-0 texel, chain ≈ ×1.333 of level 0):
RGBA8 chain 5.33 B/texel → ETC1 **0.67 B/texel (÷8)**, ETC1A4
**1.33 B/texel (÷4)**. `jkaEtc1LevelBytes` = `(w/4)·(h/4)·(8|16)`.

**CPU cost:** the only hard numbers are from the M5B3 gate record
(`m5-3-etc1-impl.md` §4): host measurement **4.3–11.1 µs/block**,
~930k blocks per full load, +58.6 s guest-elapsed to MAP REACHED in
Azahar (JIT-inflated upper bound, not a hardware prediction). The
M5B30 hardware log carries **no encode-time receipt** — menu loads of
25,136 ms and 23,585 ms are the only load clocks — so the on-device
encode share is still unmeasured. That is an evidence gap, flagged in
the recommendations.

**M5B30 behaviour:** 202 ETC successes (median-quality, `etcrmse`
mostly 0.5–6), **3 RMSE escapes** (tex 2294 16×16 @10.83, tex 2407
8×8 @12.71, tex 2739 256×256 @10.04) + **1 encode failure** (tex 2755
512×256) → the 3 RGBA8 mipmapped builds in §1 (2407's build is
single-level-sized; the class total is 1.00 MiB of chain). And 232
mipmapped textures failed at the `C3D_TexInitMipmap` step itself —
for those the encoder never ran; they died on allocation, in both
ETC and fallback form.

## 4. The half-format opportunity (RGBA5551 / two-level alpha)

### 4.1 The alpha census that bounds everything

From `m5-3-etc1-impl.md` §2 — all 5,875 images in Nate's pk3s,
weighted by level-0 RGBA bytes: **no-alpha 86.0%, alpha-channel-but-
opaque 0.5%, binary (two-level) alpha 1.3%, graded alpha 12.1%.**
Two-level alpha is a *small* population by bytes. Any 5551 estimate
that assumes most alpha textures are cutout is contradicted by this
census.

### 4.2 Where 5551 could actually apply

`GPU_RGBA5551` is a real citro3d format (present in the installed
citro3d source, `texture.c` case `GPU_RGBA5551`), and the ecosystem
precedent is strong (`cheatsheet-texture-audit.md` §93: picaGL maps
GL_RGBA → GPU_RGBA4 always; Spectre maps everything → GPU_RGBA5551).
Our layer currently does the opposite of using it: `convertPixels()`
**expands** caller-supplied 5-5-5-1 and 4-4-4-4 uploads to RGBA8.

The surviving NoMip RGBA8 class (73 textures, 6.73 MiB) is by
construction non-opaque and sub-512×512-px — but its composition
argues against a blanket 5551 conversion:

- The **tiny tail** (23× 32×32, 10× 16×32, 10× 8×16, 3× 16×16 —
  52 textures, only 827,392 B total) is glyph/icon-class. JA's font
  atlases are **graded-alpha** coverage art (the M5B3 record measured
  them round-tripping ETC1A4 at RMSE 0.57–0.64 precisely because the
  alpha is a smooth coverage ramp). Thresholding that to 1-bit alpha
  visibly degrades text. Ceiling if *all* of the tail qualified:
  0.39 MiB saved. Realistic binary subset: much less.
- The **large end** (15 textures ≥ 128×128, 5.94 MiB of the 6.73):
  8× 512×256, 5× 256×256, 1× 512×128, 7× 128×128 (the 128×128s are
  7 of the 15 by count but the big three sizes carry the bytes).
  These miss PACK16's RGBA4 route **only because the threshold is
  pixel-count 512×512**: a 512×256 alpha texture (131,072 px) stays
  RGBA8 while a 512×512 one packs. This is the real unclaimed win —
  and for it, the choice between RGBA4 (4-bit graded alpha, 4-bit
  colour) and RGBA5551 (1-bit alpha, 5-bit colour) must be made
  **per texture from its alpha histogram**: graded → RGBA4,
  two-level → RGBA5551. Both are 2 B/texel; the saving is identical,
  only the quality trade differs. The layer already makes one full
  alpha pass (`allOpaque`); extending it to classify
  opaque / two-level / graded is one more pass at build time.

**Estimate for the two-level subset specifically:** applying the
census's binary:graded ratio (1.3 : 12.1 ≈ 1 : 9.3 of real-alpha
bytes) to the alpha-bearing classes is pessimistic for UI art
(cutout icons/sprites skew binary), so a defensible band for the
NoMip RGBA8 class is **10–30% of its bytes two-level** → 0.7–2.0 MiB
of textures → **0.35–1.0 MiB saved** by 5551-vs-RGBA8 on that subset
alone. The rest of the class's saving comes from RGBA4 (graded),
counted in recommendation R2 — combined, the whole ≥128×128 alpha
class halves regardless of which 16-bit format each texture takes.

### 4.3 A dead end, explicitly: ETC1A4 → ETC1 for cutout world textures

Tempting (43 A4 textures, 3.11 MiB of chain; ETC1 would halve it,
~1.56 MiB) and **wrong**: ETC1 decodes alpha as 255 everywhere, and
alpha-test state is per-draw GL state, not per-texture — with no
alpha in the texture there is nothing for `C3D_AlphaTest` (which the
layer does implement, `gl_core.c`) to discard against. Cutout
foliage/railings would render as solid quads. Rejected; ETC1A4 is
already the right format for graded *and* binary alpha at mipmapped
sizes. (A separate alpha-only companion texture would be a renderer
change, not a format change — out of this lane's remit.)

### 4.4 ETC escapes → 16-bit chains

The 3 escape/failure textures (1.00 MiB of RGBA8 chain) are exactly
the high-detail content ETC1 handles worst and 16-bit handles best.
Gated on the same alpha classification: opaque → RGB565 chain,
two-level → RGBA5551 chain, graded → stay RGBA8. Saving if all three
qualify: **0.50 MiB**. Small, but these are also the textures whose
RGBA8 chains are the largest single mipmapped allocations.

## 5. Mipmaps — generated, stored, paid for, and never sampled

- **Generated:** yes, twice over. The layer box-downsamples level 0
  level-by-level at build (`downsample()`), *and* rd-vanilla uploads
  its own authored `R_MipMap` chain, which the layer converts/encodes
  on arrival and writes over the generated levels.
- **Stored:** yes, in full. `C3D_TexInitMipmap` allocates the whole
  chain; successful M5B30 mipmapped builds: chain 10.71 MiB vs
  level-0 8.04 MiB → **2.68 MiB (25% on top of level 0) is levels
  1+** (ETC1: 1.73 MiB, ETC1A4: 0.81 MiB, RGBA8 escapes: 0.26 MiB).
- **Sampled:** **no.** Since M5B4, `texBuild` pins `tex->maxLevel = 0`
  at build and `jkaTexReassert` re-pins it at every bind, for *every*
  texture, whatever the min filter says ("SINGLE-LEVEL EVERYWHERE" —
  chains stay allocated and fully uploaded; they are simply never
  sampled past level 0, the configuration the Quake-3DS audit found
  in every shipping 3DS renderer). The M5B30 log also shows **687
  caller mip-level uploads dropped** as beyond the allocated chain —
  pure wasted conversion work in the renderer/layer on top.
- **Cost beyond bytes:** every generated level is also *encoded*
  (ETC) — roughly a third more blocks than level 0 alone — and the
  caller chain then re-encodes over it. Dropping chains cuts encode
  CPU by ~25% as well as the 2.68 MiB.
- **Caveat:** citro3d's level addressing was verified (in-code
  comment, `texBuild`) to walk `tex->size`, not `maxLevel`, so the
  pin is safe today. Making single-level *real* (allocating only
  level 0) is a different change from the pin: if any future build
  un-pins maxLevel to restore true mip sampling (a legitimate
  quality/perf lever at grazing angles), chains must come back.
  This is a policy decision for the build, not a free lunch — but
  under the *current* shipped policy the 2.68 MiB buys literally
  nothing that is ever read by the GPU sampler.

## 6. Recommendations (sized, in priority order)

| # | Change | Textures affected (M5B30 evidence) | Bytes saved | Risk |
|---|---|---|---|---|
| R1 | **Allocate single-level only** for mipmapped builds (`C3D_TexInit` with GPU_ETC1/ETC1A4/RGBA8 instead of `C3D_TexInitMipmap`), matching the already-shipped maxLevel=0 sampler pin; drop the layer-generated chain and let caller levels >0 drop at the door | 205 successful mipmapped builds; also shrinks every failed mipmapped ask | **2.68 MiB** on successes; **~1.5–3.0 MiB** off the failed set's demand (chain overhead on 4.52–9.04 MiB of level-0); ~25% of ETC encode CPU | **Medium.** Reverses if true mip sampling is ever wanted (then restore chains deliberately, as its own build). Needs the Azahar visual gate to confirm no regression — under the current pin, sampled output should be identical by construction |
| R2 | **Lower the PACK16 alpha threshold** from ≥512×512 px (262,144) to ≥128×128 px (16,384), with per-texture format choice by alpha class: graded → RGBA4 (as today), two-level → RGBA5551 (new `gpuFmt5551` alongside `gpuFmt565`/`gpuFmtRgba4`; pack + TexSub re-pack paths extended the same way) | Successful NoMip RGBA8 ≥128×128: 21 textures (8× 512×256, 5× 256×256, 1× 512×128, 7× 128×128) = 6,225,920 B at RGBA8; plus up to 90× 128×128 among the failed NoMip set | **3.11 MiB** on successes (halved to 2 B/texel); up to **~2.8 MiB** off failed-set demand | **Low–medium.** RGBA4 colour/alpha banding on menu art is already the accepted M5B22 trade at ≥512²; extending it downward is the same trade on smaller art. 5551 branch is new code — gate it on the alpha classification, default to RGBA4 when unsure |
| R3 | **RGBA5551 for the two-level subset of the remaining small NoMip RGBA8** (< 128×128 after R2), using the same alpha classification | 52 tiny textures, 827,392 B total; est. 10–30% two-level | **0.04–0.12 MiB** realistic (0.39 MiB absolute ceiling) | **Low** if classification-gated; **do not** blanket-convert — the font/glyph class in this tail is graded-alpha and 1-bit alpha visibly damages text. Worth doing only as a by-product of R2's classifier, never standalone |
| R4 | **ETC escapes/failures → 16-bit mip chain** (opaque → RGB565, two-level → RGBA5551, graded → stay RGBA8), instead of the current unconditional RGBA8 fallback | 3 textures in M5B30 (2294/2407 are tiny; 2739 256×256 and 2755 512×256 carry the bytes — 3 RGBA8 mip builds, 1,048,576 B of chain) | **~0.50 MiB** if all qualify | **Low.** These are the highest-RMSE (most detailed) textures, where 16-bit uncompressed beats ETC1 quality anyway; alpha gate protects the graded case |
| R5 | **Add an encode-time receipt** (aggregate ETC encode ms + block count per load, logged at MAP REACHED alongside the existing COPY RELEASE line) | n/a — instrumentation | 0 B; closes the §3 evidence gap so the pre-encode-cache question (specced in `m5-3-etc1-impl.md` §4, est. 4–10 s CPU/load from host rates) can be decided on hardware data instead of Azahar's inflated +58.6 s | **None** (log-only, SD file, per the quiet-screens rule) |
| R6 | **Rejected: ETC1A4 → ETC1 + alpha-test for cutout world textures** | 43 ETC1A4 textures, 3.11 MiB chain | (would be ~1.56 MiB) | **Rejected on correctness** — ETC1 carries no alpha for the alpha test to test; cutout surfaces render solid. See §4.3 |

**Combined effect of R1 + R2 + R4:** ~**6.3 MiB** off the successful
set's 24.37 MiB, and ~**4.3–5.8 MiB** off the failed set's would-be
demand — against a texture span that ended the M5B30 zone init with
11.36 MiB free. That does not by itself guarantee all 373 failed
textures land (their failures are fragmentation-shaped, §1), but it
shrinks both the total demand and the largest single asks
(e.g. a failed 512×512 NoMip drops from a 1 MiB RGBA8 ask to
512 KiB packed; a 512×512 ETC1A4 chain drops from 349,504 B to its
262,144 B level 0), which is the direction fragmentation failures
respond to. Format work should land together with — not instead
of — whatever the allocation/arena lane recommends.

## 7. Evidence index

- Live layer: `phase2/gl-layer/src/gl_texture.c` — PACK16
  (`texMaybePack16`, ~line 1156–1218), ETC build path (~1246–1344),
  single-level pin (M5B4 header note + `texBuild`), `convertPixels`
  5551/4444→RGBA8 expansion (~765–790); `phase2/gl-layer/src/
  etc1_codec.c` (`jkaEtc1LevelBytes`, line 346).
- Alpha test exists: `phase2/gl-layer/src/gl_core.c` (`C3D_AlphaTest`,
  ~line 1079); `GPU_RGBA5551` in the installed citro3d source
  (`~/workspace/toolchain/src/citro3d/source/texture.c`, line 13).
- Log: `~/workspace/user/files/m5b30.log` — all counts/bytes in §1/§5
  parsed from its `jkaGL: texture … fmt=… storage=… levels=…
  chainbytes=…` build lines, `C3D_TexInit* failed` lines, PACK16
  receipts, and zone-init linear-free lines.
- Prior records: `phase2/m5-3-etc1-impl.md` (alpha census, encode
  cost, gate table), `phase2/m5-22-impl.md` (PACK16 provenance),
  `phase2/cheatsheet-texture-audit.md` §93 (picaGL/Spectre 16-bit
  precedent), `phase2/hardware-verdict-m5b29.md` §77 (failure totals
  framing).
