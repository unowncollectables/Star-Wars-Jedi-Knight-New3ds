# JK Build 13 — test card (three proven fixes: colour, binds, speed)

**Build:** `jka3ds-BUILD13-M3DIAG-178.cia` (CTR-P-JK13, 178 MB profile)
**What this is:** Build 12's academy again — same spawn pan, same cut
to Kyle/Luke/Reborn at ~20 s, same 4-phase ladder cycling — with
**three separate bugs found and fixed** since your Build 12 photos.
Each was proven on paper/host before this build, not guessed:

1. **Texture colours were assembled backwards.** The 3DS GPU stores
   a texture pixel as [alpha, blue, green, red]; we were feeding it
   [red, green, blue, alpha]. Every pixel therefore read back with
   **red pinned at maximum** (the red wash), green/blue swapped,
   and its transparency taken from the red channel (the speckle).
   Verified byte-for-byte on a PC against your own academy textures.
2. **Surfaces could sample the wrong texture.** The graphics layer
   only re-sent texture bindings when *other* state changed, so a
   surface whose state matched its neighbour's drew with the
   **neighbour's texture**. Fixed — bindings are now part of the
   change test.
3. **The character view was slow because of a draw-call storm.**
   The renderer was issuing **one tiny draw per triangle** (~8,000
   per frame on the characters) instead of one per surface. It now
   uses the batched path. **The character view should feel
   dramatically faster** — that's a success signal, not a side
   effect.

The ladder still cycles (8 s per phase) purely so any *remaining*
corruption can be attributed. The log also carries texture
checksums (TEXSUM) and a submit census, no eyes needed for those.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside the
earlier builds.

## Protocol (~3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 13**.
2. **Loading takes a while** (~15 s of world load). Bottom screen
   shows progress.
3. After the ~20 s pan, you're in the character view. The phases
   cycle there on wall-clock time: **P-A ≈ 32–40 s, P-B ≈ 40–48 s,
   P-C ≈ 48–56 s, P-D ≈ 56–64 s** into the run, then repeat.
   **Please take one photo per phase in the character view** (four
   photos) — Build 12's photos couldn't be matched to phases, and
   that attribution is the whole point if anything is still wrong.
4. Press **HOME** (suspend), resume.
5. Press **START** to exit.

## Send back

- `sdmc:/jka/build13.log` (note: **build13** this time — Build 12
  mislabelled its log as build11.log; that's fixed)
- One line per phase, roughly: **P-A lighting-only: sane greys or
  still red/noisy? / P-B textures-only: colours right? (academy
  stone is grey-green/tan — NOT red) textures readable? / P-C
  normal picture: fixed, or still smeared? / P-D swapped: better,
  worse, or same as P-C? / characters recognisable, outfit colours
  right? / character view felt faster? / HOME + resume ok? /
  clean exit?**

## Notes

- **P-B is the money phase this time.** Textures with no lighting:
  if the academy's colours read true there, fixes 1+2 did their
  job. If P-B is clean but P-C is not, the remaining fault is in
  the lighting multiply; if P-D looks *better* than P-C, the two
  texture coordinate sets are crossed in hardware — each outcome
  names its own next fix.
- The idle is a subtle 2-frame breathing loop — "standing still
  with a slight sway" is correct, not a frozen model.
