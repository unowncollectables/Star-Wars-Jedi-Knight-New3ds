# STAR WARS JEDI KNIGHT — M5B14 AZAHAR VISUAL GATE

**What this is:** the delivery gate under Nate's Dec 7, 2026 rule — no build is
delivered or called working until proven in Azahar VISUALLY on the real user
path, frames captured and inspected; log counters are not proof.

**Binary under test:** `builds/jka3ds-M5B14.cia` (title 0x0004000004A4C200,
version 19.0.0, md5 `3e938b00dc6f52354c62779cd376eebe`) — the exact ship
binary, installed into a fresh virtual SD and booted as the installed NCCH.
No auto-launch, no console commands, no config swaps: boot → the game's own
menu → navigate by hand. Emulator: plain Azahar 2127.0.1 (AppImage, Xvfb
:95), run concurrently with the Sam B36 gate on :97, so the guest crawled
(7–14% speed). Two runs: run 1 established the menu and the input-pollution
failure mode; run 2 (the run this report is based on) re-drove the path with
short, verified inputs only.

**Evidence:** all frames and logs under
`phase2/scratch/azahar-m5b14-visual/evidence/` (engine log
`m5b14-run2.log`, witness log `m5b14-witness-run2.log`, Azahar log
`azahar-run2.log`).

## Verdict summary

| Stage | Verdict |
|---|---|
| 1. Boot → main menu | **PASS** — with two visual findings (F1, F2) |
| 2. NEW → difficulty select | **PASS** |
| 3. Character creation | **NOT REACHED** — the NEXT advance could not be driven in the emulator (input path, F3/F4) |
| 4. yavin1 load leg | **NOT EXERCISED** — blocked at stage 3 in the emulator |
| 5. In-game frames | **NOT EXERCISED** — blocked at stage 3 in the emulator |

**The CIA was not delivered to Nate. This gate does not clear it.**

## Stage 1 — Boot → main menu: PASS, with findings

Frames: `stage1-menu.png`, `stage1-menu-b.png`, `stage1-menu-run2.png`,
`stage-now.png` (full window). Log: `MENU REACHED` (frames=300, fps≈35).

- The logo ("STAR WARS / JEDI KNIGHT: JEDI ACADEMY") and all five items —
  NEW (focus-highlighted white), LOAD, CONTROLS, SETUP, EXIT — are
  **legible**. Panel fills and the centre radar disc render clean.
- **F1 — the menu backdrop is full-spectrum rainbow confetti noise** instead
  of the dark backdrop art, animated frame to frame. Text, logo and panels
  are unaffected. This is the known backdrop/texture class (the build's
  D2/RoQ work targets it; the etc= arm-B boot remains an open hardware card
  item). Whether the noise is Azahar-specific or also present on hardware
  cannot be decided from the emulator seat — but it is what the emulator
  shows, plainly.
- **F2 — the bottom screen renders pure white in Azahar in every frame of
  both runs**, despite the engine logging `JKBTM init ok
  (surface=320x240 atlas=builtin5x7)` and correct state lines
  (BOOT → MENU). The M5B14 bottom-screen UI therefore **cannot be visually
  verified in Azahar at all** — whether this is Azahar's presentation of
  the bottom target or the port's bottom draw is not distinguished by this
  gate. The first real reading of the bottom UI remains the hardware
  test card's H1–H3 photos.

## Stage 2 — Difficulty select: PASS

Frames: `stage2-difficulty.png`, `stage2-difficulty-run2.png`,
`stage3-nav0-big.png` and the nav series.

- "SELECT SKILL LEVEL" with PADAWAN / JEDI / JEDI KNIGHT / JEDI MASTER /
  BACK / EXIT / NEXT — all legible.
- The focus/selection system was exercised exhaustively (see stage 3):
  the white focus highlight was observed on NEW, LOAD, PADAWAN, JEDI,
  JEDI KNIGHT, JEDI MASTER, BACK and EXIT at different times, and A
  (Enter) activations of NEW and BACK both worked. Difficulty selection
  changed visibly (JEDI → PADAWAN → JEDI) during the session.

## Stage 3 — Character creation: NOT REACHED

The difficulty screen's NEXT button could not be activated through any
input channel available under Azahar automation, despite the focus chain
being mapped item by item. This stage is a **finding, not a pass**.

What was established, frame by frame:

- Keyboard focus navigation works and follows the `.menu` file order:
  PADAWAN → JEDI → JEDI KNIGHT → JEDI MASTER → BACK → EXIT (Down cycle,
  each step verified by the white focus highlight moving —
  `stage3-nav6-big.png`, `stage3-nav7-row.png`, `stage3-nav13-row.png`).
  Up reverses it (EXIT → BACK verified).
- **NEXT was never reached by focus.** Three separate Down presses at
  EXIT produced no focus change (EXIT stayed lit across
  `stage3-nav14/15/16/17`); the file order says NEXT is the next item.
  Whether those presses were dropped by the channel (see F6 — drops are
  frequent) or the chain does not advance EXIT → NEXT could not be
  isolated from the emulator seat.
- The mouse/touch channel never activated the item under the cursor:
  - **F3 — the bottom UI's KEYS pill intercepts NEXT's touch zone.** The
    pill owns touch points tp ∈ [240,304]×[219,237]; the menu pointer
    maps touch ×2 to UI space, so the pill swallows UI points
    [480,608]×[438,474] — which covers the right ~80% of NEXT's rect
    (455..585, 444..468). A calibrated click on NEXT's centre toggled
    the KEYS surface instead of advancing (log: `JKBTM state=KEYS` then
    back to MENU). Only a 25-px sliver at NEXT's left edge is clickable.
    **This is a real port UX bug, not an emulator artifact:** on
    hardware, a player tapping NEXT via the bottom-screen pointer hits
    the same overlap.
  - **F4 — clicks do not hit-test at the drawn cursor.** With the drawn
    cursor drag-calibrated and *visibly inside* NEXT's rect
    (`stage3-hold2-big.png`, cursor at virtual ≈(462,459)), repeated
    A_MOUSE1 down events (touch clicks, plus the autonomous ZR stream —
    `IN: ZR down -> key 141` logged again and again) never activated
    NEXT. The same held for a large target (JEDI KNIGHT) in a dedicated
    test (`stage3-mouse1/2`). The evidence is consistent with the UI
    hit-testing against a cursor position the input seam's SE_MOUSE
    deltas never move (the drawn cursor is the seam's own estimate; the
    engine's `uis.cursorX/Y` appears stuck at its initial position,
    ≈(320,240) — dead space in every menu driven). If so, **the touch
    pointer is dead for menu activation on hardware too** — the same
    seam code runs there. This needs a code look before it is called
    either way: does `UI_MouseEvent` actually receive the seam's
    SE_MOUSE events while `keyCatchers` = UI?
- **F5 — one log line claims this stage and is discounted.** The
  bottom-state discriminator printed `JKBTM state=CREATION` once
  (run-2 log line 931) *before any input of the boot* (the first input
  transition in the log is line 1033), and no captured frame ever showed
  the creation screen. Counted as a discriminator misclassification;
  state lines are advisory only. (Creation-screen GL census rects and
  `previewDraws=17` in the frame counters are likewise not visual proof
  and are not counted.)

## Stages 4–5 — Load leg and in-game: NOT EXERCISED

The yavin1 load leg was never started in the emulator, so this gate
collected **no evidence** about it — no FSSLOT sub-band serves, no
MAPGLA serve, no LIGHTMAPDUMP/HUNKCENSUS receipts, no MAP REACHED, no
in-game frames. Combined with the build gate's own record (its arenachurn
twin reached the menu only; the load leg was explicitly not exercised),
**the M5B14 load leg is unproven everywhere**: not in this gate, not in
the build gate, not on hardware. M5B13's hardware death (the 524,333 B
sub-band FILESYS alloc) is answered by B14's design on paper only until
a load actually completes somewhere.

## Environment notes for whoever re-runs this gate (F6)

Azahar input automation on this VM has teeth; all of these bit this run:

- The `.3dsx` direct boot fails (guest spins at PC 0, ~687k unmapped
  accesses). Install the CIA and boot the installed NCCH.
- X-server autorepeat multiplies key holds (one 400 ms hold = five
  DPAD events) and a lost key release latches a key into autonomous
  flapping: with **zero** input for 55 s the guest logged 12 held-mask
  transitions and 6 ZR-down events. `XkbSetAutoRepeatRate` to a 10 s
  delay helped but did not fully cure it; Azahar/Qt appears to re-arm
  repeat settings.
- XTEST key presses are dropped often at the guest's crawl speed
  (roughly one in three). Verify every press by its visible effect;
  the engine log flushes minutes behind real time and cannot be used
  as a per-press receipt.
- The window-id lookup can return Azahar's *Secondary Window*; keys
  sent there go nowhere. Target the main window explicitly.
- Touch clicks only register after the Azahar render window is given
  X input focus (the `xptr`/`xhold` helpers in the run dir handle
  this), and Azahar's touch mapping does **not** line up with the
  presented bottom-screen rectangle — it had to be calibrated against
  the drawn cursor.

## Bottom line for the delivery decision

The menu path renders and reads correctly in Azahar (stages 1–2 PASS),
with the backdrop-noise defect (F1) visible and the bottom UI
unverifiable in the emulator (F2). The gate **cannot be completed**
for stages 3–5 from the emulator seat: the creation advance is blocked
by the port's own input path (F3 pill interception is a genuine bug;
F4 dead mouse hit-testing is strongly evidenced) compounded by
Azahar's hostile key channel (F6). Two honest options:

1. Fix F3/F4 first (both are port bugs by this evidence), then re-run
   this gate — the creation drive, load leg and in-game frames still
   need their visual proof.
2. Or Nate accepts stages 1–2 visual PASS plus a hardware run as the
   creation/load proof for this build, knowing the Azahar gate for
   stages 3–5 remains open.

Either way, M5B14's headline claim — the yavin1 load completing — has
not been seen by anyone's eyes yet, in any environment.
