# JEDI KNIGHT — M5B31 Lane 5: zero3ds texture-cache transfer

**Build fed:** M5B31 (version 36.0.0). **Lane scope:** read the zero3ds
(Fatal Frame / gettoaster) dossier's texture sections in full, read JK's
actual texture manager, map each zero3ds texture technique onto JK —
(a) does it address a failure mode M5B30 actually exhibits (evidence:
`~/workspace/user/files/m5b30.log`, the hardware log, 7,507 lines),
(b) what adopting it concretely means in JK's code, (c) adopt in
M5B31 vs later, with reasons. No build code was edited.

## 0. Sources, and one tree discrepancy the orchestrator should know

- Dossier: `~/workspace/jak-3ds-port/research/zero3ds-comparison.md`,
  §2.3 (GS memory model + texture cache) read in full, plus §3 items
  2/8 (his weaknesses: no mipmaps, triple-pass uncompressed conversion)
  and §4 item 2, which bear directly on this lane.
- **Tree discrepancy:** the lane brief pointed at
  `m45-build-tree/` as "the build tree". That tree is a stale snapshot:
  its `phase2/gl-layer/src/gl_texture.c` is 1,325 lines and contains
  none of the symbols the brief names (no ETC1, no PACK16, no
  FAILEDCOPY). The tree M5B30 was actually built from is the live one:
  - `phase2/gl-layer/src/gl_texture.c` (2,137 lines) — the jkaGL
    texture manager: `texBuild`, `texBuildPending`, `texMaybePack16`,
    `uploadStagedLevel` / `uploadEncodedLevel` / `uploadLevelAuto`,
    FAILEDCOPY (M5B25), TEXSUM/TEXSUBCHK witnesses.
  - `phase2/gl-layer/src/etc1_codec.c/.h` — the ETC1/ETC1A4 encoder.
  - `phase2/m4/code/qcommon/z_memman_pc.cpp` — IMAGESLOT
    (`JKImageSlot_Alloc`, 8 MiB single-holder decode slot,
    `[1 MiB, 5 MiB)` claim band), which is an engine-side decode
    buffer, **not** part of the GL texture cache — see §2.6.
  - `phase2/m4/rd-vanilla/tr_image.cpp` — the renderer-side image
    cache above jkaGL (`R_FindImageFile` / `R_CreateImage` /
    `Upload32`, filename hash table).
  All JK claims below are from the live tree. If another lane is
  working from `m45-build-tree/`, its line numbers will not match
  M5B30's behaviour.

## 1. What zero3ds does (dossier §2.3, restated precisely)

1. **Swizzle-faithful GS-memory model:** a 4 MiB CPU-side model of GS
   local memory with the real page/block/column swizzle tables, a
   written-words bitmap, and **per-page generation counters** under a
   global epoch. Rendering is not modelled in it — it holds only what
   transfers wrote.
2. **Texture cache keyed on full GS texture state:** TBP/TBW/PSM/size,
   CLUT base/format, TEXA, clamp/region.
3. **Cheap-first validation:** epoch compare → per-page generation
   sums → raw page hashes; only a real change reconverts.
4. **Conversion rule:** unswizzle from the model, per-pixel CLUT
   expansion (CSM1 honoured) into **RGBA5551 when texel alpha is
   two-level, else RGBA8**, then re-tile to PICA Morton order.
5. **Budget + protected LRU:** 8 MiB budget; eviction may not touch
   textures used in the current or previous drawn frame; past
   budget +1/8 the draw is refused and rendered untextured rather
   than blowing the budget; replaced textures retire two frames
   after last use.
6. **Upload skipping:** repeated host→local uploads are compared
   (sparse sample) against last tick's sequence and skipped if
   identical; deferred writes materialise lazily before any
   overlapping read.

## 2. JK's texture architecture, as it actually stands

JK is **not** a GS-stream port. There is no emulated GS memory, no
DMA texture uploads, no TBP/CLUT state. OpenJK's renderer decodes
each image file itself (TGA/JPG/PNG via `tr_image*.cpp`), picmips and
box-filters it in `Upload32`, and hands finished RGBA pixels to
jkaGL through `glTexImage2D` / `glTexSubImage2D`. jkaGL
(`gl_texture.c`) then:

- Keys textures by **GL name only** in a fixed 4,096-slot
  open-addressing table (`JkaTex`, `texFind`, exact name compare).
  All sampler state (wrap, filters) is stored per-object in the
  `JkaTex` struct and re-asserted at bind (`jkaTexReassert`). The
  renderer above it has its own filename-keyed cache
  (`R_FindImageFile_NoLoad`), so a given file is decoded and uploaded
  once per registration by construction.
- **Defers the build** (M5 rung 3): level 0 is retained in `cpuCopy`
  until the first disambiguating event (level>0 upload, MIN_FILTER,
  bind, TexSub) reveals mipmapped vs NoMip intent, then builds
  exactly once (`texBuildPending`).
- **Format policy at build:** mipmapped RGBA8 → ETC1 (opaque) or
  ETC1A4 (any texel alpha ≠ 255), with a level-0 RMSE > 10 escape
  back to an uncompressed RGBA8 chain; NoMip single-level → PACK16
  (M5B22): opaque → RGB565, alpha-bearing only if ≥ 512×512 →
  RGBA4; everything else RGBA8. Morton swizzle happens in
  `uploadStagedLevel` / the ETC encoder; uploads go through
  `C3D_TexLoadImage`, never CPU writes to texture memory.
- **Sampler policy:** since M5B4, `maxLevel` is pinned to 0 at build
  and re-pinned at every bind — chains are allocated and uploaded in
  full but never sampled past level 0.
- **Memory policy:** there is **no budget and no eviction**. A
  texture lives until `jkaGLDeleteTextures` or `jkaTexReset`. The
  mitigations that exist are demand-shrinkers, not a cache policy:
  ETC1 chains (1/8–1/4 the RGBA8 bytes), PACK16 (half bytes for the
  NoMip class), the M5B4 CPU-copy release (frees `cpuCopy` after
  build for mip/ETC textures), and M5B25 FAILEDCOPY (frees `cpuCopy`
  when `C3D_TexInit*` fails, so a dead texture stops holding main
  heap). A failed `C3D_TexInit*` is terminal: `hasImage` stays 0 and
  the texture draws as nothing/white for the rest of the run.
- Retire machinery already exists and matches zero3ds' two-frame
  rule in shape: replaced `C3D_Tex` objects and VRAM staging buffers
  are destroyed by `jkaTexFrameTick` at `JKA_RETIRE_AGE` = 2 frames.
- Witnesses already exist: TEXSUM (FNV-1a over converted/staged
  bytes, first 64 large textures), `lvlFnv[]`/`lvlBytes[]` upload
  records per texture, TEXSUBCHK destination readbacks for the
  cinematic texture.

### 2.6 IMAGESLOT is not a texture cache

IMAGESLOT (`z_memman_pc.cpp`) is a single-holder 8 MiB linear-heap
slot that serves engine decode requests in the [1 MiB, 5 MiB) band
(162 serves / 162 releases in the M5B30 log, sizes 1 MiB ×101,
2 MiB ×19, 4 MiB ×41, ~1.4 MB ×1). It decides *where a decode buffer
lives*, not whether a texture is re-decoded or re-uploaded. None of
the zero3ds techniques map onto it, and nothing in this lane
recommends touching it.

## 3. M5B30 evidence (hardware log, counted, not sampled)

| Quantity | Value |
|---|---|
| Textures successfully created (`fmt=` build lines) | 335 distinct GL names |
| Created-format split | ETC1 159, ETC1A4 43, RGBA8 76, RGB565 51, RGBA4 6 |
| `C3D_TexInit*` failure events | 605 (140 plain `C3D_TexInit`, 465 `C3D_TexInitMipmap` lines — the latter double-counts: 232 distinct textures fail ETC1 init, fall back, and fail the RGBA8 retry too) |
| Distinct GL names that failed at least once | **373 — more than succeeded** |
| First failure | tex 2106, 512×512, at log line 636 — i.e. failure starts early in the menu/creation load, not at map load; 279 of the 335 successes were created *after* it |
| FAILEDCOPY final line | `freed=353 bytes=43350528` — 353 failed textures' CPU copies (≈41.3 MiB of main heap) freed by the M5B25 rule (the Azahar gate record for M5B30 shows the same class at 385 copies / 50,780,672 B; the count is run-variant) |
| PACK16 final line | `rgb565=75 rgba4=6 saved=11609472 bytes` |
| Logged upload events | 913, totalling 18,168,576 B (≈17.3 MiB); 780 of them are level>0 uploads (3,067,392 B), 133 are level 0 (15,101,184 B) |
| Caller mip levels beyond the allocated chain | 687 dropped (`BEYOND allocated chain`) + 1,711 ignored (`no existing mip chain`) — wasted caller-side work the GL layer already discards cheaply |
| Duplicate content uploads at TexImage level | **None observed.** All 64 TEXSUM-gated level-0 conversions have distinct `conv=` hashes; no GL name is converted twice |
| Duplicate uploads at TexSub level | **Yes, small and exact:** cinematic tex 1 (512×256) — TEXSUBCHK subs 1–4 all report the identical staged hash `4c35a590` (sub 5 changes it). Only 7 TexSub calls were applied in the whole run (`texSubApplied=7`; 461 more were held by the M4-4 freeze arm), so the observed waste is 3 redundant full-level re-uploads ≈ 1.5 MiB |
| Generated-vs-caller chain double upload | Structural, by design: `texBuild` generates and uploads a full downsampled chain, then rd-vanilla's `Upload32` uploads its own authored chain over it (the code comment in `jkaGLTexImage2D` says exactly this). The only literal repeats in the log are tex 2739 and 2755, whose caller levels 1–5 each appear twice |
| Stale-state / wrong-content collisions | **None observed.** All 7 TEXSUBCHK destination readbacks are `MATCH`; no TEXLIVE/DIFF-class line fires |
| Two-level-alpha population | **Not directly measurable from this log.** The superset is visible — 43 ETC1A4 textures (any texel alpha ≠ 255 on the mipmapped path) plus the alpha-bearing NoMip class of which only 6 large ones took RGBA4 — but no line distinguishes two-level alpha (all 0/255) from gradient alpha. Anyone quoting a two-level count for JK is guessing until a census instrument exists |

**The failure mode M5B30 actually exhibits is allocation exhaustion
with no recovery:** the linear heap fills, `C3D_TexInit*` starts
refusing at tex 2106, and from then on a majority of attempted
textures (373 distinct failures vs 335 successes) are dead for the
run. Every zero3ds technique below is graded against that fact
first.

## 4. Technique-by-technique mapping

### 4.1 Swizzle-faithful GS-memory model + per-page generation counters

- **(a) Addresses an M5B30 failure? No — and the premise doesn't
  exist in JK.** There is no GS memory to model: no game code writes
  textures into a 4 MiB address space by DMA, so there are no pages
  whose contents can change under a cached texture, and no swizzle
  tables to be faithful to. JK's Morton swizzle is a pure function
  applied once at upload (`swizzleLevel`, ETC encoder). The bug
  class the model defends against in zero3ds (stale cache entry
  after a page rewrite) has no JK analogue — §3 shows zero stale or
  wrong-content events in M5B30.
- **(b) Concrete adoption would mean:** building an artefact JK has
  no producer for. The honest JK analogue of a generation counter
  already exists in weaker form: `lvlFnv[]`/`lvlBytes[]` per-texture
  upload records and the TEXSUM FNV gate.
- **(c) Verdict: DO NOT ADOPT — inapplicable, not deferred.** Saying
  "later" would imply it becomes applicable; it doesn't, unless JK's
  renderer is replaced by a GS-stream interpreter, which is not on
  any roadmap. This is the dossier's §2.3 discipline answering a
  question JK's architecture never asks.

### 4.2 Cache keyed on full texture state, cheap-first validation

- **(a) Addresses an M5B30 failure? No evidence.** JK's key is the
  GL name, and that is *correct* for its architecture: in OpenGL
  semantics the name **is** the identity, and all state lives on the
  object (`JkaTex` fields, re-asserted at bind). zero3ds needs a
  state key because in GS-land the same address range is different
  textures at different times; JK names are never re-pointed at
  different source data except by re-registration through
  `jkaGLTexImage2D`, which rebuilds. §3: no collisions, no duplicate
  conversions, all destination witnesses MATCH.
- **(b) Concrete adoption would mean:** adding a content/state
  fingerprint to `JkaTex` (dims, formats, wrap/filter, a
  sparse-sample hash of `cpuCopy`) compared in `jkaGLTexImage2D`
  level 0 to short-circuit an identical re-registration. ~40–60
  lines in `gl_texture.c`, one struct widening. But §3 shows the
  event it would short-circuit **never happens in M5B30** (each name
  converts exactly once; renderer-side, `R_FindImageFile_NoLoad`
  already prevents re-decode).
- **(c) Verdict: LEAVE FOR LATER, as instrumentation only if a
  future log ever shows a re-registration.** Adopting a validation
  layer for an unobserved event in M5B31 spends the build's risk
  budget on a witness with nothing to witness. If a later build
  wants it, cheap-first ordering (dims/format compare → sparse
  sample → full FNV) is the right shape and `texFnv1a` is already
  in the file.

### 4.3 RGBA5551 for two-level-alpha textures

- **(a) Addresses an M5B30 failure? Partially, and on the failing
  class.** The plain `C3D_TexInit` failures (140 events) are the
  NoMip single-level class — the same class PACK16 already shrinks.
  PACK16's current rule leaves a hole: an alpha-bearing NoMip
  texture **below** 512×512 stays RGBA8 at 4 B/px
  (`JKA_PACK16_RGBA4_MINPIX`), and a large one takes RGBA4, whose
  4-bit alpha quantises what is often a 1-bit alpha test. A
  two-level-alpha texture is the exact case RGBA5551 exists for:
  2 B/px, alpha reproduced **exactly** (0 or 255), colour at
  5/5/5 — strictly better than RGBA4 for that population and half
  the bytes of the RGBA8 it currently gets. The PICA supports it
  natively: `GPU_RGBA5551` (libctru `3ds/gpu/enums.h`). What the log
  cannot tell us (§3) is how many NoMip alpha textures are
  two-level — the win is real but unquantified until measured.
  Note where 5551 does **not** help: the mipmapped path, where
  alpha-bearing textures already go ETC1A4 at a fraction of
  5551's 2 B/px. Replacing ETC1A4 with 5551 would *increase* demand.
- **(b) Concrete adoption:** confined to `texMaybePack16` +
  `pack16` in `gl_texture.c`, plus the format plumbing that already
  exists for the RGBA4 branch: a `gpuFmtRgba5551` flag on `JkaTex`
  alongside `gpuFmtRgba4`, a two-level scan next to `allOpaque`
  (the scan infrastructure is already there — `allOpaque` walks
  every texel's alpha byte), a 5551 arm in `pack16`, the
  `C3D_TexInit` format select in `texBuild`, the `jkaTexReassert`
  format write, and the PACK16-style TexSub repack arm in
  `jkaGLTexSubImage2D`. Estimate: ~60–90 lines, all in the one
  file, all on the NoMip build path; mipmapped/ETC paths untouched.
  The two-level test must run on the converted `[A,B,G,R]` copy
  (alpha = byte 0), exactly as `allOpaque` and the ETC alpha scan
  already do.
- **(c) Verdict: ADOPT IN M5B31, with the census line attached.**
  It extends an existing, hardware-proven mechanism (PACK16) along
  its own axis, targets the class that is actually failing, and is
  quality-positive (exact alpha vs RGBA4's quantisation). Ship it
  with a PACK16-style aggregate log line counting 5551 conversions
  and bytes saved, so M5B31's own log finally measures the
  two-level population instead of this lane having to call it
  unquantified. Suggested rule order in `texMaybePack16`: opaque →
  RGB565 (unchanged); else two-level alpha → RGBA5551 at **any**
  size (drop the 512×512 floor for this arm — the floor existed to
  ration RGBA4's quality loss, which 5551 doesn't have for this
  population); else gradient alpha → current rule (RGBA4 if
  ≥ 512×512, else RGBA8).

### 4.4 Budget + frame-protected LRU eviction (+ refuse-untextured past budget)

- **(a) Addresses an M5B30 failure? Yes — this is the only zero3ds
  technique that addresses the headline failure.** 373 distinct
  textures died of allocation refusal because JK's texture store
  only grows. zero3ds' answer has three separable parts:
  (i) a hard budget known in advance, (ii) LRU eviction that may
  not touch the current or previous frame's textures, (iii) past
  budget +1/8, refuse the draw untextured instead of failing the
  allocation. JK already behaves like (iii) by accident — a failed
  texture draws as nothing — but with the worst possible selection
  policy: first-come-first-served, so early menu art evicts nothing
  and late world textures all die, permanently.
- **(b) Concrete adoption is NOT a `gl_texture.c`-only change.**
  Eviction is easy (JK already has every piece: per-texture byte
  accounting via `gpuSize0`/`etcChainBytes`/`lvlBytes[]`, a frame
  counter in `jkaFrameCounter`, the 2-frame retire list, and
  `jkaGLDeleteTextures` as the teardown shape). **Re-upload is the
  problem:** an evicted texture that is drawn again must be rebuilt,
  but JK deliberately freed its `cpuCopy` at build for exactly the
  large class (M5B4 release: 204 copies / 52,144,896 B in this log),
  and the renderer's `image_t` does not retain the decoded pixels
  after `Upload32` either. True eviction therefore needs a reload
  path that crosses into `tr_image.cpp` (retain or re-decode from
  the file cache) — a renderer + GL-layer design, with the
  cpuCopy-release policy renegotiated. Realistic size: a lane of
  its own, several hundred lines across two subsystems, plus a
  gate cycle to prove the reload path.
- **(c) Verdict: SPLIT.**
  - **Adopt in M5B31 (cheap half): budget accounting only.** Sum
    live texture bytes in `texBuild`/`jkaGLDeleteTextures`
    (the fields already exist), log the running total at each
    FAILEDCOPY-style cadence and a final census line, and record
    each texture's last-bind frame (`jkaFrameCounter` stamp in
    `jkaGLBindTexture`/`jkaTexReassert` — a few lines). Zero
    behaviour change; it converts M5B32's eviction design from
    guesswork into arithmetic and gives the M5B31 log the one
    number this lane needed and didn't have: live GPU-side texture
    bytes at the moment refusals start.
  - **Leave eviction itself for the next build, as its own lane.**
    Reason: it is the highest-value item in this report and
    precisely therefore must not be folded into M5B31 as a side
    change — its failure mode (evict → reload miss → missing world
    textures) is worse than the disease it treats if the reload
    path is wrong, and it cannot be designed honestly until the
    accounting above says how much actually needs evicting.

### 4.5 Upload skipping for repeated identical uploads

- **(a) Addresses an M5B30 failure? Two different answers for its
  two JK analogues.**
  - *TexSub analogue:* yes, exactly, but tiny. TexSub is JK's only
    repeated-upload-of-changing-data path, and it re-uploads the
    **full level 0** on every call (`jkaGLTexSubImage2D` merges the
    rect into `cpuCopy`, then `uploadLevelAuto` re-uploads all
    512×256 texels). §3: subs 1–4 of tex 1 carried identical staged
    content — 3 of 7 applied subs in the run were pure waste. The
    population is small (cinematic/menu video texture), so the win
    is ~1.5 MiB of upload traffic in this log, not a load-time fix.
  - *TexImage analogue:* no duplicates exist to skip (§3). The
    adjacent real waste — `texBuild`'s generated chain being
    overwritten by the caller's authored chain — is not a
    zero3ds-style identical-upload problem (the bytes differ; the
    renderer's chain is the intended one) and is entangled with the
    M5B4 maxLevel=0 policy and the M5B3 ETC demand arithmetic.
    Flagged here for the orchestrator as a JK-internal observation,
    **not** folded into this lane's recommendations.
- **(b) Concrete adoption (TexSub only):** in
  `jkaGLTexSubImage2D`, after the merge, the staged hash is already
  computed inside `uploadStagedLevel` into `lvlFnv[0]`. Compare the
  newly staged FNV + byte count against the pre-upload record and
  skip the `C3D_TexLoadImage` call on equality — or, cheaper and
  simpler, FNV the merged `cpuCopy` before staging and compare
  against a stored copy hash, skipping stage+upload entirely.
  ~20–30 lines in `gl_texture.c`, one skip counter + log line in
  the house style. Full-buffer FNV (not zero3ds' sparse sample) is
  affordable here precisely because the population is one texture
  at video cadence, and exactness removes a whole class of
  "skipped a real change" doubt.
- **(c) Verdict: ADOPT IN M5B31 (TexSub arm only).** Small, exact,
  confined to the one dynamic-texture path, and it establishes the
  validation pattern (hash → compare → skip) inside JK's own
  witness idiom, ready to reuse if §4.2's event ever appears. Do
  not extend it to TexImage in this build — there is nothing for
  it to skip.

### 4.6 What JK already has that zero3ds lacks (honesty in the other direction)

The dossier's §3 convicts zero3ds of **no mipmaps and no
compression, triple-pass conversion**. JK is already ahead on both
axes the dossier cares about: real mip chains (allocated and
uploaded, even if currently sampled at level 0 only under the M5B4
pin) and ETC1/ETC1A4 storage at 1/8–1/4 bytes with an RMSE quality
escape. Nothing in the zero3ds texture section should be adopted in
a way that trades those away — in particular §4.3's 5551 rule is
scoped to the NoMip class *because* the mipmapped class already has
the better tool. Likewise JK's deferred build (build once, intent
known) is a discipline zero3ds doesn't need and JK already paid
for; none of the adoptions above disturb it.

## 5. Summary for the M5B31 build brief

| zero3ds technique | M5B30 failure it addresses | M5B31? |
|---|---|---|
| GS-memory model + per-page generations | None — no GS memory exists in JK | **No — inapplicable** |
| Full-state cache key + cheap-first validation | None observed (no collisions, no re-uploads at TexImage) | **Later, instrumentation only, if a log ever shows the event** |
| RGBA5551 for two-level alpha | Partially — the failing NoMip class; exact-alpha replacement for RGBA4 / half-bytes vs RGBA8 | **YES — extend `texMaybePack16`, ~60–90 lines, one file, with census line** |
| Budget + protected LRU eviction | **Yes — the headline failure** (373 distinct TexInit refusals, no recovery) | **Accounting + last-bind stamps YES; eviction itself NO — own lane next build (needs renderer reload path)** |
| Upload skipping (identical uploads) | TexSub: yes, small (3/7 applied subs redundant). TexImage: none exist | **YES for TexSub only (~20–30 lines, exact FNV compare)** |
| IMAGESLOT | Not a texture cache; no mapping | No action |

**Knowledge-spend note for the brief:** the two M5B31 adoptions
(5551 arm, TexSub skip) are demand-side and correctness-neutral;
neither touches the ETC path, the deferred build, the M5B4
maxLevel pin, or the cpuCopy-release policy. The eviction design —
the one technique that would change M5B30's outcome materially —
is explicitly **named and deferred with its reason** (reload path
crosses into `tr_image.cpp`; needs the budget accounting M5B31
adds before it can be sized), not silently dropped.
