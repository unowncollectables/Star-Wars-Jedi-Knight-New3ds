# JK Build 6 — Spike A ladder: clip-space fix verification (~2 min)

**File:** `jka3ds-BUILD6-LADDER-178.cia` (installs alongside Builds 1–5;
title CTR-P-JK06). The .3dsx twin works too.

**Why this build exists:** Build 5 ran perfectly and showed a solid
blue screen. We found it in the code, no guessing: the graphics
layer folded depth into the wrong clip range, so the hardware was
clipping *every* triangle before drawing it. Fixed. This build runs
a 4-phase ladder (~4 seconds each, cycling) so one look + the log
confirms the fix and would name any second problem hiding behind it.

## Run it

1. Install the CIA, launch **Jedi Knight 3DS Build 6**.
2. Watch the top screen for ~20 seconds (one full ladder cycle).
   Bottom screen shows the build banner; the log goes to
   `sdmc:/jka/build6.log`.
3. Press HOME once, wait a few seconds, resume. Then START to exit.

## What you should see (phases cycle automatically)

- **P1 (~0–4 s):** a big triangle with **red, green and blue
  corners** on dark blue. It will look rotated/sideways — that's
  expected in this phase; *present* is what counts.
- **P2 (~4–8 s):** the Build 5 scene — **yellow/blue checker
  triangle** on the left, **orange-cross quad drifting** sideways
  on the right, dark blue background.
- **P3 (~8–12 s):** same scene, background turns **dark magenta**.
- **P4 (~12–16 s):** same scene as P2, dark blue again.
- Then it loops back to P1.

## Report back

Send `sdmc:/jka/build6.log` plus one line per phase — shapes or
blank, e.g. **"P1 ok, P2 ok, P3 ok, P4 blank"**. Also the usual:
HOME ok? / resume ok? / clean exit?

Reading the result: all four showing = fix confirmed, first frame
through our own GL layer is DONE. If a phase is blank, *which one*
tells us where the remaining problem lives (P3-only-blank vs
P2-blank is a different bug), and the log's CLIPLOG lines carry the
clip coordinates to prove it.
