# M5B55 (60.0.0) implementation record

Branch claude/project-thread-4pqpfq. Built on M5B54 (59.0.0). Goal: frame rate,
from measurements, by cutting engine work rather than lowering the looks.

## Changes
- **STATICMERGE** (rd-vanilla): static scenery models (misc_model_static trees,
  rocks; frame 0, no skin/custom shader, no ghoul2) are lit and moved into world
  space on the CPU when tessellated, so many of them share one batch with the
  world matrix. Only shaders without deforms, entity colour or entity texture
  moves qualify. Cvar r_jkStaticMerge (1 = on).
- **SPRITEMERGE** (rd-vanilla): effect sprites (RT_SPRITE, RT_ORIENTED_QUAD) are
  already world-space quads with the colour in the vertices, so neighbours with
  the same shader, fog, draw flags and shader time share one batch. Shaders must
  take colour and alpha only from vertices or constants; entities with flags that
  make the stage code read the entity (RGB tint, alpha fade, forced alpha,
  distortion, anim index, disintegrate, volumetric, first person) keep their own
  batch. Same cvar.
- **TEXUNIT** (gl-layer): texture units are bound only when the texture or an
  upload changed; TEV stages cached. Turns itself off if citro3d's context layout
  does not match (logs "M5B55 TEXUNIT: unit control on/OFF").
- **CLSPLIT**: times CL_Frame, SCR_UpdateScreen and S_Update ("M5B55 CLSPLIT").
- **SHADERTOP**: logs the 8 shaders with the most batches every 200 frames.
- **FILESUSED**: list of game files read (files-used.txt), exact path compare,
  written only at map entry, exit and every 256 KB.

## Emulator results (Azahar, Nathan's own game files via the jka-gate packs)
Emulator timing is not hardware timing; batch and draw counts are exact.
- Main menu, skill menu: draw correctly, TEXUNIT on, about half the binds skipped.
- yavin1 intro plays and changes to yavin1b on its own; yavin1b also loads directly.
- yavin1b start view, per frame: batches 622 (merge off) -> 441 (STATICMERGE)
  -> ~95 (plus SPRITEMERGE); GL draws ~545 -> ~175. Scenery pixel-identical
  between on and off; differences only in moving clouds and the player's pose.
  Fire, smoke and steam draw near the crashed shuttle.
- Emulator frame CPU time at the same view: 85.5 -> 81.3 -> 67.1 ms.
- Memory in yavin1b: linear free ~9.1 MB, libc free 6.7-10.5 MB, 0 failures.

## Not done
- Mipmaps (linear memory too tight), VRAM textures, restoring lowered settings.
- Hardware frame rate unmeasured; the m5b55.log FRAMET/CLSPLIT lines will show it.
