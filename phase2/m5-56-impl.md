# M5B56 (61.0.0) implementation record

Branch claude/project-thread-4pqpfq. Built on M5B55 (60.0.0); everything in
m5-55-impl.md still applies.

## Changes
- **QUIETVIDEO** (qcommon/common.cpp): the PC game's prerendered videos are
  loose .roq files outside the assets pk3s. Without them the game skips each
  video, but its two red "failed to open" lines showed over the yavin1
  cutscene. They now go to the SD log only.
- **STATICLEAN** (rd-vanilla/tr_surface.cpp): merged scenery no longer turns
  and renormalises each vertex normal every frame (nothing reads them after the
  merge), and works out the lit colours only for shaders with a lightingDiffuse
  stage.

## Checked in the emulator (Nathan's game files)
- yavin1 intro: every layer of the cutscene draws (shuttle interior, Kyle,
  the outdoor shots); yavin1 changes to yavin1b on its own.
- Sky: the pink disc is the planet Yavin from the sky box. The bright band
  between the distant mountains is the map's own horizon haze
  (textures/common/gradient2, added at a fixed 0.75 grey); the port draws it
  with the same sums as the PC renderer (overbright 0 on both). The old pale
  humps over the ground and trees (fixed in M5B53) do not appear.
- yavin1b start view: scenery pixel-identical to M5B55; emulator world time
  19.7 -> 18.6 ms; memory unchanged (linear free ~9.1 MB, 0 failures).

## Waiting on the console log
Nathan's M5B52 log: world 22.9 ms of which 21.6 ms was batch flush (draw
submission), GPU busy ~67 ms for ~574 draws, unexplained 30-43 ms. M5B55 cuts
draws ~3x; its CLSPLIT and FRAMET lines will show how much of the GPU wait and
the unexplained time (cgame, sound mixing) is left before the next target is
picked. Sound mixing is not measurable in the emulator (no DSP there).
