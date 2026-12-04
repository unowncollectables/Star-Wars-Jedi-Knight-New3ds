# JK Build 9 — M1 state scene: fog, stencil, clear word, precision, decals, env colour (~2–3 min)

**File:** `jka3ds-BUILD9-M1STATE-178.cia` (installs alongside Builds 1–8;
title CTR-P-JK09). The .3dsx twin works too. No data files needed —
everything is procedural.

**Why this build exists:** Builds 4–6 proved the graphics layer can
draw. Build 8 pointed the real game renderer at it. In between sits a
list of state machinery the simple scenes never touched — fog,
two-sided stencil (the shadow-volume trick), the clear depth/stencil
word, depth precision, polygon offset (what keeps decals from
flickering), and the texture-blend colour. This build is one screen
cycling **six phases, ~4 seconds each**, each designed so a wrong
answer is *visible*, with the layer logging its own state so the log
backs up your eyes.

## Run it

1. Install the CIA, launch **Jedi Knight 3DS Build 9**.
2. Watch the top screen for ~30 seconds (one full cycle; it loops).
   The picture sits rotated/sideways like the earlier smoke builds —
   that's the known screen tilt, ignore it and judge each scene on
   its own terms. Bottom screen shows the banner; the log goes to
   `sdmc:/jka/build9.log`.
3. Press HOME once, wait a few seconds, resume. Then START to exit.

## What you should see

- **P1 FOG (~0–4 s):** a corridor of bright coloured panels (red,
  orange, yellow, green, blue…) receding into the distance on a green
  floor, pale-blue background. **Near panels must be crisp and
  saturated; far panels must melt into the pale blue.** If the *near*
  panels are washed out and the far ones are crisp, the fog table is
  reversed — that's the fail this phase exists to catch.
- **P2 STENCIL (~4–8 s):** a pale-blue cube floating on a dark
  checker wall, and a translucent **red tint over the whole screen —
  except the blue cube's silhouette, which must stay clean and
  untinted.** Tint missing entirely, or the cube tinted too, is a
  fail (this is the shadow-volume counting trick, tested inside-out).
- **P3 CLEARWORD (~8–12 s):** three blocks on dark grey. **Left GREEN
  block visible, middle RED block NOT visible (just grey), right BLUE
  block visible.** Any other combination is a fail and names which
  half of the clear word is wrong.
- **P4 PRECISION (~12–16 s):** six horizontal green bands swaying
  slowly. **Only the top band should speckle/shimmer** where the
  green fights the red beneath it; **bands 2–6 solid green.** Note
  how many bands from the top shimmer, if more than one does.
- **P5 DECAL (~16–20 s):** a grey wall with two red crosses, swaying
  gently. **Left cross speckles/flickers against the wall; right
  cross sits solid.** Both solid or both flickering is a fail — the
  right one carries the polygon-offset bias decals use in the game.
- **P6 ENVCOLOR (~20–24 s):** two panels fading sideways. **Left
  panel fades green → black; right panel fades green → red.** If both
  fade to the same colour, the blend colour isn't reaching the
  hardware.

## Report back

Send `sdmc:/jka/build9.log` plus one short line per phase — pass or
what you saw instead, e.g. **"P1 ok, P2 cube tinted, P3 ok, P4 top
two shimmer, P5 ok, P6 both black"**. Plus the usual: HOME ok? /
resume ok? / clean exit?

Each phase's expectation is also printed into the log itself, and
the layer logs its fog table (FOGLUT line) and its stencil split
decision, so your line + the log together close out the M1
hardware-verify list.
