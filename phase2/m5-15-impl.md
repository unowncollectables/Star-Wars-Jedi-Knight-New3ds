# STAR WARS JEDI KNIGHT — M5B15 implementation record

Brief: `m5b15-brief.md`. Predecessor: M5B14 (`m5-14-impl.md`),
whose twelve spends are carried unchanged. This doc records
what M5B15 changed and what the evidence showed.

## 1. F4 — the seam trace (gate finding F4)

Gate facts (M5B14, `m5b14-azahar-visual-gate.md`): a calibrated
touch click whose drawn cursor sat inside NEXT's rect produced
no activation; A_MOUSE1 events were logged repeatedly (ZR
stream + touch clicks); a large target (JEDI KNIGHT) also
refused. Menu data (extracted from the retail pk3s): the
newgame menu is full-screen; NEXT = rect (455,444,130,24),
centre (520,456); main-menu NEW = (36,212,130,24), centre
(101,224).

Engine chain (upstream OpenJK, symlinked unmodified into the
build; the vendored `common.cpp`/`cl_main.cpp`/`cl_cgame.cpp`
diffs are instrumentation only): `SE_MOUSE` → `Com_EventLoop` →
`CL_MouseEvent` → `_UI_MouseEvent(dx,dy)` when KEYCATCH_UI is
set (proven set by the gate's working keyboard navigation) →
`uiDC.cursorx/cursory` updated and clamped to 640×480 →
`Display_MouseMove` → hover sets focus. A_MOUSE1 (key 141) →
`CL_KeyEvent` → `CL_KeyDownEvent` → `_UI_KeyEvent` →
`Menu_HandleKey`: OOB check against the (full-screen) menu
rect, then the **focused** item is hit-tested —
`Item_HandleKey` returns qfalse for ITEM_TYPE_BUTTON and the
default A_MOUSE1 case fires `Item_Action` only if
`Rect_ContainsPoint(focused rect, uiDC.cursorx, uiDC.cursory)`.
The drawn cursor IS the DC cursor (`UI_DrawHandlePic` at
`uiDC.cursorx/cursory`; hit point = the sprite's top-left
corner — the gate crew aimed by the sprite's visual centre, a
contributing aim error in the emulator only).

The seam defect, as first read: touch absolute positioning
computed its delta from the seam's own estimate of the engine
cursor, but the engine cursor also moves **without the seam**
— keyboard focus navigation calls `Menu_HandleMouseMove(menu,
item->rect.x + 1, item->rect.y + 1)` (ui_shared.cpp), parking
the DC cursor at the focused item's corner. The seam never
learns this, so after D-pad navigation the estimate was stale
and clicks landed off-target. That desync is real — but the
uiprobe twin (a gate-only variant printing inside
`_UI_MouseEvent`/`_UI_KeyEvent`) convicted a sharper,
sufficient mechanism underneath it.

**The convicted mechanism — `Sys_QueEvent`'s SE_MOUSE merge.**
Upstream `shared/sys/sys_event.cpp` (the build's copy is
byte-identical): a newly queued SE_MOUSE event folds into the
previous event when that is also SE_MOUSE — accumulated if
still queued, *replacing* it (and re-queueing it) if already
drained. Two deltas queued in one frame therefore fuse into
their sum and the intermediate position is never visited. The
first M5B15 cut of the staged tap queued its slam in
`IN_TapBegin` and its target delta in `IN_TapService` — the
same `IN_Frame` — and the probe caught it red-handed
(`m5b15-azahar-visual-gate.md`): the UI received one merged
delta `d=(-3576,-3640)` (= −4096+520, −4096+456); at the
A_MOUSE1 down, `cursor=(0,0)` against the focused item
(medbut, rect (225,243,190,40)) — a guaranteed miss. The same
merge explains M5B14's total click death without any desync:
a touch positioning delta queued in a frame with any other
seam mouse emission fuses with it and the cursor lands off
the touched point.

**Fix (seam, `sys_3ds_input.cpp`): the staged anchored tap,
strictly one stage per `IN_Frame`.** Touch-down records the
target and queues **nothing**; each following `IN_Frame`
queues exactly one stage, and `Com_Frame`'s strict
`IN_Frame → Com_EventLoop` alternation drains it before the
next stage queues: (1) a −4096,−4096 slam delta — the engine
cursor clamps to (0,0) from anywhere, killing both the
desync and any unknown start; the estimate follows to the
same known (0,0); (2) the exact delta to the touched point
(its drain applies hover focus via Display_MouseMove before
the click); (3) A_MOUSE1 down; (4) the up, on the finger's
release or tap completion. Drag after the click is relative
deltas as before. Pad/stick menu deltas unchanged (relative;
never trusted the estimate). `IN_ReleaseM5B14State` resets
the tap state; its existing A_MOUSE1-up covers a landed
click. Residual exposure, named: a stick delta queued in the
same frame as a tap stage would still fuse with it — the
stages assume no concurrent stick deflection mid-tap.

**Proof driver (ships, marker-inert):** `IN_ClicktestService`
— armed by `sdmc:/jka/jk-clicktest` at `IN_Init` (the etc=
A/B marker pattern). While the bottom state is MENU or
CREATION it fires staged taps at frames 600 → (101,224),
1200 → (520,456), 1800 → (520,456), 2400 → (520,456);
disarms on LOADING/INGAME. Log lines `M5B15 CLICKTEST …` /
`M5B15 IN TAP …` record each stage and the estimate.

## 2. F3 — the pill census and the arbitration fix

Gate fact: the pill's touch zone tp ∈ [240,304]×[219,237]
maps (×2) to UI [480,608]×[438,474], covering the right ~80%
of NEXT (455..585, 444..468); a centre click toggled KEYS.

Census (all clickable itemDefs — has `action` or
`mouseEnter`/`mouseExit`, not `decoration` — in every shipped
`ui/*.menu`, computed for this rung): in the strip's mapped
band (UI y 432..480), clickable rects cover **UI x 20..640
continuously** (datapad tabs from x=20; frontend bottoms;
mission-select items to x=594/620/702). The only dead
interval is x 0..20 → a 10-px touch sliver. The top band is
also convicted: character/saber menus carry a real
`setupbutton` at (502,16,130,24). **No relocation or shrink
inside the strip can satisfy "never overlap" across all
menus** — the task's relocation wording and bottom-ui spec
§4 / build-order A3's function assignment are therefore
deviated from, with this census as the justification, and
the deviation is recorded here and in the brief.

**Fix — arbitration, not geometry.** The pill's geometry is
unchanged (A3 slot, drawn identically); it is now a pure
state **indicator** (KEYS / DONE). Changes:

- Seam: the entire pill-ownership block (suppression of the
  pointer tap inside the pill rect) is **deleted** — every
  bottom-screen tap in a menu state is the game's pointer.
- Seam: **SELECT in non-game states toggles the KEYS
  surface** via the new `JKBtm_RequestKeysToggle()` (new
  first-fire slot; in-game SELECT quicksave/quickload
  untouched).
- Bottom module: `PollTouch`'s non-KEYS pill-toggle branch
  is deleted — in non-KEYS states the module hit-tests
  nothing. KEYS-state hit-testing is unchanged, including
  the InPill DONE cell — the one place hitbox == visual
  bounds with no game control beneath, because the pointer
  is not live in KEYS.
- `JKBtm_RequestKeysToggle()`: pill state → remember the
  current state and go KEYS; KEYS → return to it; no-op
  pre-init, on failure, and in LOADING/INGAME (the game
  owns SELECT there).

**Cross-port audit of the shared kit slot** (bottom-ui kit
§3, x 240..304 / y 219..237, ×2-mapped pointer surfaces):

- **JK (this port):** convicted by the gate; fixed by
  arbitration above. JK's other touch elements audited:
  the INGAME quick grid and the KEYS keyboard are clean
  for this class — the menu pointer is not live in those
  states (grid: `bInGame` + INGAME state only; KEYS: the
  seam does not consume touch, the surface is the port's
  own).
- **Sam:** the same kit slot carries a live KEYS toggle on
  a ×2-mapped pointer surface (menu + TouchKB) — **the
  same latent class**. Sam's menu hit rects were not
  censused here; the recommendation stands for Sam's next
  rung: apply the same arbitration (indicator + a
  non-pointer toggle) rather than relocating.
- **Jak:** the pill is inert/reserved on the gk-lite line
  today — class **absent**; latent if a KEYS surface ever
  lands in the kit slot there.

## 3. F1 / F2 — instruments added

- F1: no code change. The etc= arm-B marker boot runs in
  the gate programme as the designed discriminator.
- F2: (i) `JKBtm_Stats` draws/transfers now ride the
  periodic `M4 frames=` line in `client_boot.cpp`
  (`btmDraws=` / `btmTransfers=`) — readable without a
  clean exit, which Azahar cannot produce. (ii) The
  `btmframe` diagnostic twin: `-DJK_GATE_BTM_EVERYFRAME`
  on `jk_btm.o` only (Makefile knob `JKBTMDEF`), making
  `JKBtm_TransferDirty` always true and lifting the
  not-dirty early return + the LOADING draw coalescing.
  Diagnostic only; never the ship build.

## 4. Relabel

Per-rung convention: log literals M5B14→M5B15 — 47 literals
in the first pass, plus a residue of 75 caught by the gate
itself (the first ship build's container receipts still
printed M5B14: the `z_memman_pc.cpp` / `files.cpp` serve and
init lines and mid-string forms in four platform files).
The completed pass is quote-aware (string literals only;
historical comment citations of M5B14 preserved) and the
tree now contains **zero** M5B14 string literals. The
witness tag derives from BUILD_TAG ("M5B15" → "JK/15") by
its parser, verified in the gate boot's W31HEAD line
(`JK/15 W31HEAD … build=JKA3DS-M5B15`).

## 5. Gate tooling built for this rung

- **`uiprobe` twin** (TAG M5B15U, `-DJK_GATE_UIPROBE` on
  `ui_main.o` only, Makefile knob JKUIDEF): prints inside
  `_UI_MouseEvent` (large deltas: the delivered delta, the
  resulting cursor, the focused menu/item after hover) and
  `_UI_KeyEvent` (A_MOUSE1/A_ENTER: cursor + focus before
  `Menu_HandleKey`, focused menu after). The prints
  convicted the F4 merge (§1). Diagnostic only.
  `ui_main.cpp` was a symlink into the OpenJK checkout; it
  is now a real vendored copy in the m4 tree (byte-identical
  to upstream plus the `#ifdef` probe), and the upstream
  checkout was restored clean the same hour.
- **`btmframe` twin** (TAG M5B15F): §3.
- Gate harness: `scratch/azahar-m5b15-visual/` (gate.sh +
  drv.sh; Xvfb + installed-CIA boot, per F6's lessons —
  main window only, every press verified by visible
  effect, touch calibrated against the seam's own TAP log
  lines: window (600,598)→UI (240,240), (740,706)→UI
  (520,456), (640,586)→UI (320,216), i.e. tp = (winx−480,
  winy−478) at 1:1).

## 6. Gate results

Full record: `m5b15-azahar-visual-gate.md`. Summary:

- **Stage 1 PASS** (menu legible), **stage 2 PASS**
  (difficulty legible; reached by key and by touch).
- **F4 fix PROVEN on the ship binary:** clicktest taps
  drove NEW → difficulty → NEXT → creation asset stream;
  a manual tap on NEXT did the same. Two consecutive
  touch-activated transitions — the chain no previous rung
  produced once.
- **F3 fix PROVEN on the ship binary:** SELECT toggles
  KEYS both ways (state lines); a tap at the centre of
  the old pill hitbox (tp (272,228) → UI (544,456)) is
  the game's pointer now — no KEYS toggle, creation
  transition instead.
- **Stage 3 does not complete:** the creation load dies
  deterministically (3 reproductions) at
  `Z_Malloc(): Failed to alloc 225963 bytes (TAG_FILESYS)`
  with `LINEAR free=2176` at shutdown. Post-carve linear
  free is 11,363,328 B; the FSSLOT served once while
  43.7 MB of FILESYS reads took fallback routes. Not
  proven emulator-only — M5B13 completed creation on
  hardware with ≈24 MB post-carve free, and M5B14's
  music carve halved that headroom unmeasured. Stages
  4–5 not exercised. **The build is HELD** (no test
  card); the routed next step is a layout/container lane
  (FSSLOT band service and/or music-arena re-pricing
  against the creation leg), then a re-gate.
- **F1:** still open; the arm-B discriminator died at
  the same wall before it could discriminate.
- **F2: DECIDED emulator-only.** Bottom draws/transfers
  proven live in Azahar (`btmDraws=9 btmTransfers=9` at
  the menu, firing on state changes), and the btmframe
  twin — bottom drawn + transferred every frame
  (101,213/101,213) — still shows a pure-white bottom
  screen while the top target presents correctly in the
  same emulator. The seat is Azahar's presentation of
  the bottom target; the draw path and cadence are
  acquitted. First real reading remains the hardware
  card's H1–H3 photos on the next delivered build.
