# M5B9 — The Character Preview (impl + investigation)

Night shift 2026-12-06. M5B9 = M5B8 whole (printf funnel
hardening, core-2-first skinning worker, the hardware-proven
memory layout, the skinning split with SKINCHK proof) plus the
character-preview fix. Stamp **14.0.0** (TMD parse-back required
before delivery — see the build log). Log `m5b9.log`, bottom
screen "Jedi Knight M5B9".

## The defect

Since M5B4, the character-creation preview pane renders empty
although the preview's draws provably reach the GL layer
(PREVIEWDRAW: 12 submits / 11,658 verts at creation,
vp=222,29 186×169, ghoul2 class — gate and hardware alike,
hardware-verdict-m5-5.md §7b). The saber pane shares the class
(sub-rect viewport emission).

## Investigation (all host-side, Azahar gate)

### 1. The engine is innocent — PVCLIP twin

A gate twin (`JK_GATE_PREVIEWCLIP`) logged, per preview submit,
the raw GL NDC bounds and the tilted bounds from `jkaClipRows`:

- vp=222,29 186×169, scissor ON with the same rect.
- Surface #0: rawNDC x∈[−0.275,0.286], y∈[−1.152,0.821],
  z∈[0.864,0.916] — the model is centered and sane.
- Tilted NDC: x = rawNDC y, y = −rawNDC x (the layer's axes
  swap, by design: a GL window point (wx, wy) lands at
  framebuffer (fx = wy, fy = 400 − wx)).

Under the then-current `emitState` mapping (C3D viewport =
(vy, vx, vh, vw) — the swap WITHOUT the y-reflection), the
model's framebuffer rect was fy∈[288,341]. The pane's true
framebuffer rect is fy∈[−8,178]. **Zero overlap: the model
rasterized at panel wx∈[59,112], underneath the creation UI's
own panels.** The thin rainbow strip visible in gate
screenshots at the COLOR panel's edge was its rightmost sliver
peeking out. Mechanism #1 CONVICTED: `emitState` dropped the
y-reflection of the axes swap. Full-screen views (0,0,400,240)
map to themselves under both mappings — which is why menus and
the world view were always correct and only sub-rects broke.

### 2. First fix attempt — reflected origin (failed, instructive)

`emitState` set the C3D viewport to (vy, 400−vx−vw, vh, vw)
with a reflected scissor. Gate result: the old strip vanished
(rasterization moved) but the pane stayed empty. The pane's
correct origin is **negative** (fy0 = 400−222−186 = −8: the
640×480-authored item rect x=222 w=186 extends 8 px past the
400-wide screen), and the PICA/Azahar viewport XY field does
not take a negative origin usefully.

### 3. The fold (fix, part 1)

`emitState` now emits the pane's **on-screen intersection**
(new helper `jkaFbRect`: fb rect (r[1], 400−r[0]−r[2], r[3],
r[2]) ∩ [0,240]×[0,400]) for both viewport and scissor, and
`jkaClipRows` **folds** the clip rows affinely so the GL view
maps onto that intersection:

- A = vh/iw, B = 2(vy−ix)/iw − 1 + A (x row, from the tilted
  x row and the raw w row)
- C = vw/ih, D = 2(400−vx−iy)/ih − 1 − C (y row likewise)

For a full-screen view A=C=1, B=D=0 — the fold is the identity
and the menu/world path is bit-identical.

PVCLIPF (same twin, post-fold) proves the landing: intersected
viewport (29,0 169×178); per-surface folded rects spread
across the pane — union fx∈[19,187], fy∈[60,121] (e.g. #0
(159,72)-(187,97), the full-body surfaces #10/#22
(19,63)-(127,121)). The vertex math is correct end-to-end.

### 4. The depth wall (fix, part 2)

With the fold in, the gate pane showed only a **thin vertical
sliver** of the model (real model colors, full height, ~20 px
wide, position varying with the model's rotation). Two more
probes:

- **PVCLR**: the engine issues the depth clear every frame for
  the pane view — mask=0x100, clearDepth=1.0, depth word
  0x00000000. Correct. (`jkaBackend_Clear` is a full-target
  GX memory fill via citro3d `C3D_FrameBufClear` — read in the
  citro3d source; it does not respect viewport/scissor.)
- **PVSTATE** at the preview submits: depthTest=1, depthMask=1,
  depthFunc=0x203 (GL_LEQUAL), cull GL_BACK, blend off.
  Textbook.
- **Depth-kill twin** (`JK_GATE_PVDEPTH`: depth test forced off
  for preview-class submits only): **the WHOLE character
  renders in the pane** — head/lekku, torso, arms, skirt, legs,
  right size, right place (texture = the known rainbow-static,
  the separate tracked texture-content issue).

So the model's fragments are depth-rejected against depth that
is not the cleared value, in the emulator. The GX fill rides
the GX queue while draws accumulate in citro3d's render queue;
in Azahar the fill's effect is not visible to the preview
scene's draws, and the model ends up competing against its own
previous frames (GEQUAL vs its own ~equal depths → a
rotation-dependent sliver — exactly what the screenshots show).

Fix: in `jkaBackend_Clear`, a depth clear issued while a
**sub-rect viewport** is active ALSO issues an **in-queue**
clear through the rasterizer — a fullscreen far-plane triangle
(z=+1 under an identity MVP, color mask off, depth func
ALWAYS, depth write on, full viewport, no scissor), with all
touched state saved/restored. In-queue = ordered with the
draws on any backend. Full views keep the fill alone (the
proven path); the cost is one depth-only fullscreen pass per
sub-rect view clear (menus' model previews only).

### Gate status — stated plainly

- Fold: PROVEN in-gate by PVCLIPF numbers (the folded rects).
- Whole character in the pane: PROVEN in-gate by the depth-kill
  twin screenshot (fold + depth test off).
- Fold + in-queue clear together (the exact ship
  configuration): built and packaged incrementally
  (SHIPQUAD_OK); its creation-screen screenshot was NOT
  captured — the gate's X display (:93) died mid-drive during
  the official build, after ~2.5 h of lossy key-walk driving
  (long Y holds double-step via key repeat; the caption ring
  includes the top tabs). The ship CIA delivered is the full
  clean `build-m5-9.sh` build of the same code.
- The hardware run is the verdict, per programme law: the card
  asks for the creation pane FIRST. If hardware shows the
  character, both halves are proven where it counts. If
  hardware shows the sliver too, the in-queue clear did not
  take there either and the next rung attacks the clear path
  directly (PVCLR/PVSTATE instruments are gate-twin-only; the
  ship build keeps PREVIEWDRAW as the witness).

## Carried from M5B8 (unchanged)

Printf funnel hardening (`CL_RefPrintf` pre-format witness),
the seven fixed skinning prints, core-2-first worker creation,
the proven memory layout (18 MiB BSP slot, 13 MiB hunk region,
12 MiB big-file slot, 5 MiB workspace/PNG arenas), the skinning
split with SKINCHK/SKINFRAME receipts. Instrument strings
relabelled M5B9 (SKINSPLIT, SKINVERIFY, SKINFRAME, SKINCHK,
FUNNEL, HUNKCENSUS, HUNKREGION, BSPSLOT, BIGSLOT, TEXSUBCHK,
PREVIEWDRAW); log `m5b9.log`; bottom tag from BUILD_TAG.

## Still owed (hardware, carried on the card)

- The load leg: BSPSLOT serve receipt (4th asking), SKINCHK
  in-game receipts, split-mode SKINFRAME in a real session.
- The spawn-view streak/yellow photo, owed since M5B3 (asked
  in passing on the card, as always).
