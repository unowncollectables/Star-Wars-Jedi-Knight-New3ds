# JK Build 15 — test card (the floor hunt: readback + re-assert, and a load bar)

**Build:** `jka3ds-BUILD15-M3FLOOR-178.cia` (CTR-P-JK15, 178 MB profile)
**What this is:** Build 14's academy again — same spawn pan, same cut
to Kyle/Luke/Reborn at ~20 s, same 4-phase ladder — with the floor
hunt brought to ground and one quality-of-life addition.

1. **The floor: everything upstream of the GPU is now proven, so
   this build reads back the last two unknowns and re-asserts the
   state.** Build 14's log proved the floor texture's bytes are
   perfect (every mip level checksummed), its memory allocation is
   clean, and the texture coordinates reaching the GPU are exact —
   and forcing it non-mipmapped changed nothing. What no build had
   ever checked is the GPU-side texture *record* at draw time (the
   block of parameters the hardware actually samples with: address,
   dimensions, format, wrap/filter settings) and whether the
   texture's memory still holds the uploaded bytes when the draw
   happens. Build 15 logs both (FLOORLOG/TEXLIVE lines, no eyes
   needed), and — the fix candidate — the graphics layer now
   **re-writes that parameter block from its own records right
   before every draw that uses it**, so if the record was being
   disturbed after upload, the floor comes back this run.
   **The floor is the verdict, same as last time:**
   - Floor clean → the record was the fault; the re-assert is the
     fix, and the log's FLOORLOG pre/post lines will show exactly
     which field was wrong.
   - Floor still static → the log now contains the evidence that
     names the remaining mechanism (memory changed after upload,
     or the record was always right and the fault is below the
     layer) — either way Build 16 aims at a convicted target, not
     a guess.
2. **A load bar (your Dec 4 ask).** The top screen now shows a
   progress bar during the load instead of sitting black: it steps
   at the real load stages (archives → renderer → registration →
   world load → characters). The world-load step is the long one
   (~15 s) — the bar sits at about half while that runs, then jumps
   near the end. Stage labels also print on the bottom screen.
   It's honest stage progress, not a fake smooth animation.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside the
earlier builds (new title slot JK15).

## Protocol (~3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 15**.
2. **Watch the load:** you should see a dark screen with a gold
   progress bar that steps a few times, pauses mid-way during the
   world load, then completes before the pan starts. Note if it
   never appears or the screen stays black.
3. Watch the spawn pan, then the character view. **One photo of
   the floor in the character view** is the key shot (ladder
   phases cycle there: P-A ≈ 32–40 s, P-B ≈ 40–48 s, P-C ≈
   48–56 s, P-D ≈ 56–64 s — any phase counts; P-C is the most
   representative).
4. Press **HOME** (suspend), resume.
5. Press **START** to exit.

## Send back

- `sdmc:/jka/build15.log`
- One line, roughly: **load bar: appeared / never appeared? /
  floor: clean / changed / same static? / characters still fine?
  / HOME + resume ok? / clean exit?**

## Notes

- The idle is a subtle 2-frame breathing loop — "standing still
  with a slight sway" is correct, not a frozen model.
- The load bar moves in steps, not smoothly — that's by design
  (it reports real stages). If it feels stuck at the halfway step
  for ~15 s, that's the world load itself, same as always.
