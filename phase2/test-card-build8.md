# JK Build 8 — test card (M2: BSP world rendering, glow-gate fix)

**Build:** `jka3ds-BUILD8-M2WORLD-178.cia` (CTR-P-JK08, 178 MB profile)
**What changed vs Build 7:** Build 7 died silently during renderer
init — a capability check that could never fail let the renderer call
the (unsupported) ARB glow-program functions, and the error-check
assert after them aborted the process before any world frame. Build 8
fixes that at the renderer seam (the glow init now honours the
renderer's own "dynamic glow not supported" verdict and skips), plus
layer hardening so a recurrence degrades instead of killing the
process. Everything else is Build 7: the real rd-vanilla renderer
loading **academy5** from your pk3s, camera at the player spawn,
slow pan.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change. Installs alongside Build 7.

## Protocol (~2–3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 8**.
2. **Loading takes a while** (shader scripts + map + textures). The
   bottom screen shows progress lines; the top screen shows the
   splash, then the level. Give it up to ~a minute before judging.
   (In the log you should see a new line during init:
   "...skipping ARB glow shader init (dynamic glow not supported
   on this GL)" — that's the fix announcing itself.)
3. When the level appears: just watch ~30 s. The camera pans slowly
   through a full circle from the spawn point.
4. Press **HOME** (suspend), resume.
5. Press **START** to exit.

## Send back

- `sdmc:/jka/build8.log`
- One line: **level visible? / recognisably the academy? / textures +
  lighting look right or flat/wrong? / HOME ok? / resume ok? /
  clean exit?**

## Notes

- Textures are loaded at r_picmip 1 (half resolution) — slightly soft
  is expected, broken/missing is not.
- The first ~4 seconds of rendering also print the renderer's own
  frame statistics into the log (surfaces/shaders/triangles), then
  logging goes quiet so timings stay clean; 10-second frame summaries
  continue for the whole run.
- If it errors instead of rendering, the log should end with a
  controlled `FATAL (renderer error, recovered)` line naming the
  cause — send the log either way; that's a result, not a dead end.
