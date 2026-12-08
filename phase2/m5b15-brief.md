# STAR WARS JEDI KNIGHT — M5B15 brief (20.0.0)

**Status:** build rung. Tag `JK/15`, title `0x0004000004A4C200`,
build number rides the CIA **major** field: **20.0.0**, TMD
parse-back verified from the artifact before delivery, as every
M5 build. Push paths staged, **not pushed**.

**Why this rung exists:** M5B14 was built and gated, and its
Azahar visual gate (`m5b14-azahar-visual-gate.md`) passed stages
1–2 visually, then convicted **two real port input bugs** at
stage 3 (character creation) — not emulator artifacts:

- **F3** — the bottom UI's KEYS pill owns touch tp ∈
  [240,304]×[219,237]; the menu pointer maps touch ×2 to UI
  space, so the pill swallows UI [480,608]×[438,474], covering
  the right ~80% of the creation flow's NEXT rect
  (455..585, 444..468). A calibrated centre click on NEXT
  toggled KEYS instead of advancing.
- **F4** — mouse clicks never hit-test at the drawn cursor:
  cursor verified inside NEXT, repeated A_MOUSE1 events
  logged, zero activation; the same on a large target (JEDI
  KNIGHT). Consistent with the UI cursor never receiving the
  seam's SE_MOUSE deltas — or with the seam's cursor estimate
  having desynced from the engine's (see §0.2).

M5B15 fixes both, investigates F1/F2 from the same gate, and
re-runs the visual gate in full. **Everything else is M5B14
carried unchanged.**

---

## 0. CONCLUSIONS SPENT — M5B15

1. **F3 — pill arbitration, not relocation** (gate F3 +
   the all-menu census run for this brief). The census
   (every clickable itemDef in every shipped `.menu`,
   `m5-15-impl.md` §2) proves relocation cannot satisfy
   "never overlap": in the strip's mapped band (UI
   y 432..480) clickable rects from the datapad, mission-
   select, in-game and frontend menus jointly cover UI
   x 20..640 — the only dead interval is x 0..20 (10 touch
   px); the top band is convicted by character/saber
   menus' real `setupbutton` at (502,16,130,24). So the
   fix is arbitration: **the pill owns no touch hitbox
   outside the KEYS surface**. In non-game states SELECT
   toggles KEYS (`JKBtm_RequestKeysToggle`, called by the
   seam); the pill stays in its A3 slot as the state
   indicator (KEYS/DONE), and its only hitbox is the DONE
   cell inside KEYS, where the menu pointer is not live
   and hitbox == visual bounds exactly. The seam's
   pill-suppression block and the bottom module's
   non-KEYS pill poll are both deleted — every
   bottom-screen tap in a menu state is the game's.
   Cross-port audit of the shared kit slot: recorded in
   the impl doc (Sam: same latent class wherever its
   bottom toggle shares the surface with a ×2-mapped
   pointer; Jak: pill inert on the gk-lite line today —
   class latent, not live).
2. **F4 — the staged anchored tap** (gate F4 + the seam
   trace in `m5-15-impl.md` §1). The engine chain is
   upstream-correct on paper (SE_MOUSE → CL_MouseEvent →
   _UI_MouseEvent → uiDC.cursorx/y → Display_MouseMove
   hover focus; A_MOUSE1 → Menu_HandleKey hit-tests the
   FOCUSED item's rect against uiDC.cursorx/y). Two seam-
   side defects stacked: the touch delta was computed
   from the seam's own cursor estimate, which desyncs
   whenever keyboard focus nav moves the engine cursor
   without the seam (Menu_HandleMouseMove on the focused
   item's corner, ui_shared.cpp); and — the mechanism
   the uiprobe twin convicted — **Sys_QueEvent merges
   consecutive SE_MOUSE events**, so positioning deltas
   queued in one frame fuse into their sum and the
   intended position is never visited (the probe printed
   the fused delta and cursor=(0,0) at click time).
   Fix by construction: a touch-down runs a **staged
   tap, strictly one stage per IN_Frame** — the −4096
   slam (cursor clamps to (0,0); estimate follows to a
   known (0,0)), the exact delta to the touched point,
   A_MOUSE1 down, the up on release — with a
   Com_EventLoop drain between stages, so no two deltas
   can ever fuse and hover focus is applied before the
   click hit-tests. Pad/stick deltas stay relative.
   **Proof instrument (ships, marker-inert):** the
   clicktest driver — with `sdmc:/jka/jk-clicktest`
   present (the etc= A/B marker pattern), the seam fires
   staged taps at NEW (101,224) → NEXT (520,456) ×3 with
   per-step logs, so the gate proves the chain
   end-to-end from logs + frames. No marker on the card.
3. **F1 — backdrop rainbow confetti: the arm-B experiment
   runs in this gate.** The M5B14 gate could not decide
   emulator-vs-real. The standing etc= A/B is the
   designed discriminator and its arm-B boot has never
   flown anywhere; it flies in Azahar in this gate
   programme (marker boot, backdrop frames compared
   against arm A). Whatever it convicts routes per the
   texture decision tree; the codec fix itself is NOT in
   this rung (named held, §2).
4. **F2 — bottom screen pure white in Azahar: two
   readouts decide the seat.** (i) The bottom module's
   draw/transfer counters now ride the periodic `M4
   frames=` line (no clean exit needed — Azahar cannot
   produce one). draws=0 in Azahar convicts the
   dirty-query/hook path; draws>0 with a white screen
   convicts the presentation leg. (ii) A diagnostic twin
   (`btmframe`, -DJK_GATE_BTM_EVERYFRAME on jk_btm.o
   only) forces the hook to draw every frame: if the
   bottom appears, dirty-gated drawing is the Azahar
   interaction; if it stays white, the target's display
   transfer itself never presents in the emulator. The
   twin never ships. If both readouts say the draw path
   is honest and only Azahar's presentation fails, F2 is
   filed emulator-only with that proof; the hardware
   card's H1–H3 photos remain the first real reading.
5. **Carried M5B14, unchanged:** all twelve spends of
   `m5b14-brief.md` §0 (music arena, sub-band floor,
   bottom UI, exit funnel, input G4–G13, save F2/F3,
   the eight instruments, D2/D3, class-81 brackets,
   witness fixes, class 13/MISCMODELS). The only
   M5B14-code changes in this rung are §0.1/§0.2/§0.4
   above plus the per-rung string relabel
   (M5B14→M5B15 log literals, JK/14→JK/15 witness tag by
   derivation) and one Makefile gate knob (JKBTMDEF).

## 1. Gates

- **Build gates (as M5B14, re-run where the tree moved):**
  ship binary boots in its own isolated Azahar dir —
  W31HEAD JK/15, JKBTM init receipt, MUSIC arena init
  receipt, MENU REACHED, zero `Failed to alloc`.
- **THE ship gate — the Azahar visual gate, re-run in
  full on the ship binary** (`m5b15-azahar-visual-gate.md`):
  stage 1 boot → menu legible; stage 2 NEW → difficulty;
  stage 3 creation driven THROUGH NEXT (manual touch by
  the numbers the seam logs, and/or the clicktest drive —
  each stage's frames inspected, not counters); stage 4
  the yavin1 load leg; stage 5 in-game frames. Delivery
  only if the gate clears through stage 5 or names an
  Azahar-unexercisable stage with its exact reason.
- **F1/F2 experiments** run as separate boots in the same
  programme (arm-B marker; btmframe twin) and are filed
  in the gate doc, not the ship verdict.

## 2. HELD — named, with reasons

- **The texture branch work (decision tree (a)/(b)/(c))** —
  routed by the arm-B result in §0.3; a codec fix is a
  rung of its own behind the known-answer gate, not a
  passenger on an input rung.
- **Everything in `m5b14-brief.md` §6** — unchanged
  (stereo/aspect = Nate's #40; sub-band arena, hunk
  growth, MAPGLA comfort = their named triggers; the
  desktop-save fixture load rides the first MAP REACHED
  card).
- **The shared bottom-ui kit slot (programme-support)**
  — the kit doc still specifies the live pill in the
  strip slot; M5B15 records the deviation + audit in the
  impl doc. Amending the kit is the programme's call,
  not this rung's edit.

*Sources: `m5b14-azahar-visual-gate.md` (F1–F6),
`m5b14-brief.md`, `m5-14-impl.md`, `bottom-ui-kit.md`
§3 (the slot audited), the shipped `.menu` census
(`m5-15-impl.md` §2).*
