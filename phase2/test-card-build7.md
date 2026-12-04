# JK Build 7 — test card (M2: BSP world rendering)

**Build:** `jka3ds-BUILD7-M2WORLD-178.cia` (CTR-P-JK07, 178 MB profile)
**What it is:** the real engine renderer — OpenJK's rd-vanilla compiled
for the New 3DS against our clean-room GL layer — loading a real retail
map (**academy5**, the Yavin academy hub from SP) from your own pk3s and
rendering its world: BSP surfaces, lightmaps, sky. No game logic yet;
the camera sits at the map's own player spawn and pans slowly.

**Data:** uses the pk3s already on your card in `sdmc:/jka/base/`
(assets0–3). Nothing to copy or change.

## Protocol (~2–3 min)

1. Install the CIA (FBI), launch **Jedi Knight 3DS Build 7**.
2. **Loading takes a while** (shader scripts + map + textures). The
   bottom screen shows progress lines; the top screen shows the
   splash, then the level. Give it up to ~a minute before judging.
3. When the level appears: just watch ~30 s. The camera pans slowly
   through a full circle from the spawn point.
4. Press **HOME** (suspend), resume.
5. Press **START** to exit.

## Send back

- `sdmc:/jka/build7.log`
- One line: **level visible? / recognisably the academy? / textures +
  lighting look right or flat/wrong? / HOME ok? / resume ok? /
  clean exit?**

## Notes

- Textures are loaded at r_picmip 1 (half resolution) for this first
  world build — slightly soft is expected, broken/missing is not.
- The first ~4 seconds of rendering also print the renderer's own
  frame statistics into the log (surfaces/shaders/triangles), then
  logging goes quiet so timings stay clean.
- If it errors instead of rendering, the log ends with a controlled
  `FATAL (renderer error, recovered)` line naming the cause — send the
  log either way; that's a result, not a dead end.
