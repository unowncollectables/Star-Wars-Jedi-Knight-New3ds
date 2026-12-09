# STAR WARS JEDI KNIGHT — M5B21 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B21.cia`, CIA **26.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 26624 = 26.0.0; parser validated against
the M5B19 CIA first), SHA1
`7861c85d077d5a3a8bd0dd9bb039c9bc576a7266`.
M5B21 = M5B19 whole + Claude's MODELDUMP
(PR #1, head e5ad3fff; design record
`phase2/modeldump-before-load.md`), built as-is
with his `phase2/build-m5-21.sh`. The gate is
additive reporting (Nate's word): it changed no
code and held no delivery.

**Gate target — the audit question, answered for
the M5 lineage:** the harness
(`scratch/azahar-m5b21-visual/gate.sh` + `drv.sh`,
the M5 visual-gate harness carried per-rung since
M5B15, adapted only for run dir / CIA / log name)
**installs the CIA into Azahar's emulated SD and
boots the installed title**
(`…/title/00040000/04a4c200/content/4e4c0ca4.app`).
It does **not** boot the .3dsx. (The .3dsx boot in
`scratch/azahar-jk.sh` is the Build-15-era harness,
not the M5 gate.) M5B19's run records the same
installed-.app boot in its `app-path.txt`. No
.3dsx memory asterisk attaches to this gate.

**Path driven (one run):** boot → NEW → difficulty
→ creation (completes, presents) → saber screen →
BEGIN GAME → yavin1 load. Real user path, touch
driven, calibrated in-run against the engine's TAP
receipts (UI = 2×root − (960,956), reproduced
exactly; NEW=(120,224), NEXT/BEGIN=(522,456) — the
same receipt-verified targets as M5B19), no
auto-launch. Evidence:
`phase2/scratch/azahar-m5b21-visual/evidence-20261208-234704/`
(stage frames + `run1-ship-m5b21.log` +
`run1-ship-m5b21-witness.log`).

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Frame `stage1-menu.png`: logo + NEW/LOAD/CONTROLS/SETUP/EXIT legible, backdrop the clean dark-blue panel art — **no confetti** (the ETC1 PACK-PIXIDX fix holding). White emblem and white bottom screen = the decided F2-family emulator seats. |
| 2 — difficulty | **PASS** | Frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible; the standing white band identical to the M5B17–B19 stage-2 frames. |
| 3 — creation | **PASS** | Frames `stage3-creation.png` + `stage4-saber.png`: CHARACTER CREATION presents (SPECIES Twi'lek Female, COLOR swatches, APPEARANCE HEAD/LEGS), then LIGHTSABER CREATION (Standard Saber, HILT Arbiter, BLADE COLOR, COMBAT STYLE: MEDIUM, BEGIN GAME). **No 225,963 B death** — creation completes, as it has since M5B17. |
| 4 — the load | **FAIL** | MODELDUMP fired and the load travelled past every M5B17–B19 death point, then died on a **new** request — certificate below. |
| 5 — in-game | **UNREACHED** | The load never completed. **MAP REACHED remains absent in Azahar.** |

## Stage 4 — the run, receipt by receipt

BEGIN GAME → `Server: yavin1`. First receipt, the
build's whole point:

- `JK MODELDUMP map=yavin1 prev=(menu) models=9
  bytes before=19848006 after=0 freed=19848006` —
  the model cache dropped at LevelLoadBegin,
  **freed=19,848,006 B**, byte-identical to
  Claude's M5B20 receipt, now on the M5B19 base.
- Boundary census at the first BSP-class claim:
  arena=85,020,672 **uordblks=75,604,080
  fordblks=9,416,592** — against M5B19's census at
  the same point (uordblks=83,702,816,
  fordblks=1,358,816): ~8.1 MB less used, ~8.06 MB
  more free. (The rest of the 19.8 MB shows up as
  arena not yet grown: 85.02 MB here vs the load
  later reaching 100.58 MB.)
- `BOUNDARY RESET workspace arena backing released
  (5242880 bytes, livepayload=0, one free block)` —
  the corrected scope, the run's only release line;
  post-reset fordblks 9,416,592 → **14,659,480**.
- `BSPSLOT claim-sized carve taken for claim
  size=8153500` → `init OK backing=8388608` →
  served the CM disk image → released → backing
  returned. **The M5B18 fix Claude's M5B20 test
  lacked is present and exercised.**
- BIGSLOT served the 11,802,401 B band-class
  FILESYS read (the BSP). The load then travelled
  where no M5B17+ load has been in this gate:
  **MAPGLA served** (held=2,178,413) and
  **IMAGESLOT reached 55 serves** before the end.
  M5B19 died at the CM stage, before either.

## The death certificate

`Z_Malloc(): Failed to alloc 1303181 bytes
(TAG_FILESYS)` — a **new request**: M5B17, M5B18
and M5B19 all died on the identical 65,581 B
request; this build died on a 1,303,181 B request,
much deeper into the load. Census printed
immediately before the failure:

- arena=**100,581,376** (extent ceiling
  100,630,528), uordblks=78,844,472,
  **fordblks=21,736,904 in 9,240 blocks** — 21.7 MB
  free with no 1.3 MB contiguous span. The same
  contiguity disease, at a new address.
- Every container healthy at death: BSPSLOT
  returned (serves=1, busyfallbacks=0), BIGSLOT
  held 11,802,401, MAPGLA held, FSSLOT serves=34,
  IMAGESLOT serves=55, workspace and PNG arenas
  fully free, hunk region 12,371,168 B free in one
  block, music arena untouched, LINEAR
  free=11,782,144.
- Exit via the game's own `Sys_Error`; the Witness
  streamed to a clean **W31END** (net=0/817);
  Azahar returned to its title list (frame
  `stage5-death.png`). No emulator fault, no park.

## Claude's falsifier, read plainly

His design record names the proposal wrong if the
MODELDUMP line prints freed ≥ 20 MB and yavin1
still dies on a TAG_FILESYS request with the arena
at its ceiling. The line printed **19,848,006** —
151,994 B under his 20 MB line — and the load
still died TAG_FILESYS at the ceiling, on a
different request much deeper in. The letter of
the falsifier is not met; its shape is. The margin
bought distance (past CM, past MAPGLA, 55 image
serves, a 21.7 MB-free death instead of a 4.1 MB
one), not arrival. Per his record, the extent
re-price is the named next structural step. That
argument belongs to Claude's lane; this gate only
reports.

## Caveats

- Azahar speed read 27–34% during the menu stages
  this run (M5B19's run read 53–99%). The death is
  an accounting fact, not a timing one.
- This gate is Azahar. No M5B17+ build has run on
  hardware; the structural case's hardware
  diagnostic (M5B19 gate doc, closing item 1)
  remains Nate's call, and M5B21's hardware run is
  the same question with a better starting margin.
