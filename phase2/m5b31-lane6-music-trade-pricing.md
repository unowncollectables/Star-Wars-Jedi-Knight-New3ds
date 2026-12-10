# JEDI KNIGHT — M5B31 LANE 6: MUSIC / VRAM TRADE PRICING (PRICE ONLY — NO ACTION)

**Lane:** 6 of 10, M5B31 crew. **Pricing only. Nothing implemented,
nothing recommended as a decision — the music is KEPT in this port
(Nate's standing rule), and any reallocation that trades memory
against the music system is Nate's decision.** Where this doc has a
view, it is labelled VIEW. Sources: M5B30 hardware log
(`~/workspace/user/files/m5b30.log`, 7,507 lines), `hardware-verdict-m5b29.md`,
`music-arena-funding.md`, `snd-dynamicmusic-census.md`, `m5-27-impl.md`
(WSMUSIC), `m5-30-impl.md` (SNDSLOT), and the GL layer code
(`m45-build-tree/phase2/gl-layer/src/gl_texture.c`) + the M5B27-fetch
`z_memman_pc.cpp` (`JK_MUSIC_ARENA_BYTES (12 * 1024 * 1024)`).

---

## (a) The music arena in M5B30 — size, live/peak, contents at map entry

| Fact | Value | Evidence (m5b30.log) |
|---|---|---|
| Backing size | **12,582,912 B (12 MiB)**, `linearAlloc` from the 48 MiB linear heap, carved **eagerly at zone init** | line 41: `MUSIC arena init OK backing=12582912 (linear heap, free before=23946240 after=11363328)` |
| Share of linear | Largest single eager linear carve: MAPGLA 11,534,336 + IMAGESLOT 8,388,608 + MUSIC 12,582,912 = 32,505,856 B; post-carve linear free at boot = **11,363,328 B** | lines 39–41 |
| Live at pre-load dump | **0 B live, 0 B peak** — the arena sits idle, but its backing is already carved and unavailable to everyone else | line 1458 |
| Live at map entry (the set) | **5,270,751 B in 9 blocks** — the yavin1 dynamic-music set, served file-by-file at the load tail: 1,973,547 + 2,047,732 + 63,203 + 82,120 + 151,924 + 330,686 + 229,398 + 146,326 + 245,815 | lines 7200–7216 (`MUSIC serve …`); zone table line 7305: `SND_DYNAMICMUSIC 5270751 in 9 blocks` |
| Peak in the run | **12,429,289 B live (98.8% of the arena), largest remaining hole 153,352 B** | line 7264 (below) |
| What the peak holds | The 5,270,751 B set **plus** the WSMUSIC borrow: the **7,158,538 B TEMP_WORKSPACE scratch for decoding `music/cinematic_1.mp3`** (served via FSSLOT, line 7260), borrowed from the music arena because the 5 MiB workspace arena cannot hold it (line 7262: workspace miss, largest 5,242,880) | lines 7260–7264: `M5B26 WSMUSIC workspace request size=7158538 served from the music arena (live=12429289 largest=153352)` |
| After the borrow | Final dump reads livepayload back at 5,270,751 B (the set alone, held for the whole level — per the census, set buffers are the MP3 decoder's source image and cannot be released while their state exists); peakpayload stays 12,429,289 | line 7334 |

**Contents, plainly:** at map entry the arena holds (1) the level's
complete dynamic-music set — whole MP3 files, verbatim, loaded up
front so EXPLORE↔ACTION crossfades are instant — and, transiently,
(2) the cinematic's 7.16 MB decode scratch, which is the single
allocation whose failure **killed M5B25** at this exact moment and
which WSMUSIC was built to serve. The arena is not oversized for
what it actually did in B30: set + borrow = 12,429,289 of
12,582,912 B, with **153,623 B to spare**.

Census context (all shipped sets, `snd-dynamicmusic-census.md`):
largest set = kor, **7,006,710 B**; largest single file 3,756,931 B;
worst turnover transient (per-slot free-then-alloc) ≈ **10,763,641 B**.
12 MiB is the smallest round size covering the turnover bound.

---

## (b) Do the texture failures and the music arena compete? — YES, for the mipmapped majority; NO, for VRAM proper

This is the section that decides whether the trade is real. The GL
layer has **two different texture homes** (`gl_texture.c` header and
`texBuild`):

1. **VRAM** — 6 MB at `0x1F000000–0x1F600000`, a physically separate
   memory. Non-mipmapped textures try it first (`C3D_TexInitVRAM`).
   **The music arena never touches VRAM and freeing music memory
   adds zero bytes to VRAM.** For this home, the trade is moot.
2. **The linear heap** — the same 48 MiB linear heap the music arena
   is carved from. **All mipmapped textures allocate here**
   (`C3D_TexInitMipmap`, logged `storage=linear-mipmap`), and
   non-mipmapped textures fall back here when VRAM refuses
   (`C3D_TexInit`).

What M5B30's run actually shows:

- **373 distinct textures ended with no home**: 233 distinct
  `C3D_TexInitMipmap … failed` (the mipmapped/linear path, after the
  ETC attempt also failed) + 140 distinct `C3D_TexInit … failed`
  (VRAM *and* linear fallback both refused). (B29's verdict counted
  388 ids / 246 plain-mipmap failures on the same basis, different
  run.)
- **Zero successful textures in the log carry a VRAM address**
  (`0x1F…`): all 335 successful texture allocations logged
  `storage=linear` / `linear-mipmap` with data pointers in the
  linear range. In this run, in practice, **textures live in linear
  memory or nowhere** — VRAM-first is not winning anything the log
  can see.
- **The timing is the sharpest part:** failures begin at line 673
  and run to line 4230 — the menu/model/texture load phase — while
  the music arena was **live 0 B but already carved**. By the
  pre-load dump, `LINEAR free=768` (line 1478): the linear heap was
  down to 768 free bytes, so *every* further texture allocation
  failed regardless of its size (the failed list includes 16×16
  textures). SNDSLOT's first carve attempt in the same window was
  likewise deferred for exactly this reason (line 3448:
  `linear free=768`).
- Estimated byte demand of the 373 failures: ≈ **33 MB** at
  RGB565-with-mips pricing, ≈ **67 MB** at RGBA8-with-mips pricing
  (the engine's per-texture format mix sits between). Either way,
  **the failed demand is several times the entire music arena** —
  no music trade, up to and including deleting the arena, recovers
  all 373.

**Plain answer:** the trade is **real but partial**. Mipmapped
textures (233 of the 373 failures, and the bulk of the bytes)
compete byte-for-byte with the music arena for the linear heap,
and they compete at the one moment the arena is idle-but-carved.
VRAM (6 MB, separate) does not compete at all — but nothing in
B30's run actually landed there, so "VRAM" in the B29/B30 verdicts'
shorthand ("VRAM remains the texture ceiling") is, on this log's
evidence, mostly the linear heap wearing VRAM's name.

---

## (c) The priced menu — IF Nate chooses to trade

Every option below moves linear-heap bytes between the music arena
and the texture load. None is taken, built, or pre-approved by this
lane. "Textures recovered" estimates assume freed bytes are spent
on failed textures in load order until exhausted; the
smallest-first upper bound is given where it differs, and all
estimates are capped by the ≈33–67 MB failed demand above.

### Option 0 — Status quo: arena stays 12 MiB, eager
- **Cost:** 0. Music exactly as B30 proved it: every set fits,
  turnover fits, WSMUSIC borrow fits with 153,623 B to spare.
- **Benefit:** 0 textures recovered. The 373-failure ceiling
  stands as-is.
- **Risk:** None new. This is the only option with two hardware
  runs (B29, B30) proving the cinematic survives.

### Option 1 — Shrink 12 MiB → 11 MiB (frees 1,048,576 B linear)
- **Cost to music:** Steady sets still fit (largest 7,006,710 B)
  and the turnover bound still fits (10,763,641 B, margin
  770,695 B). **But the WSMUSIC borrow breaks as it happened in
  B30:** after the yavin1 set, the arena's largest hole becomes
  ≈ 11,534,336 − 5,270,751 = **6,263,585 B < the 7,158,538 B
  cinematic scratch**. The borrow misses and falls to the libc
  heap — which is precisely the M5B25 death (libc largest hole
  3.7 MB, request fatal). B30's libc heap is healthier than B25's
  was (SNDSLOT moved SND_RAWDATA out), so "borrow falls to libc"
  is a *risk of* the B25 death returning, not a certainty — no run
  has receipted libc serving 7.16 MB at that moment.
- **Benefit:** +1 MiB at texture-load time. Upper bound ≈ 118 of
  the smallest failed textures; realistically a handful of
  mid-size textures in load order, ~1–3% of the failed byte demand.
- **Risk:** The cinematic scratch — the run's most fragile single
  allocation — loses its proven home for ~1 MiB of textures.

### Option 2 — Shrink 12 MiB → 8 MiB (the census floor; frees 4,194,304 B)
- **Cost to music:** Every single set still fits (largest
  7,006,710 B, margin 1,381,902 B) — music itself plays on every
  shipped map. **Two things break:** (i) the turnover bound
  (10,763,641 B) exceeds the arena by ~2.38 MB, so a
  kor→t2_rogue-class transition routes its largest file to the
  libc fallback the arena exists to eliminate; (ii) the WSMUSIC
  hole after the yavin1 set is ≈ 3,117,861 B — the cinematic
  borrow is impossible, same B25-death exposure as Option 1, with
  no ambiguity about the borrow.
- **Benefit:** +4 MiB at texture-load time. Upper bound ≈ 183 of
  the smallest failed textures; ≈ 6–12% of failed byte demand.
- **Risk:** Cinematic survival now depends on the libc heap at
  its most fragmented moment, every run, every map with a
  cinematic; plus a latent turnover miss on the largest sets.

### Option 3 — Shrink to ~6 MiB (set-size only; frees ~6.6 MiB)
- **Cost to music:** **Music itself starts failing.** The largest
  shipped sets (kor 7,006,710 B, t2_rogue 6,967,030 B, yavin2
  6,630,102 B) no longer fit the arena at all; their allocations
  fall to the fragmented libc heap — the exact failure shape of
  M5B10/M5B12, where the 1,973,547 B `TAG_SND_DYNAMICMUSIC`
  request died fatally, twice in a row. This is no longer
  "trading headroom"; it is un-keeping the music on later maps
  while keeping it on yavin1.
- **Benefit:** +~6.6 MiB at texture-load time (≈ 10–20% of failed
  byte demand).
- **Risk:** Named above — the original music deaths return, on
  maps B30 never reached.

### Option 4 — Remove the arena (0 B; frees the full 12,582,912 B)
- **Cost to music:** Total. The tag returns to the libc heap
  (M5B10/B12's two consecutive fatal music failures), and WSMUSIC
  ceases to exist (M5B25's fatal cinematic death returns with it).
  This option is the standing rule's opposite: it is pricing what
  "no dedicated music memory" costs, for completeness of the menu.
- **Benefit:** +12.58 MiB at texture-load time — the maximum any
  music trade can offer. Upper bound ≈ 303 of 373 failed textures
  (smallest-first); still only ≈ 19–38% of the failed *byte*
  demand, so even this does not clear the texture ceiling.
- **Risk:** Both historical music death shapes return at once.

### Option 5 — NOT a size trade: defer the carve (music keeps 12 MiB, carved late)
- **Shape:** Keep the arena at 12 MiB but carve its backing at
  first music claim (the SNDSLOT deferred-carve precedent,
  M5B30 T1) instead of eagerly at zone init. Textures load while
  the 12.58 MB is still free linear; music claims it at the load
  tail, when it actually loads its set.
- **Cost to music:** Potentially zero *if the carve lands* — same
  size, same contents, same WSMUSIC headroom.
- **Benefit:** The full +12.58 MiB during the texture phase (the
  phase where all 373 failures occurred), with no permanent music
  reduction.
- **Risk — priced honestly, this is the catch:** the carve must
  find 12,582,912 *contiguous* linear bytes at music-start time.
  In B30's timeline that moment is *after* SNDSLOT's deferred
  24 MiB carve landed (line 6364, free before=41,967,488), and by
  the map-entry dump total linear free was **11,734,528 B — less
  than the arena** (line 7354). As B30 is laid out, a late music
  carve at set-load time **would have failed**. It only works if
  the carve is sequenced before SNDSLOT's, or SNDSLOT shrinks /
  re-times — i.e. this option spends engineering and re-opens
  the SNDSLOT layout question, and its failure mode (carve fails
  at map entry → music on libc → M5B10/B12 death shape, now at
  gameplay entry instead of during load) is worse-placed than
  Option 0's known state. It is a redesign priced as an option,
  not a free lunch.
- **Also note:** a failed/late carve discovered on hardware costs
  a full Nate test cycle to learn about; the eager carve's cost
  is, by contrast, fully visible in every log's line 41.

### Ruled out by measurement (not options)
- **Move the arena to the process heap:** process carves are in
  the M5B13 death band — alive at 60,817,408 B total, dead at
  63,963,136 B; the current process set already reaches the alive
  figure at load peak (`music-arena-funding.md` §3). A 12 MiB
  process carve is refused by measurement, not by preference.
- **Fund textures from VRAM by touching music:** no shared pool
  exists (§b.1) — there is nothing to move.

---

## Summary table for Nate

| Option | Linear freed for textures | Music consequence | Cinematic (WSMUSIC) | Headline risk |
|---|---|---|---|---|
| 0 — status quo | 0 | None; B29+B30 proven | Proven, 153,623 B spare | None new |
| 1 — 11 MiB | 1,048,576 B | Sets + turnover still fit | **Borrow hole 6,263,585 B < 7,158,538 B request — borrow lost** | M5B25 death shape returns as a libc coin-flip |
| 2 — 8 MiB | 4,194,304 B | Sets fit; turnover bound broken (~2.38 MB short) | Borrow impossible | Cinematic on libc every run; latent turnover miss |
| 3 — ~6 MiB | ~6.6 MiB | **Largest sets no longer fit** | Borrow impossible | M5B10/B12 music deaths return on later maps |
| 4 — remove | 12,582,912 B | Music back on libc heap entirely | Gone with the arena | Both historical death shapes at once |
| 5 — defer carve | 12,582,912 B during load only | None if carve lands | Intact if carve lands | **B30's own numbers say the late carve fails** (11,734,528 free < 12,582,912 needed) unless SNDSLOT layout re-opens |

**The one number that frames the whole menu:** the failed-texture
demand is ≈33–67 MB; the entire music arena is 12.58 MB. No music
trade clears the texture ceiling — at best (Option 4/5) it covers
roughly a fifth to a third of the failed bytes, and every option
except 0 and 5 spends the cinematic borrow — the allocation that
has already killed one build — to buy it.

**VIEW (labelled, lane 6's own, not a recommendation):** the
arithmetic makes Options 1–3 look like poor exchange rates —
each starts breaking the WSMUSIC borrow at just ~154 KB of shrink
(the B30 hole was 7,311,920 B against a 7,158,538 B request), so
there is no "small, safe" shrink: the first byte of trade already
spends the cinematic's proven home. If the texture ceiling is to
be attacked, the priced evidence points at the demand side
(33–67 MB of failed textures vs a 48 MiB heap shared with
~32.5 MiB of other eager carves — MAPGLA and IMAGESLOT included)
rather than at the one arena whose peak is receipted at 98.8%
used doing exactly its job. That judgement is Nate's to take or
leave; the prices above stand either way.

*Lane 6 — price only. No code edited, no option taken.*
