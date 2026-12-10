# M5B31 — implementation record (Ghost's build, crew lane 9)

**Base:** the M5B30 tree (the LIVE tree rooted at `phase2/` —
`gl-layer/`, `m4/` — that `build-m5-30.sh` compiles; the
`m45-build-tree/` Dec 4 snapshot was not touched, per three
lanes' tree warning), plus exactly the items scoped in
`hardware-verdict-m5b30.md` §7 as priced by the M5B31 crew's
eight lane reports (`m5b31-lane1..8`). Brief vocabulary note:
the brief says "VRAM"; the lanes proved current-policy
textures allocate from the 48 MiB LINEAR heap (dedicated VRAM
holds only render targets). All targets were implemented
against the linear heap — the memory the layer actually
spends.

**Version:** 36.0.0 (build number in the major field).
Build script `phase2/build-m5-31.sh` (TAG=M5B31, VER=36864).
SD unchanged.

## Item 1 — DEFERRED CARVES (the window-opener)

`m4/code/qcommon/z_memman_pc.cpp`. Boot carves in B30 took
32,505,856 B of linear before the menu (MAPGLA 11,534,336 +
IMAGESLOT 8,388,608 + MUSIC 12,582,912), leaving 11,363,328 B,
which menu/creation textures took to LINEAR free=768 before
the load burst. B31 removes two of the three from the eager
set (IMAGESLOT stays eager — lane 1: it serves 19 times
before the boundary, so deferral buys nothing):

- **(a) MUSIC arena — deferred to first serve, FULL 12 MiB
  kept.** `Com_InitZoneMemory` no longer calls
  `JKArena_Init(&jkArenaMusic)`. The music branch of
  `JKArena_Init` is now deferred + retrying in the SNDSLOT
  shape: a failed `linearAlloc` clears `bTried`, counts the
  attempt (`jkMusicCarveAttempts`), prints the deferred line
  on attempt 1 and every 16th, and the next music claim
  retries. The M5B14 process-heap fallback is REMOVED (lane 6
  ruled a 12 MiB process carve out by measurement — the
  M5B13 death band — and a deferred carve that mallocs the
  process heap at first claim is not deferred). NO size
  change: lane 6 priced every shrink as unsafe (the first
  byte of shrink breaks the WSMUSIC cinematic borrow, whose
  B30 hole was 7,311,920 B against a 7,158,538 B request).
  **Landing receipt:** `JKArena_Alloc` inits before it
  serves, so the init-OK line — `M5B19 MUSIC arena init OK
  backing=12582912 (linear heap, free before=… after=…) -
  M5B31 deferred carve landed at first serve, attempt N` —
  necessarily precedes the run's first `MUSIC serve` line.
  A `M5B31 MUSIC size=… carveattempts=…` aggregate rides
  every zone dump beside SNDSLOT's.
- **(b) MAPGLA slot — deferred to first serve.**
  `JKMapGLASlot_Init` rewritten in the same shape (retry per
  claim, attempt counter on the census lines). Its
  process-heap fallback is likewise removed; claims the
  carve has not landed for ride the libc route, the
  pre-M5B12 proven path, with the slot's fallback lines
  naming them. Lane 1's census proof it was idle pre-load:
  `state=free held=0 serves=0` at B30's boundary dump.
- **The landing problem (lane 6's catch) — solved by
  reserve arithmetic, not ordering luck.** In B30's
  timeline, at music's first serve linear free was
  11,734,528 B < 12,582,912 B because SNDSLOT's carve had
  landed first. B31: `JKLinearReserveForMusic()` — while
  the music arena is uncarved, the SNDSLOT and MAPGLA
  carves may only land if `free >= own size + 12,582,912`,
  i.e. the music arena still fits after them; otherwise
  they defer with a `reserving` receipt and retry per
  claim. After any permitted carve, ≥ 12,582,912 B remains
  for music by construction, and music's first serve is a
  burst of file-by-file claims, each retrying the carve.
- **SNDSLOT size: unchanged at 24 MiB — deliberately.**
  The task allowed right-sizing; the census argues against
  it. B30's live peak (5,842,932 B) is an artefact of the
  carve landing at attempt 43 with 42 claims already on
  libc fallbacks; B30's zone table still showed the tag at
  20,244,282 B live in total, and B29's census floor for
  the size (16,638,522 live + the 3,578,112 fatal request =
  20,216,634 B) stands. B31's window lets the carve land
  far earlier, so MORE of the tag routes into the slot, not
  less. Shrinking toward B30's peak would risk the fatal
  cinematic claim missing the slot — the exact death the
  slot exists to prevent. The number is justified in the
  code note at `JKArena_Init`'s snd branch.
- **Combined window gain: +24,117,248 B** across the whole
  menu + failure-burst window (11,363,328 B post-carve free
  in B30 → ~35.5 MB before textures in B31, minus texture
  residency as it builds).

## Item 2 — T3: THE LADDER UNDER ETC FAILURE + format rungs

`gl-layer/src/gl_texture.c`, `texBuild`:

- **R1 — single-level allocation (lane 4).** Mipmapped
  builds (ETC and uncompressed) now allocate with
  `C3D_TexInit` instead of `C3D_TexInitMipmap`. Under the
  standing M5B4 maxLevel=0 pin, chain levels 1+ were
  generated, stored and uploaded but never sampled (lane
  4: 2.68 MiB of B30's successful set); sampled output is
  identical by construction. Caller-supplied levels >0 now
  drop at the door on the existing BEYOND-chain path (the
  log will show more `upload dropped — exceeds allocated
  mip chain` lines; that is the door working, not a
  regression). Build lines for mip-intent textures now
  read `storage=linear-single levels=1`.
- **Class A ladder (lane 2: 232 textures, ETC chains
  totalling only 6,313,504 B, refused again as 50,508,032 B
  of RGBA8 chains in B30).** ETC init refused → **one ETC
  retry** (`M5B31 LADDER … retry (attempt 2, after the
  window)`) → refused again → **fall to a genuinely smaller
  resident**: the retained copy is packed 16-bit by alpha
  class (opaque → RGB565, two-level → RGBA5551, graded →
  RGBA4) and built single-level. The ~8× RGBA8 chain build
  is gone from the failure path.
- **Class C ladder (lane 2: 140 single-level NoMip
  textures, 16,238,592 B, no fallback existed).** On
  `C3D_TexInit` refusal: **rung 1** — if the copy is still
  unpacked RGBA8, force the alpha-class pack (failure-only,
  so the quality trade is spent only when the alternative
  is no texture) and retry; **rung 2** — half-res retry:
  the copy is downsampled, the slot's dims follow it, and
  the build recurses once (`ladderHalf` guard). Rung 2 is
  limited to RGBA8/RGB565 copies — `downsample()`'s 2-byte
  path speaks 565 layout only, so RGBA4/5551-packed
  failures end the ladder (already at half price).
- **R2 — PACK16 threshold + alpha-class choice (lane 4 R2,
  lane 5 §4.3).** `texMaybePack16` (the NoMip population
  only, as scoped): opaque → RGB565 (unchanged); alpha-
  bearing at **≥128×128 px** (was ≥512×512) → graded gets
  RGBA4, two-level gets **RGBA5551** (new `gpuFmt5551`
  flag, new `JKA_PACK_5551` pack mode, TexSub re-pack arm
  extended to match). Below the threshold, alpha art stays
  RGBA8 — the glyph tail's graded coverage is not
  thresholded (lane 4 §4.2). One-pass `alphaClass()`
  classifier; its counts ride the PACK16 aggregate line
  (`twolevel=%u graded=%u` + `rgba5551=%u`) — the two-level
  population is measured in this build's log for the first
  time (lane 5: it was not measurable from any prior log).
- **R4 — ETC escapes → 16-bit (lane 4).** The RMSE-escape /
  encode-failure path now classifies alpha: opaque →
  RGB565, two-level → RGBA5551 (logged `ETC escape -> …`),
  graded → stays RGBA8 as before.
- Lane 4 R6 (ETC1A4 → ETC1 + alpha-test) stays REJECTED on
  correctness, as the lane itself ruled. Lane 5's TexSub
  upload-skip was NOT taken: the task's item list does not
  include it, and the panel fix (item 3) rewrites the panel
  TexSub discipline in this same build — one change class
  per path.

## Item 3 — PANEL FIX (lane 8, CONVICTED) — applied BY HAND

**`patch -p1` FAILED: the diff is malformed** (`patch:
**** malformed patch at line 28` — its hunk counts do not
match its body). All three parts were therefore implemented
by hand to the lane's spec, in the lane's words where the
diff supplied them:

1. **Panel texture rebuilt at LOADING entry**
   (`m4/platform3ds/jk_btm.cpp`): `s_texRebuild` set by
   `JKBtm_SetState(JKBTM_LOADING)`; `JKBtm_DrawIntoFrame`
   deletes `s_tex`, re-gens, re-applies params, re-registers
   via `jkaGLDebugSetPanelTex`, and lets the full-upload
   branch re-upload the surface. Receipt: `JKBTM panel tex
   rebuilt at LOADING (old=%u new=%u)`.
2. **Freeze arm exempts the panel texture**
   (`gl_texture.c`): the M4-4 freeze check skips the
   registered panel texture. **One deviation from the
   diff's literal text, flagged:** the diff wrote the
   exemption as an if/else-if chain whose fall-through
   still reached the `jkaGlTexSubFrozen++; return;` below
   it — applied literally, the panel would still freeze.
   Implemented as a real skip of the whole freeze block,
   which is the diff's stated spec ("The panel must never
   freeze"); the deviation is commented in the code.
3. **Frozen panel TexSub counts as a drop** (`jk_btm.cpp`):
   the transfer branch also diffs
   `jkaGLDebugTexSubFrozen()` around the panel's call; a
   frozen sub takes the full-re-upload path and the
   existing drop receipt.

## Item 4 — T1 ACCOUNTING (log-only, zero behaviour change)

`gl-layer/src/gl_texture.c` + `client_boot.cpp`:

- Per-texture resident cost in the layer's books
  (`residentBytes` per slot, set at build from the built
  object's real format/dims — single-level under R1, so
  level-0 bytes are the whole allocation), running resident
  total + high-water, per-format resident totals, accounts
  following delete/rebuild (`texAccountAdd/Sub`).
- **Failure-time dump** (`texAccountFailDump`, first 4
  failures + every 32nd): `M5B31 TEXCENSUS fail tex=…
  resident=… highwater=… linearfree=… byfmt[…]` plus up to
  8 `TEXCENSUS resident #k` lines naming the largest
  residents — brief T1's falsifier, priced from the books.
- **LINEAR release receipt:** `texLinearWatch` samples
  `linearSpaceFree()` at every build/failure; a >4 MiB
  upward jump prints `M5B31 LINEAR release detected …` —
  lane 1 §5's unexplained ~30 MB return (41,966,720 B
  between B30 lines 4230–6364, no release line) is
  receipted wherever it actually happens instead of being
  guessed at.
- **ETC encode aggregate (lane 4 R5):** every
  `encodeLevelFlipped` call is tick-timed and accumulated
  (calls / ms / 4×4 blocks); `client_boot.cpp` prints
  `M5B31 ETCENCODE at MAP REACHED …` beside the COPY
  RELEASE line, via the new `jkaGLDebugEtcStats` export.
- Lane 5 §4.4's cheap half (budget accounting) is this
  item; its last-bind stamps were not added — the resident
  books + failure dump are the numbers the eviction design
  needs first, and bind stamps are pure addition when that
  lane is designed.

## Item 5 — T2 RESIDENCY: investigated, NOT shipped (proof)

The brief's T2 asks whether a texture that failed at load
can be (re)built at first bind from the game's own image
path. **It cannot, in this architecture — the pixels are
gone and no code path re-supplies them:**

- At build failure, `texBuildPending` (gl_texture.c)
  frees the retained CPU copy immediately (FAILEDCOPY,
  M5B25 — lane 3: KEEP, untouched in this build) and clears
  `pendingBuild`. At build success, mipmapped/ETC copies
  are likewise released (M5B4). Either way, after the load
  the layer holds no pixels for the texture.
- The bind path cannot re-ask: `jkaGLBindTexture` fires
  `texBuildPending` only when `pendingBuild` is set; a
  failed texture has `pendingBuild=0, hasImage=0,
  cpuCopy=NULL` — binding it is a no-op that samples
  nothing (B30's white world, measured by lane 2 §2).
- The renderer's only supply path is registration-time:
  `R_CreateImage` → `Upload32` (m4/rd-vanilla/tr_image.cpp)
  hands finished pixels to the layer once, from
  `R_FindImageFile`'s decode. The renderer's `image_t`
  retains no decoded pixels after `Upload32`, and nothing
  in the bind/draw path calls back into `R_FindImageFile`.
  A rebuild-at-first-bind would need renderer-side
  retention or re-decode plumbing across `tr_image.cpp` —
  a lane of its own (lane 5 §4.4 prices it the same way),
  explicitly not sunk into this build per the task's
  time-box. **T2 ships as this proof; the falsifier-bearing
  core is items 1+2.**

## Hard constraints — honoured

- **FAILEDCOPY byte-identical** (lane 3: it FREES failed
  copies; weakening it reopens the B24 death). Not touched.
- **No load-path changes** beyond the texture changes'
  incidental effects — lane 7's double-encode fix is NOT
  in this build; the visual verdict stays attributable.
  (R1 does remove the layer-generated chain *allocation*,
  but caller levels were already dropped/rewritten under
  the pin, and generated levels ≥1 were never sampled;
  the encode of caller levels is untouched.)
- **No music shrink, no borrowing from the music arena.**
  WSMUSIC's guard (`jkArenaMusic.pBase`) is unchanged —
  with the deferred carve, the arena is backed from the
  music set's first serve, which precedes the cinematic
  workspace request in the load order B29/B30 receipted.
- **WSMUSIC, SNDSLOT serve behaviour, FSMOVE, LOGBATCH,
  BOTTOMCROP/BOTTOMFLIP untouched.** Carried censuses
  (MODELDUMP, BSPSLOT, GLMHUNK, IMAGESLOT, MUSIC, PACK16)
  all still print; MUSIC and PACK16 lines gain fields
  (attempt counts / 5551 + alpha census) on the same lines'
  numbers.

## Build

`phase2/build-m5-31.sh` (log: phase2/build-m5-31-ship.log)
— SUCCEEDED, exit 0, ship config JK_CTRU_LINEAR_HEAP_MB=48.

**Shipped CIA:** builds/jka3ds-M5B31.cia, 2,573,248 B,
SHA1 `c9dd7499842813c8450e11382737314b4a2bf40c`. TMD
parse-back (phase2/scratch/tmd_parse.py): title
0x0004000004a4c200, version_raw 36864 = **36.0.0** —
installs over 35.0.0. ELF self-identifies M5B31 and
carries the M5B31 LADDER / TEXCENSUS / ETCENCODE /
carve-deferred / panel-rebuilt receipt strings
(strings-verified, 27 M5B31 strings). The final tree was
rebuilt after one dead-code removal (the subsumed
`allOpaque` scan) so the shipped CIA matches the recorded
sources exactly; both builds exited 0, and the remaining
warnings are all pre-existing in B30's log (the M5B5
misleading-indentation, `jkaStorageName`, the untouched
`sum` in z_memman, the line-standard ld enum notes). No
SD changes.
