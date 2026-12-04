# JK Build 16 — test card (the load bar broke the floor's texture switch — fixed; plus a speed candidate)

**Build:** `jka3ds-BUILD16-M3FLOOR-178.cia` (CTR-P-JK16, 178 MB profile)
**What this is:** Build 15's academy again — same spawn pan, same cut
to Kyle/Luke/Reborn at ~20 s, same 4-phase ladder — with one
convicted bug fixed and one speed candidate riding along.

1. **The LoadScreen bug (found overnight, from your Build 15 log).**
   Build 15's new load bar, after drawing itself, switched texture
   sampling **off** on the main texture unit and never switched it
   back — and nothing else in the engine ever switches it back on.
   So in Build 15 the floor's diffuse texture was loaded perfectly
   (the log proved the bytes and the record: all MATCH) but **never
   actually sampled**: what you photographed was the lightmap atlas
   showing through where the floor should be. Build 15's floor
   verdict was therefore void — the re-assert may or may not work;
   it was never visually tested. Build 16's load bar now saves the
   texture-enable state before its draws and restores it after, so
   the diffuse is sampled again. **The floor in P-B is the verdict
   this time** (P-B ≈ 40–48 s is the diffuse-only phase — the one
   phase where the floor must show its real texture detail):
   - Floor shows real diffuse detail in P-B → the diffuse path is
     alive again; whatever the other phases show then speaks to
     the original static hunt with a working test at last.
   - Floor still static in P-B → with sampling provably on (the
     log's STATELOG will show `unit0 tex2d=1`), the static's cause
     is below the layer, and the hunt moves to register-level
     capture — the attribute/TEV path was audited overnight and
     exonerated, so that really is the last domain left.
2. **A speed candidate for the character view.** The character
   batches were re-fetching each shared vertex ~3.7 times. This
   build fetches each unique vertex once and submits an index list
   instead (host-verified to produce byte-identical geometry). The
   harness alternates the new path on/off every summary window, so
   one log prices it honestly. No eyes needed — the FRAMET lines
   decide; you should just feel whether the character view is
   smoother overall.
3. **Kept from Build 15:** FLOORLOG/TEXLIVE readback + the
   bind-time texture re-assert stay in as witnesses, and the load
   bar is visually identical — it should step through the same
   stages as Build 15.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside the
earlier builds (new title slot JK16).

## Protocol (~3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 16**.
2. **Watch the load:** the gold progress bar should step through
   its stages exactly like Build 15 (pause mid-way during the
   world load is normal), then the pan starts.
3. Watch the spawn pan, then the character view. **One photo of
   the floor during P-B (≈ 40–48 s)** is the key shot — that's the
   diffuse-only phase. Any other phase is a bonus.
4. Let it run through at least a couple of ladder cycles in the
   character view (~2 min total) so the log gets both indexedOpt
   on and off windows for the speed A/B.
5. Press **HOME** (suspend), resume.
6. Press **START** to exit.

## Send back

- `sdmc:/jka/build16.log`
- One line, roughly: **load bar: stepped ok? / floor in P-B:
  real texture detail / flat / same static? / character view:
  smoother / same / worse? / HOME + resume ok? / clean exit?**

## Notes

- The idle is a subtle 2-frame breathing loop — "standing still
  with a slight sway" is correct, not a frozen model.
- The load bar moves in steps, not smoothly — that's by design
  (it reports real stages).
