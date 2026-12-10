# JEDI KNIGHT — M5B31 LANE 7: LOAD-TIME TEXTURE COST

**Lane:** 7 of 10, M5B31 crew. **Scope:** price the texture share of the
hardware map load from the M5B30 logs; assess three cost options for
scope. **No build code was edited.** Evidence extracts are in
`phase2/scratch/lane7-*.txt` (this lane's working files).

**Sources:** `~/workspace/user/files/m5b30.log` (engine log, 7,507
lines) and `~/workspace/user/files/m5b30-witness.log` (W31 sampler,
5,298 lines); code in the live tree `phase2/gl-layer/src/gl_texture.c`
+ `etc1_codec.{c,h}`, `phase2/m4/rd-common/tr_image_{png,jpg,tga}.cpp`,
`phase2/m4/rd-vanilla/tr_image.cpp`, `phase2/m4/code/qcommon/files.cpp`.
(Note: the `m45-build-tree/` copy of `gl_texture.c` is a stale
1,325-line snapshot with no ETC1 path; the shipped M5B30 layer is the
2,137-line `phase2/gl-layer/` one, per `build-m5-30.sh`. All code
claims below are from the live tree.)

---

## 1. The load being priced

The witness brackets the map load exactly:

- `W31LOAD begin fn=worldload … engframes=499` (witness line 988)
- `W31LOAD end fn=worldload ok=1 … dur=584838` (line 5161)

**M5B30 worldload = 584.8 s** (witness `t=` span 583.6 s agrees).
That is the menu-initiated yavin1 load only: boot → menu had already
consumed 158.4 s of engine elapsed time before it (`M4 frames=499
elapsed=158373 ms`, engine line 3356), including two UI loads the
engine itself times at 25,136 ms and 23,585 ms. M5B29's comparable
bracket was 558 s (`hardware-verdict-m5b29.md` §1) — M5B30 is ~27 s
slower, run variance / changed work, not a regression this lane can
convict. Everything below prices the 584.8 s worldload.

## 2. Method (read this before quoting any number)

The logs are not a profiler. Three independent clocks exist and were
cross-checked:

1. **Witness `dur=`** — the load bracket above. Authoritative total.
2. **Engine-log RTC stamps** — `ENG 2011-01-10 HH:MM:SS` lines printed
   by the engine's timestamped printf path, 856 of them, 1 s
   resolution. Inside the load they span 09:33:17 → 09:43:12 = 595 s
   (± ~10 s of stamp placement vs the witness's 584.8 s). **Method:**
   each inter-stamp interval's duration is attributed to the work
   whose log lines fall inside it. A texture's decode/encode time
   lands in the interval that ends with its completion lines, so
   intervals are classified by what *completes* in them. This gives
   honest buckets, not per-function times.
3. **Per-event receipts** — byte counts and counts of decodes, encodes,
   uploads, failures (below), plus one direct upload timing
   (`TEXFRAME … uploads=1 bytes=262144 ms=2.79`, in-game).

**What cannot be separated from these logs:** PNG/JPG/TGA decode vs
ETC1 encode vs renderer mip-generation *within* one texture's window.
All three are silent CPU work between the same two log lines
(`IMAGESLOT serve` → texture `fmt=` line). Where a decode/encode split
is offered (§3) it is labelled MODEL, with its anchors stated. Anyone
quoting a single "encode = X s" figure from this lane is misquoting it.

## 3. The breakdown (of 584.8 s)

Interval attribution over the 591 s of stamp-covered load (the ~6 s
delta vs 584.8 is stamp resolution):

| Bucket | Seconds | Share | What is in it |
|---|---:|---:|---|
| Texture-build-active intervals | **347** | 59% | Intervals in which ≥1 texture completes (ETC1 `fmt=` line, RGBA8 build, or PNG decode line). Decode + renderer mip-gen + ETC1 encode + upload for ~250 textures, inseparable per §2. |
| Slot-IO-only intervals | **97** | 16% | Intervals whose only lines are `*SLOT serve` receipts (FS reads into FSSLOT/IMAGESLOT/BIGSLOT). Raw SD read of ~50 MB is seconds at any plausible SD rate; most of this bucket is the silent decode/parse work that *trails* a serve and completes in a later interval — i.e. largely texture/model decode wearing an IO label. |
| Fail-only intervals | **60** | 10% | Intervals whose only texture events are `C3D_TexInit* failed` lines — time spent building textures that never got a GPU home (§4). A floor: failures interleaved inside texture-active intervals add more (e.g. one 16 s interval holds 36 failures + 1 serve). |
| Silent / print-only intervals | **48** | 8% | Dominated by two gaps: **36 s** with zero work lines between the renderer GL-info print (09:34:25) and the sound/UI-field lines (09:35:01) — unattributed, no texture lines bound it, do not charge it to textures; and **14 s** after the 11,802,401 B BIGSLOT serve of the session GLA (09:33:23) — GLA parse/skin setup is the candidate, again no texture lines. Music serves at the tail account for ~8 s of smaller gaps. |
| Other engine intervals | **39** | 7% | GLM model serves/parses (10 GLMHUNK serves), BSP parse (`...loaded 1877 faces, 58 meshes, 134 trisurfs` at 09:41:04), 693 `CG_S_REGISTERSOUND` calls during load, SNDSLOT's 24 MiB linear carve (09:41:10), autosave + config writes at the tail. |

**Headline:** texture-pipeline work — the 347 s texture-active bucket,
plus the fail-only 60 s, plus the decode-heavy share of the 97 s
slot-IO bucket — is **~440–500 s of the 585 s load (75–85%)**. The
named suspect from M5B29 is convicted, with the refinement that
"texture work" is a *pipeline* (decode → renderer mip-gen → GL-layer
encode → upload), and upload is the one stage that is provably cheap:

### Stage prices

- **Upload — ≤ ~5 s (measured-rate bound).** Bytes actually pushed in
  the load segment: 9,609,824 B of ETC chain bytes across 192 ETC
  textures, 2,399,648 B in 731 caller-level encoded uploads,
  4,069,248 B in 96 staged (RGBA) uploads, plus level-0s — ~20 MB
  total. The one direct timing in either log prices
  `C3D_TexLoadImage` at 262,144 B / 2.79 ms ≈ 94 MB/s (a linear-heap
  memcpy; `uploadEncodedLevel` in `gl_texture.c` confirms the
  synchronous-memcpy branch for linear textures). 20 MB at that rate
  is 0.2 s; at 10× worse it is still ≤ 5 s. **Upload is not the
  problem and no M5B31 work should be spent on it.** (The witness's
  517 `wp=UPLOAD` samples in the window do *not* contradict this:
  the waypoint is sticky — dwell on UPLOAD samples runs to 5,859 ms
  because the stamp persists between uploads while the engine is in
  encode/decode. Do not price upload from witness dwell.)
- **ETC1 encode — the largest single modelled stage.** The encoder
  (`etc1_codec.c`) is a search encoder: per 4×4 block it tries both
  flips × {differential 5-5-5, individual 4-4-4} × all 8 modifier
  tables with per-pixel best-modifier selection (span-guided order +
  early-outs, but no cluster fit). Per-texture windows scale with
  pixels, as encode+decode both would: the 83 stamp intervals in
  which exactly one ETC texture completes average **3.2 s each
  (267 s total)**; the recurring single-texture intervals for
  512×512 textures run **5–7 s**. Census of the load segment: 192
  ETC textures (29× 512×512, 45× 256×256, 39 ETC1A4 of the 192),
  each encoded **twice over** — see §5, option B.
- **Decode — real, second, not separable.** 53 PNG decodes are
  receipted (`M5PNG decode … TAG_TEMP_PNG`), totalling **82,509,824 B
  of decoded output**, headlined by a run of 1024×1024 yavin tree/sky
  PNGs at 4,194,304 B each (libpng, `tr_image_png.cpp`). FSSLOT's
  named serves in the segment count 31 PNG + 26 JPG (libjpeg,
  `tr_image_jpg.cpp`) + 16 TGA (`tr_image_tga.cpp`, RLE — cheap) —
  the JPG/TGA decodes print no per-file line, so their cost is inside
  the same texture windows. MODEL split of the ~347 s texture-active
  bucket, from the pixel-scaling of single-texture windows and the
  encoder's search cost vs libpng/libjpeg's per-pixel cost:
  **encode ≈ 55–70%, decode + renderer mip-gen ≈ 30–45%.** Treat as a
  planning range, not a measurement.
- **Renderer mip-gen — hidden inside both figures above.**
  rd-vanilla's `UploadImage` generates the full mip chain on CPU
  (`R_MipMap`) and uploads every level; the GL layer *also*
  generates its own chain in `texBuild`. Both downsample passes are
  paid per texture. This is part of the double-work in §5B.
- **Pure IO — small.** Named FSSLOT serves in the segment total
  50,385,250 B across 76 files, plus the 8,153,500 B BSP image and
  the 11.8 MB GLA. Even at a pessimistic 5 MB/s effective SD+pk3
  rate that is ~15 s; at realistic rates, ~5 s. (IMAGESLOT's
  281 MB of "serve bytes" is the same 1–4 MiB decode buffers being
  re-served 143 times — buffer traffic, not IO.) pk3 inflate CPU is
  unlogged and sits inside the slot-IO bucket; it cannot be large
  next to 347 s of texture-active time, but it is not zero.

### Phase shape (RTC clock, for orientation)

| Window | Duration | Character |
|---|---:|---|
| 09:33:17–09:33:44 | ~27 s | Load start, BSP claim, GLA serve + 14 s silent, first GLM models |
| 09:33:44–09:35:01 | ~77 s | Fail-heavy texture phase begins; includes the 36 s silent gap |
| 09:35:01–09:36:27 | ~86 s | Fail-heavy phase (character/precache textures, §4) |
| 09:36:27–09:41:04 | ~277 s | Successful ETC world textures, one at a time, 3–7 s each |
| 09:41:04–09:42:46 | ~102 s | BSP faces receipt, small RGBA8 set, remaining ETC + big PNG trees |
| 09:42:46–09:43:12 | ~26 s | Music serves, 7,158,538 B WSMUSIC workspace, autosave/config — MAP REACHED |

## 4. The failure tax (priced, because option B depends on it)

In the load segment (engine lines 1489–7268):

- **208** `C3D_TexInitMipmap ETC … failed — falling back to RGBA8`
- **209** `C3D_TexInitMipmap … failed` (the same textures, second
  attempt — the pair is one dead texture, not two)
- **117** plain `C3D_TexInit … failed` (single-level textures)

≈ **326 distinct textures decoded, mip-generated and converted, then
refused a GPU home** — the linear-heap/VRAM ceiling that has bounded
this port since M5B22 (M5B29's full run counted 388 ids / 246 plain
mipmap failures). Their caller mip levels then hit **1,539**
`no existing mip chain; ignored` early-outs (cheap) and the segment
also logs **649** `BEYOND allocated chain` / `upload dropped` pairs
on *successful* textures. Direct price: the 60 s fail-only bucket;
all-in price including failures interleaved in mixed intervals:
**~60–100 s of the load is spent building textures that are thrown
away**, and `FAILEDCOPY` receipts (10 in segment) show their CPU
copies being freed after the fact (23.5 MB cumulative by texture
2246). This is a *demand* problem (too many/large textures for the
linear budget), not a wasted-encode problem — see §5B.

## 5. Options

### A. SD-side converted-texture cache — **LATER**

*Shape:* first load converts as today and writes the final GPU-ready
bytes (ETC1/ETC1A4 chains, PACK16/RGBA bytes) to
`sdmc:/jka/base/cache/…`; later loads read converted bytes and go
straight to TexInit + upload.

- **Saving if it works:** it removes decode + mip-gen + encode —
  ~440–500 s of the 585 s — leaving IO + TexInit + upload. A cached
  yavin1 load is plausibly **60–120 s**. This is the only option on
  the table that changes the load's order of magnitude.
- **SD space:** the yavin1 worldload set is ~9.6 MB of ETC chains +
  ~4–6 MB of uncompressed-texture bytes ≈ **15 MB per map**;
  menu/creation art adds a similar class of amount once. Shared
  textures (models/, gfx/) repeat across maps, so a content-keyed
  cache does not multiply per map: a full-game working set is
  plausibly **50–150 MB** (estimate from this load's census, not a
  full-assets census). Against a 1.2 GB `base/` and any realistic SD
  card, space is not the constraint. First-load write cost of ~15 MB
  is seconds.
- **Data model / save safety — allowed.** Writes already land under
  `sdmc:/jka/base/` (`fs_basepath = fs_homepath = sdmc:/jka`); the
  cache is derived from the user's own assets, sits beside them, and
  is fully regenerable — the opposite of a save. The known platform
  asterisks from `save-config-audit.md` (no fsync anywhere;
  remove→rename window in `FS_MoveUserGenFile`) are *acceptable for a
  cache* in a way they are not for saves: a torn cache file is
  detected and reconverted, never data loss. Required hygiene:
  write to a temp name, rename over (the FSMOVE fallback path proved
  exactly this pattern on hardware in this very log), and validate on
  read — length + the FNV the layer already computes per level
  (`lvlFnv`/`TEXSUM` machinery exists) + a header key (below).
  A corrupt-cache *must* degrade to reconversion, never to a bad
  texture.
- **Keying (the real cost):** a cache entry is only valid for the
  exact conversion that produced it. The key must bind: source
  identity (pk3-entry CRC + size from the zip directory, or
  loose-file size + mtime), `r_picmip` (currently 1 — it changes the
  authored chain), the ETC policy arm (ETCAB arm A), the RMSE escape
  threshold (10.0), PACK16 on/off, `JKA_GL_FLIP_UPLOAD_ROWS=1`, and a
  build/policy version stamp. Miss any one and the cache serves
  silently wrong textures — in a programme whose current headline is
  that its textures are wrong.
- **Why not M5B31:** (1) **It would freeze today's conversions.**
  M5B31's headline is making textures *render correctly*; a cache
  built now bakes the current, not-yet-convicted byte stream into
  the fast path and confounds the very verdict the build exists to
  get — every future texture fix would also need a cache-version
  bump to be visible. (2) The capture point is genuinely awkward:
  the final uploaded chain is the GL layer's generated chain
  *overwritten level-by-level by the renderer's authored chain*
  (§5B), so "the converted texture" only exists assembled across two
  call sites in `gl_texture.c`; keying needs a source identity the
  GL layer never sees (it gets pixels, not filenames — identity
  would have to be a level-0 content hash threaded from
  `R_CreateImage`, or an ri-level cache in the renderer instead of
  the GL layer). That is a design + implementation project of its
  own, not a rider on a rendering build. **Verdict: LATER — first
  build after texture rendering is convicted clean on hardware,
  with the policy-version key designed in from day one.**

### B. Skipping encode for textures that will fail anyway — **REJECT as stated; the real version is LATER**

- **As stated, there is nothing to save: the encode already happens
  after the failure point.** In `texBuild` (`gl_texture.c`), the ETC
  path calls `C3D_TexInitMipmap(ETC)` *first*; only on success does
  it allocate staging and call `encodeLevelFlipped`. A texture whose
  TexInit fails pays **zero** encode — it falls through, fails the
  RGBA8 init too, and dies having spent only decode + renderer
  mip-gen + `convertPixels`. The failure tax in §4 is real
  (~60–100 s) but it is decode/demand, not encode, and it cannot be
  skipped by prediction: TexInit failure *is* an allocation result,
  only known by attempting it, and a name-based negative cache
  finds no repeats to exploit (failing GL ids in the segment are
  all distinct textures; the layer never sees source names to key
  on). The one true encode-waste of this shape is negligible:
  3 `ETC1ESCAPE` (level-0 encoded, RMSE > 10.0, discarded for an
  RGBA8 build) + 1 level-0 encode failure in the whole segment.
- **The real encode waste is the double encode, and it is large.**
  `texBuild` generates and encodes a full mip chain; rd-vanilla then
  uploads its own authored chain, and every caller level goes
  through `uploadLevelAuto`, which **encodes it again** and
  overwrites the generated level (731 caller-level encoded uploads
  in the segment, against ~900 generated-chain level encodes for
  192 textures). Levels ≥ 1 of the generated chain are therefore
  encoded-then-discarded for essentially every mipmapped texture —
  roughly **half of all encode work**, i.e. on the §3 model
  **~100–170 s**. The fix shape is small (defer generated levels ≥ 1
  until it is known no caller chain is coming, or skip them when
  the build was fired by a level->0 arrival — which is the normal
  case, since `texBuildPending` fires from the level->0
  `TexImage2D` itself), but it edits `texBuild`'s chain logic in
  the same build whose headline is texture *rendering*: any
  M5B31 visual verdict would be unattributable between the
  rendering change and this one, and a bug here produces exactly
  the missing-mip corruption class the build is trying to close.
  **Verdict: LATER — first candidate for the load-focused build
  after M5B31; it is also the natural rehearsal for option A's
  capture point.**

### C. Parallel decode (or encode) on core 2 — **LATER**

- **The core exists and is nearly idle during load.** Core 1 is
  proven REFUSED (M5B30 COREPROBE: core=1 `0xe0a01839` REFUSED,
  core=2 GRANTED — same result as every run since M5B7). Core 2
  already hosts two tenants: the Witness sampler (tiny) and the
  Ghoul2 skin worker (stack 262,144 B). The in-game census prices
  the skin worker's *entire run to MAP REACHED* at 527 ms of worker
  ticks — during the load it is effectively idle capacity.
- **Encode is the parallelisable half, decode is not (yet).** The
  ETC1 encoder is a pure function over a level buffer
  (`jkaEtc1EncodeLevelTiled(src → out, sse)`) with no shared state —
  job-queue material. But `C3D_TexLoadImage` and all citro3d state
  must stay on the client thread, so the win is a pipeline
  (core 2 encodes level *n+1* while core 0 uploads *n*), not a
  speedup of any single texture; realistic recovery is the overlap
  fraction of the encode bucket, perhaps **50–120 s**, at the price
  of a job system, per-job staging buffers in a linear heap that is
  already the load's binding constraint (§4), and a new race class
  in the texture path. Decode is worse: `R_LoadImage` runs inside
  the renderer's single-threaded registration flow, the FS layer
  beneath it (shared handles, IMAGESLOT/FSSLOT single-owner
  containers, zone allocations) is not thread-safe, and making it
  so is a programme, not a lane.
- **Verdict: LATER** — after B (B shrinks the encode work itself;
  parallelising first would spend the effort on work half of which
  shouldn't exist). If a load build comes, order is: B (delete
  work) → A (delete the rest, permanently) → C only if a
  first-load time still matters after A.

### Summary table

| Option | Saving (modelled) | Scope |
|---|---:|---|
| A. Converted-texture SD cache | ~440–500 s on repeat loads | **LATER** — after rendering is convicted; keying + capture-point design required; data model allows it |
| B. Skip encode for failing textures | ~0 s (encode already post-init) | **REJECT** as stated |
| B′. Kill the double encode (generated chain levels ≥ 1) | ~100–170 s every load | **LATER** — first item of the next load build; confounds M5B31's verdict if shipped in it |
| C. Parallel decode/encode on core 2 | ~50–120 s (encode pipeline only) | **LATER** — after B′; decode side blocked on FS thread-safety |

**For M5B31 itself, this lane asks for exactly one thing:** no
regression guard beyond awareness — nothing in the rendering
headline should add a *third* encode of any level, add per-texture
SD writes, or move upload off the memcpy path. The load's texture
bill is now priced; the fix sequence is B′ → A, in a load build,
after the rendering verdict lands.

## 6. Evidence index

- Witness bracket: `m5b30-witness.log` lines 988 / 5161
  (`W31LOAD begin/end fn=worldload dur=584838`).
- Engine anchors: `m5b30.log` line 1489 (`M5 LOAD STARTED`), 3355–3356
  (UI load 23,585 ms; frames=499 elapsed=158,373 ms), 7268
  (`M5 MAP REACHED`), 5991 (BSP faces receipt), 6363 (SNDSLOT carve).
- Counts in §3–§4 were computed over engine lines 1489–7268 (the
  worldload segment) by the scripts whose output is saved at
  `phase2/scratch/lane7-extract.txt`, `lane7-extract2.txt`,
  `lane7-timebuckets.txt`, `lane7-seg.txt`, `lane7-landmarks.txt`,
  `lane7-landmarks2.txt`, `lane7-final.txt`.
- Code: `phase2/gl-layer/src/gl_texture.c` (`texBuild` ETC path:
  init-before-encode; `uploadLevelAuto`: caller levels re-encode;
  `uploadEncodedLevel`: linear memcpy upload + witness stamp),
  `phase2/gl-layer/src/etc1_codec.h` (encoder design),
  `phase2/m4/rd-common/tr_image_png.cpp` / `tr_image_jpg.cpp` /
  `tr_image_tga.cpp` (libpng / libjpeg / TGA loaders),
  `phase2/save-config-audit.md` (write model, fsync/rename asterisks).
