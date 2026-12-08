# STAR WARS JEDI KNIGHT — M5B9 test card (the character preview)

**Build:** `jka3ds-M5B9.cia` — version **14.0.0**, installs over M5B8
(13.0.0), same title (0x0004000004A4C200). Data stays at
`sdmc:/jka/base/` — nothing to copy.

**Your turn** — this build is the preview fix. The character in the
creation pane is the receipt.

**What was wrong (two defects, both in our GL layer, both found
host-side — full story in phase2/m5-9-impl.md):**

- **The model was drawn under the UI.** The layer tilts every
  frame (a GL window point (wx, wy) lands at framebuffer
  (wy, 400 − wx)), but the sub-rect viewport emission used the
  tilt without its reflection — so the preview model rasterized
  at framebuffer y 288–341 while the pane lives at y −8–178.
  Zero overlap: empty pane, on gate and hardware alike, since
  M5B4. Full-screen views were immune, which is why menus and
  the world always worked. Fix: emit the pane's on-screen
  intersection and fold the clip rows onto it (the fold is the
  identity for full-screen views — menus/world untouched).
- **Depth, in the emulator at least.** With the fold in, the
  gate showed only a sliver of the model: every depth quantity
  checked out (clear issued per frame, right value, right
  state) and killing the depth test rendered the whole
  character — the fragments were depth-testing against stale
  depth in Azahar. The layer now also clears depth *in-queue*
  (a far-plane, color-masked triangle through the rasterizer)
  for sub-rect views, so the clear is ordered with the draws on
  any backend. **Your hardware run is the verdict on whether
  the sliver was emulator-only.**

- Everything else is M5B8 whole: the printf funnel, the
  core-2-first skinning worker, the proven memory layout.

**Gate (Azahar):** the PVCLIP/PVCLIPF instruments proved the
model's numbers land spread across the pane; the depth-kill
twin photographed the whole character standing in it. The exact
ship configuration's own creation screenshot was not captured
(the gate display died mid-drive) — that's why your photo
below is the receipt that matters.

## The run (~4 minutes)

1. Install `jka3ds-M5B9.cia`, launch it. **Check the bottom
   screen says M5B9** before you start.
2. Menu → **NEW** → difficulty → **NEXT** → character creation.
   **Look at the preview pane: the character should be standing
   in it.** A photo of the creation screen is the #1 receipt —
   character, sliver, or empty, the photo decides the next rung.
   (The rainbow-static texture on the model is the known,
   separate texture issue — judge the shape, not the colors.)
3. Then **BEGIN** — the load leg M5B8's card already owed:
   if the map loads, **play about a minute** (walk, swing,
   let NPCs move) so the skinning split does real work.
4. One photo of the **spawn view**, in passing (streaks?
   yellow? — owed since M5B3).
5. Exit with **START**.

## Receipts to read back (in load order)

- **Line 1 of the log:** `JKA3DS tag=M5B9`. The log is
  `sdmc:/jka/m5b9.log`.
- **The pane photo** (see step 2) — the preview verdict.
- **Preview draws still flowing:** `jkaGL M5B9 PREVIEWDRAW`
  lines at creation (12 submits / ~11,658 verts class).
- **BSP slot (server init — fourth asking):** `M5B9 BSPSLOT
  serve size=8153500 (CM disk image)` — the slot's first-ever
  hardware serve; it prints when the load actually starts.
- **Skinning, in game:** `M5B9 SKINSPLIT worker up core=2 ...`,
  `M5B9 SKINCHK ... MATCH`, `M5B9 SKINFRAME ... mode=split ...`.
- **Hunk/GLA witnesses (precache):** `M5B9 HUNKCENSUS serve
  size=1142214`-class lines; `M5B9 BIGSLOT serve
  size=11802401`.

## If it dies

Send the log (`sdmc:/jka/m5b9.log`) as-is — the FUNNEL witness
lines and the slot/region dumps say where it stopped.
