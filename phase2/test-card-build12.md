# JK Build 12 — test card (red-smear ladder + frame timing)

**Build:** `jka3ds-BUILD12-M3LADDER-178.cia` (CTR-P-JK12, 178 MB profile)
**What this is:** Build 11's academy again — same spawn pan, same cut
to Kyle/Luke/Reborn at ~20 s — with two changes aimed at Build 11's
two failures (**red smeared screen**, **~9 fps in the character
view**):

1. **A proven bug is fixed.** The graphics layer was writing texture
   mip levels *past the memory allocated for them* — 122 stray
   writes into neighbouring textures during loading, i.e. heap
   corruption baked in before the first frame. That alone can paint
   a screen with smeared garbage, and Build 12 simply drops those
   writes. **The smear may already be gone.**
2. **If it isn't, the build interrogates itself.** The picture
   cycles through four diagnostic phases, **8 seconds each**,
   repeating: **P-A** lighting-only (no surface textures — expect a
   soft, flat-shaded world), **P-B** textures-only (no lighting —
   expect correct colours, flat and bright), **P-C** the normal
   combined picture, **P-D** the normal picture with the two texture
   coordinate sets deliberately swapped. Whichever phases look right
   vs wrong names the broken stage. The frame-time breakdown is also
   in the log now (FRAMET lines) — no eyes needed for that half.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside the
earlier builds.

## Protocol (~3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 12**.
2. **Loading takes a while** (~15 s of world load after the shader/
   texture registration). Bottom screen shows progress.
3. The phases cycle the whole run, including during the opening
   pan — but judge them in the **character view (after ~20 s)**,
   where Build 11 smeared. Watch at least one full cycle there
   (~32 s: A → B → C → D).
4. Press **HOME** (suspend), resume.
5. Press **START** to exit.

## Send back

- `sdmc:/jka/build12.log`
- One line per phase, roughly: **P-A lighting-only: sane or
  smeared? / P-B textures-only: colours right? textures readable? /
  P-C normal picture: fixed, or still red-smeared? / P-D swapped:
  better, worse, or same as P-C? / characters recognisable? /
  HOME + resume ok? / clean exit?**

## Notes

- **P-C is the money phase.** If P-C looks correct, the mip fix was
  the whole story and the ladder just confirms it. If P-C smears but
  **P-D looks right**, the texture coordinate sets are crossed in
  hardware — also a complete diagnosis. If P-B alone smears, the
  corruption lives in the surface textures themselves.
- The log carries the receipts either way: `LIGHTMAPDUMP` (lightmap
  checksums), `LADDER`/`STATELOG` lines per phase, `FRAMET` section
  timings, and a count of the dropped out-of-range mip uploads.
- The idle is a subtle 2-frame breathing loop — "standing still
  with a slight sway" is correct, not a frozen model.
