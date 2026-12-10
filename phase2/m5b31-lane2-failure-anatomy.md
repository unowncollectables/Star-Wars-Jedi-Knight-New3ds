# JEDI KNIGHT — M5B31 Lane 2: Texture-Failure Anatomy (M5B30 hardware logs)

Sources: `~/workspace/user/files/m5b30.log` (7,507 lines, the texture-bearing log) and
`~/workspace/user/files/m5b30-witness.log` (5,298 lines — contains **zero** texture lines;
it is W31 frame/watchdog telemetry only, so every texture fact below is from `m5b30.log`).
Code interpretation: `phase2/gl-layer/src/gl_texture.c` (the shipped M5B30 tree — note the
`m45-build-tree/` copy is the old pre-ETC1 version and does **not** match these logs).
Full per-texture enumeration: `phase2/m5b31-lane2-evidence/failed-textures.csv`
(373 rows; analysis script beside it). Chain-byte model validated against the log itself:
for all 202 successful ETC1/ETC1A4 creations, my computed chain bytes and level counts
match the logged `chainbytes=`/`levels=` exactly (202/202).

## 1. Headline numbers (M5B30's own run, recounted from scratch)

- **373 distinct texture ids hit a TexInit failure** in M5B30 (631 failure log lines,
  because the mipmapped class logs two lines per texture). Ids span 2056–2496.
- **233 textures ended with no GPU home at all** (the plain `C3D_TexInitMipmap … failed`
  line): 232 that first failed ETC1 and then failed the RGBA8 fallback, plus 1 that went
  straight to RGBA8 (tex 2294, §3 Class B).
- **140 textures failed the single-level `C3D_TexInit`** — a path with **no fallback at all**.
- Total allocation demand of the failed attempts: **66,747,904 B (63.7 MiB)** of RGBA8-form
  allocations, against a texture pool that starts the run with **11,363,328 B** of linear
  heap (48 MiB linear heap minus boot carves MAPGLA 11,534,336 + IMAGESLOT 8,388,608 +
  MUSIC 12,582,912; log lines 39–41). At the menu→load boundary the log prints the pool's
  state in one line: `M5B19 LINEAR free=768` (line 1478) — 768 bytes free.
- FAILEDCOPY (the M5B25 free-the-CPU-copy-on-failure path): the log's receipts, printed
  every 32nd free, reach **freed=353 bytes=43,350,528** (line ~4240 era; last receipt at
  tex 2476). The receipt cadence bounds the run's final tally to 353–384 copies; the
  distinct failed-id count (373) sits inside that bound and is the expected final count.
  (The separate M4-frame counter `copiesReleased=204 (52,144,896 B)` is the *success*-path
  CPU-copy release, a different counter — do not conflate.)
- Zero Z_Malloc failures anywhere in the run — the heap wall is not this story. Every
  failure below is a **linear-heap allocation refusal inside citro3d's
  `C3D_TexInit`/`C3D_TexInitMipmap`** (`linearAlloc` returning NULL), i.e. the texture
  itself never gets memory. There is no separate "VRAM" pool in play: since the M5
  combined build, *all* textures live in linear memory (VRAM-first was removed per
  hardware-verdict-m4-6; `texBuild`'s non-mip branch is unconditional `C3D_TexInit`,
  and mip chains are `C3D_TexInitMipmap`, both linear). "No VRAM home" in the B29
  census = no linear allocation.
- Successful creations for scale: 335 distinct texture ids built OK (ETC1 159, ETC1A4 43,
  RGBA8 76, RGB565 51, RGBA4 6), ≈25.5 MB of cumulative GPU-side allocations. The system
  is not broken in general — it is oversubscribed: cumulative demand (successes + failed
  attempts ≈ 92 MB of allocation requests) churns through an ~11 MB texture pool plus
  whatever the boundary resets hand back (BSPSLOT carve 8,388,608 at line ~1484;
  SNDSLOT's later 25,165,824 carve at line 6364 succeeds only because free linear had
  recovered to 41,967,488 by then).

### Reconciliation with the B29 census quoted in the lane brief

The brief's numbers (388 failed ids, 246 no-home, FAILEDCOPY 385 copies / 51,403,264 B)
are **M5B29's** run (`hardware-verdict-m5b29.md` §77). M5B30's own recount is slightly
better on every axis — 373 / 233 / ≥353 copies ≥43,350,528 B — but it is the same disease
at the same ceiling, not a new one. Nothing in M5B30 (SNDSLOT/FSMOVE/panel cadence)
touched the texture allocator, so no improvement was expected or found beyond noise.

## 2. What a failure actually is (code path, gl_texture.c `texBuild`)

Three distinct failure shapes, and only three:

1. **Mipmapped RGBA8 texture** (`wantMips=1`, bpp 4, not 565): `texBuild` first tries
   `C3D_TexInitMipmap(GPU_ETC1 / GPU_ETC1A4)`. On refusal it logs
   `C3D_TexInitMipmap ETC WxH failed — falling back to RGBA8`, frees the C3D_Tex struct,
   and falls through to `C3D_TexInitMipmap(GPU_RGBA8)` — an allocation **8× larger**
   (ETC1) or **4× larger** (ETC1A4) than the one that just failed. On refusal it logs
   `C3D_TexInitMipmap WxH failed` and returns 0. Texture ends `hasImage=0`.
2. **ETC1 quality escape** (level-0 round-trip RMSE > 10.0): the ETC allocation
   *succeeded* but is deliberately deleted and rebuilt as an uncompressed RGBA8 mip
   chain. Only 3 escapes in the whole run (tex 2294 16×16 RMSE 10.83, tex 2407 8×8
   RMSE 12.71, tex 2739 256×256 RMSE 10.04); two of the three then built fine. Tex 2294's
   RGBA8 chain (1,280 B) failed anyway — proof the pool was at zero-contiguous at that
   moment, not that the texture was big.
3. **Single-level (NoMip) texture** (`wantMips=0`: fonts, lightmaps, menu/creation/HUD
   art, shader NoMip images): optional PACK16 packing (opaque → RGB565, ≥512×512 with
   alpha → RGBA4; halves the bytes), then one shot at `C3D_TexInit`. Refusal logs
   `C3D_TexInit WxH failed` and returns 0. **No second attempt, no smaller format, no
   retry** exists in this branch.

After any failure, `texBuildPending` (FAILEDCOPY, M5B25) frees the retained CPU copy —
the texture can never be rebuilt later — and the id stays registered with no image.
Consequences visible in the log:

- Every caller-supplied mip level for a dead mipmapped texture logs
  `TexImage2D texture N level L with no existing mip chain; ignored` — **1,675 such lines
  on the 233 dead mip ids** (~7 levels each, the renderer's authored `R_MipMap` chain
  being poured into a hole).
- At draw time a dead texture samples as nothing: the submit CENSUS shows 12 of the
  early failures bound and drawn as `tex0=N 0x0 mean=(-1.000,-1.000,-1.000,-1.000)`
  (no CPU copy, no dims) — this is the white/noise world Nate saw, measured.
- Id reuse happens: tex 2056 builds fine as a 16×16 RGB565 at line 148, then its
  512×512 re-creation (the cinematic/splash-class image) fails at line 874.

## 3. Failures by phase

Phase boundaries from log structure: P1 = boot/menu/character-creation (lines 1–1366,
before `Server: yavin1` at 1373); P2 = server + game init and the BSP claim
(1367–2656); P3 = renderer re-init + BSP/world texture preload incl. `LIGHTMAPDUMP
maps/yavin1.bsp` at line 4024 (2657–5993); P4 = late preload + cinematic (5994–7360);
P5 = in-game (7361–end).

| Phase | Class A (ETC→RGBA8 mip) | Class B (escape→RGBA8 mip) | Class C (single-level) | Failed RGBA8 demand |
|---|---|---|---|---|
| P1 menu / creation | 24 | 0 | 23 | 6,777,344 B |
| P2 server/game init, BSP claim | 88 | 0 | 0 | 26,023,424 B |
| P3 renderer re-init + world preload | 120 | 1 | 117 | 33,947,136 B |
| P4 late preload / cinematic | 0 | 0 | 0 | 0 |
| P5 in-game | 0 | 0 | 0 | 0 |
| **Total** | **232** | **1** | **140** | **66,747,904 B** |

All 373 failures land in lines 636–4230 — the first ~40% of the load. After line 4230
not one TexInit fails, while 260+ textures still build successfully through P4/P5
(the yavin foliage/sky serves, cinematic, and the in-game tex 2768 at line 7492).
The failure window is exactly the window where menu/creation art, player-model art,
lightmaps and the first world diffuse wave are all competing before any boundary
reset has handed memory back.

**Names.** The GL layer logs ids, not image names; rd-vanilla's file serves are the only
name source, so attribution is batch-level, not per-texture certain. The tight
serve→build batches in P1 identify the families: menu art (`gfx/menus/charmenu_bottom.tga`
batch, tex 2106 512×512; the `sabermenu_box.tga` batch, tex 2109–2119), saber art
(`models/weapons2/saber_1/saber_1_glow.png` batch, tex 2120–2132), and the
character-creation player models (`models/players/jedi_tf/face.png`, `hips_01.png`,
`icon_torso_*.png`, `models/players/jedi_hm/teeth.png` batches, tex 2149–2188+).
P2/P3 serves name the world set (textures/yavin/*, textures/skies/yavin_*, map-object
foliage) — but most of the *named* yavin files are P4 successes; the P3 failures are the
earlier, unnamed-in-log diffuse/lightmap wave of the same BSP load. Per-row heuristic
names (nearest serve within 60 lines) are in the CSV, flagged as heuristic.

## 4. Classes by cause, with counts and bytes

### Class A — ETC1 chain refused, RGBA8 fallback refused (232 textures) — the world

- Sizes (top): 256×256 ×67, 64×64 ×38, 128×128 ×27, 32×32 ×23, 128×256 ×22,
  512×256 ×18, 128×64 ×10, 64×128 ×7, 32×128 ×5, 256×128 ×5, 512×512 ×4, rest small.
  This is the BSP diffuse / model-skin size signature — big square and rectangular
  world art, concentrated in P2 (88) and P3 (120).
- Bytes: level-0 RGBA8 sum 37,902,336 B; **the RGBA8 mip chains actually attempted
  total 50,508,032 B**. The ETC1 chains that were refused first total only
  **6,313,504 B** (all-ETC1 accounting; the alpha-bearing subset as ETC1A4 raises the
  true would-be cost toward a 12,627,008 B ceiling — still ≤ ¼ of the fallback).
- Per-texture example (256×256, the modal size): ETC1 chain = 43,680 B; the fallback
  asks for a 349,440 B single contiguous chain allocation — **8.0×** — into a heap that
  just refused 43,680 B. The fallback is not a rescue path under exhaustion; it is a
  demand multiplier applied at the worst moment. Every one of the 232 also burned the
  ETC encode attempt and then had its CPU copy freed by FAILEDCOPY
  (level-0 copies: part of the ≥43.35 MB freed), making the loss permanent for the run.
- Root cause: not the codec, not the textures — contiguous linear space at build time.
  An ETC1 chain for the largest failure (512×512) is 87,360 B; these refusals begin at
  line 677, while the pool still notionally holds megabytes, which additionally
  implicates fragmentation of the linear heap by the boot carves and menu-era churn
  (citro3d chains are single `linearAlloc` blocks; total-free is not the binding
  constraint, largest-block is — and the log never prints largest-block for linear,
  a logging gap worth closing).

### Class B — ETC1ESCAPE texture whose RGBA8 rebuild refused (1 texture)

- Tex 2294, 16×16, RMSE 10.83 escape in P3; RGBA8 chain attempted: 1,280 B; ETC1 chain
  would have been 160 B. Negligible bytes; it failed purely because it asked at a
  zero-headroom instant. The other two escapes (2407, 2739) rebuilt successfully —
  2739 is 256×256, so the escape path itself works when space exists.

### Class C — Single-level NoMip, one attempt, no fallback (140 textures)

- Sizes: **128×128 ×90**, 32×32 ×12, 64×64 ×12, 512×512 ×8, 256×128 ×5, 256×32 ×2,
  256×256 ×2, 128×256 ×2, rest singletons. The 128×128 block is the lightmap-page size
  (`LIGHTMAPDUMP … size=128x128 count=14` for yavin1's own pages; the wider 90 includes
  the renderer's other NoMip shader/model images built in the same waves) plus
  menu/creation art in P1 (23 of the 140, incl. tex 2106 512×512 and tex 2056's
  512×512 re-creation).
- Bytes: **16,238,592 B** of level-0 allocations attempted (RGBA8 accounting; PACK16
  will have halved the eligible opaque subset before the attempt — the log doesn't
  print pack state for failures, so this is the pre-pack ceiling).
- Phases: P1 23 (menu/creation screens — the blown-out creation UI of earlier builds
  is this class), P3 117 (load-wave NoMip art).
- Root cause: same exhausted/fragmented linear pool, but this class is the only one
  with **zero degradation path**: PACK16 or nothing, once, at whatever the heap state
  happens to be at that instant.

### Secondary effect (not a failure class): caller-mip drops on *successful* textures

687 `BEYOND allocated chain` / `upload dropped` line pairs across 205 successful
textures: citro3d allocates chains only down to the 8×8 tile floor, so the renderer's
authored deep mips (below 8×8) are dropped by design (Build 12 fix). These textures
render; they merely lose their smallest mips — which, with the M5B4 maxLevel=0 pin,
are never sampled anyway. Listed here only so nobody counts the 687 as failures.

## 5. What the fallback costs, totalled

| Path | Textures | Bytes attempted | Bytes that would have sufficed |
|---|---|---|---|
| A: ETC1 refused → RGBA8 chain refused | 232 | 50,508,032 (RGBA8 chains) | 6,313,504 (ETC1 chains) – 12,627,008 (if all ETC1A4) |
| B: escape → RGBA8 chain refused | 1 | 1,280 | 160 (ETC1) |
| C: single-level, no fallback | 140 | 16,238,592 (level-0, pre-PACK16 ceiling) | 8,119,296 if all PACK16-eligible (RGB565/RGBA4) |
| **Total** | **373** | **66,747,904** | **≈14.4–20.8 MB** |

The whole failed census would fit in roughly **15–21 MB** of well-timed linear space —
less than the 25,165,824 B SNDSLOT carve that succeeds later in the same run once the
heap has recovered. Timing and contiguity, not total memory, are the wall.

## 6. Verdict: which fix recovers the most visible world textures

**Class A in P2+P3 — 208 of the 232 Class A textures — is the visible world.** These
are the mipmapped diffuses/skins of the yavin1 load (BSP surfaces and model art built
during server init and world preload); Class C's P3 block is its NoMip companion set
(lightmap-page-sized and shader images), and P1's 47 failures are menu/creation only.
A run that fixes Class A alone turns the white/noise world into a textured one even
if every menu texture still failed; the reverse is not true.

### Per-class fix directions and expected recovery

- **Class A (232; 208 in-world): stop letting the fallback multiply demand into an
  exhausted heap; guarantee the ETC1 chains their space instead.** Concretely:
  (a) reserve a dedicated texture-chain arena carved at boot (before menu art churns
  the linear heap) sized ≥ the ETC census — the entire Class A ETC demand is
  6.3–12.6 MB; or (b) evict the menu/creation texture set at the load boundary
  (a MODELDUMP-equivalent for textures — the boundary already resets the workspace
  arena and frees 19,848,006 B of models, but no texture eviction exists) so P2/P3
  builds inherit a defragmented pool; and (c) when the ETC1 init *does* fail, retry
  ETC1 once after eviction rather than jumping straight to the 8× RGBA8 chain.
  Expected recovery: **up to all 232** (their combined ETC cost is ~¼ of one later
  SNDSLOT carve); conservatively the 208 P2/P3 world textures, which is the fix that
  matters visually.
- **Class C (140; 117 in-world): give the single-level branch a degradation ladder.**
  On `C3D_TexInit` refusal: retry after PACK16 packing if not already packed
  (halves the ask: 128×128 → 32,768 B), then retry at half resolution, then — like
  Class A — retry once after boundary eviction. Expected recovery: the large majority
  of the 140; the 90× 128×128 block needs only 2.9–5.9 MB in packed form. The 8×
  512×512 (1,048,576 B each) are the hardest and may still need the eviction route.
- **Class B (1): no class-specific fix.** It is a canary, not a class: any headroom
  fix above recovers it automatically. (Optionally, exempt tiny escapes ≤32×32 from
  the RMSE escape — a 16×16 ETC1 texture's artefacts are invisible at that size —
  but that is a quality-policy call, not a memory fix.)
- **Logging gap (feeds all classes):** print largest-free-block alongside
  `LINEAR free=` at the boundary census and on each TexInit failure. The current log
  can prove total exhaustion at line 1478 but cannot separate fragmentation from
  true exhaustion for the P1 failures that start at line 636 — and the right fix
  (arena reservation vs eviction) depends on that distinction.

*Lane 2 only — no build code was edited. Evidence: `m5b30.log` line references
throughout; per-texture table in `phase2/m5b31-lane2-evidence/failed-textures.csv`.*
