# JEDI KNIGHT — M5B31 GATE NOTE (for the gate lane)

**Build:** builds/jka3ds-M5B31.cia — v36.0.0, title
0x0004000004A4C200, TMD parse-back verified. Gate as always:
CIA boot (never .3dsx), real user path (boot → menu with
legible text → creation → BEGIN → in-game), frames captured
and inspected, not log counters. Impl: m5-31-impl.md.

## What changed, by item

1. **Deferred carves** (z_memman_pc.cpp): MUSIC (full
   12 MiB) and MAPGLA carve at first serve, retry per
   claim; SNDSLOT (still 24 MiB) and MAPGLA may only land
   while the uncarved music arena still fits after them.
   Boot linear ladder is now IMAGESLOT alone; the texture
   window opens by +24,117,248 B.
2. **Texture ladder + formats** (gl_texture.c): mipmapped
   builds allocate single-level only (R1); ETC refusal →
   ETC retry → 16-bit resident (565/5551/RGBA4 by alpha
   class) instead of the ~8× RGBA8 chain; NoMip (Class C)
   failures get force-pack retry → half-res retry; PACK16
   alpha threshold 128×128 px with graded→RGBA4 /
   two-level→RGBA5551; ETC escapes → 565/5551 alpha-gated.
3. **Panel fix** (lane 8, by hand — its diff was
   malformed): panel texture rebuilt at LOADING entry;
   freeze arm exempts the panel; frozen panel sub = drop.
4. **Accounting** (log-only): TEXCENSUS books, LINEAR
   release detector, ETCENCODE aggregate at MAP REACHED.
5. **T2 residency: NOT shipped** — proof of impossibility
   in the impl record §Item 5. FAILEDCOPY untouched.

## Receipts to look for in the gate log

- Boot ladder: `IMAGESLOT init OK` present; **no** MUSIC /
  MAPGLA init lines at boot. Post-carve linear free should
  read ~35.5 MB territory, not B30's 11,363,328.
- `M5B31 MUSIC arena carve deferred …` (only if early
  claims precede the window) and `M5B19 MUSIC arena init
  OK … M5B31 deferred carve landed at first serve, attempt
  N` **before** the first `M5B19 MUSIC serve` line.
- `M5B31 MAPGLA carve deferred …` / `M5B19 MAPGLA init OK …
  attempt N` at the first per-map GLA read;
  `M5B31 SNDSLOT carve deferred … reserving 12582912 B …`
  if SNDSLOT's claim arrives before both carves fit.
- Carried censuses on their numbers: MODELDUMP, BSPSLOT,
  GLMHUNK, IMAGESLOT, MUSIC (+ new `M5B31 MUSIC …
  carveattempts=` aggregate), PACK16 (now with
  `rgba5551=` / `twolevel=` / `graded=` fields), SNDSLOT
  serve of the 3,578,112 B cinematic request, WSMUSIC
  serve, FSMOVE outcomes, FAILEDCOPY.
- Texture lines: mip-intent builds read
  `storage=linear-single levels=1`; expect more
  `upload dropped — exceeds allocated mip chain` lines
  (caller levels >0 dropping at the door — R1 working as
  designed, not a regression).
- `jkaGL M5B31 LADDER …` lines wherever the ladder fires
  (ETC retry / ETC refused-twice / escape / Class C rungs
  1–2) — count them against `C3D_TexInit … failed` lines:
  B30's falsifier numbers are 373 failed ids (232 class A,
  140 class C). The ladder's serves must be in the LEVEL
  population, not just menu art (brief T3 falsifier).
- `jkaGL M5B31 TEXCENSUS fail …` dumps (first 4 failures +
  every 32nd) with resident total / high-water / largest
  residents; `jkaGL M5B31 LINEAR release detected …` at
  the load's great return; `M5B31 ETCENCODE at MAP
  REACHED: calls=… ms=… blocks=…`.
- Panel: `JKBTM panel tex rebuilt at LOADING (old=…
  new=…)`; panel TEXSUBCHK receipts continuing THROUGH the
  load window (MATCH or one-sub-lag DIFF — never B30's
  silence); `texSubApplied` advancing past 7 during the
  load alongside `btmTransfers`; no later texture's
  `data=` address inside the rebuilt panel texture's
  block (lane 8's overlap test).

## Honest expectation for the in-game frames

The window (+24.1 MB) plus the ladder should recover the
large majority of B30's 373 dead textures — their entire
ETC-priced demand was ~21.5 MB, inside the opened window —
so the gate's in-game frames should show yavin1 textured
as Yavin: stone, foliage and sky reading as themselves
instead of white geometry over noise. The menu/creation
screens should also be visibly better (47 of B30's
failures were menu-phase, and the window is open from
boot). The bottom panel should show the real LOADING /
INGAME panel through the whole load, not noise.

Named risks, in order: (1) fragmentation, not totals, may
still refuse some large single allocations mid-burst —
the TEXCENSUS dump will price exactly that if it happens;
(2) 16-bit ladder residents (RGBA4 especially) will read
slightly banded where they serve — that is the accepted
trade, visible only where the alternative was white;
(3) half-res Class C serves will read soft — same trade;
(4) if the gate is Azahar-only, remember B30's gate saw a
clean panel while hardware did not (the freeze window is
emulator-timing-sensitive) — the panel falsifier is a
hardware receipt, and the gate should not over-claim it.
Load time should not regress materially: R1 removes chain
generation/upload work; nothing in this build adds a
third encode or per-texture SD writes (lane 7's guard).
