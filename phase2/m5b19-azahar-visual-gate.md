# STAR WARS JEDI KNIGHT — M5B19 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B19.cia`, CIA **24.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 24576 = 24.0.0), SHA1
`693884caa5c4d9a27d2415b2b9c643c14db96f75`.
**Host gate:** ARENACHURN twin
(`builds/jka3ds-M5B19G.cia`) RESULT PASS, legs 0–7,
fails=0 skips=0 (leg 7 claim ladder unchanged:
take1=8388608 take2=18087936 take3=1835008
busyadded=1; the reset inside the leg released
the workspace backing only).
**Path driven (one run):** boot → NEW → difficulty
→ creation (completes, presents) → saber screen →
BEGIN GAME → yavin1 load. Real user path, touch
driven (calibrated in-run against the engine's TAP
receipts: UI = 2×root − (960,956); probe, NEW,
NEXT, BEGIN targets all receipt-verified), no
auto-launch. JK gated last in the standing
priority (Jak > Sam > JK); the display was free
when this gate ran.
**Runs:** one. The run produced a complete,
deterministic death certificate — the same
request, the same extent ceiling, for the third
consecutive build — not a park, not an environment
event (emulator speed 53–99%, the Witness streamed
to a clean W31END). M5B18's §1 was convicted on a
single run by the same standard; a second run of
an accounting fact adds nothing. The park-class
rule did not trigger: no wedge occurred.

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Frame `stage1-menu.png`: logo + NEW/LOAD/CONTROLS/SETUP/EXIT legible, backdrop the clean dark-blue panel art — **no confetti** (the ETC1 PACK-PIXIDX fix holding). Emblem white and bottom screen white = the decided F2-family emulator seats. |
| 2 — difficulty | **PASS** | Frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible; the standing white band identical to M5B17's stage-2 frame of the same screen. Touch chain receipt-verified end to end (F3/F4 re-exercised). |
| 3 — creation | **PASS** | Frame `stage3-creation.png`: CHARACTER CREATION presents (SPECIES Twi'lek Female, COLOR swatches, APPEARANCE HEAD/LEGS, BACK/EXIT/NEXT), JKBTM state=CREATION, SKINFRAME stream clean, PREVIEWDRAW live past #54000. **No 225,963 B death** — the deferral + claim work carried the leg. Saber screen followed (frame `stage4-saber.png`: LIGHTSABER CREATION, Standard Saber, HILT Arbiter, BLADE COLOR, COMBAT STYLE: MEDIUM, BEGIN GAME — all legible). |
| 4 — the load | **FAIL** | The corrected scope fired exactly as designed; the load still died at the extent ceiling — certificate below. |
| 5 — in-game | **UNREACHED** | The load never completed. |

## Stage 4 — the run, receipt by receipt

BEGIN GAME → `Server: yavin1`. At the first
BSP-class claim the boundary census printed
(mallinfo arena=85,061,632 uordblks=83,702,816
fordblks=1,358,816 — M5B18 run 1's census shape),
then the reset fired **in its corrected scope**:

- `BOUNDARY RESET workspace arena backing
  released (5242880 bytes, livepayload=0, one
  free block)` — the run's ONLY release line.
- Post-reset mallinfo: fordblks 1,358,816 →
  **6,601,704** (one arena's worth, not two;
  M5B18's two-arena runs read 11,741,344).
- `BSPSLOT claim-sized carve taken … size=8153500`
  → `init OK backing=8388608` → LOAD STARTED.
- At CM's release: `BSPSLOT backing returned to
  the pool (8388608 bytes)` — return-at-release
  in the real load, as designed.
- **`png arena init FAILED`: 0 occurrences in
  the entire run.** PNG kept its backing and
  served the whole load (its census family is
  the one that grew to the 2,099,200 B peak in
  M5B18's run 1 — the demand that convicted the
  old scope is the demand this scope protects).

The load then streamed deep — 2,474 textures
built, FSSLOT serves 53 with zero busy fallbacks,
IMAGESLOT 92 serves, MAPGLA serving the yavin1
GLA, BIGSLOT holding the 11,802,401 B GLA — and
died at line 4591:

**`Z_Malloc(): Failed to alloc 65581 bytes
(TAG_FILESYS)`** — M5B17's exact request, M5B18
run 1's exact request. Death certificate:
`M5ZMALLINFO arena=100630528 uordblks=96519712
fordblks=4110816 ordblks=7833` — the arena at
its ceiling (100,630,528, as in run 1), 96.5 MB
in use, the remaining 4,110,816 B free shredded
across 7,833 blocks. Every container reads
healthy at the death (FSSLOT free serves=53
structbypass=2; IMAGESLOT free serves=92;
BIGSLOT/MAPGLA held). `LINEAR free=1792` with
repeated `C3D_TexInit failed` lines is Azahar's
RGBA8 inflation exhausting the linear heap —
named as the emulator's own per standing
doctrine; the process-heap death stands in the
faithful budget and is filed as the build's.
Clean Sys_Error exit; W31END streamed;
`EXIT clean`.

## What this gate proves and does not prove

PROVEN:
- **The corrected scope is the right scope.**
  Every receipt it was priced to produce fired:
  workspace-only release, the one-arena
  post-reset fordblks, PNG silent and serving
  all load (zero re-carve failures — against
  M5B18 run 3's death ON the PNG claim). The
  M5B18 conviction is fully answered.
- **The totals question is ANSWERED — no.**
  M5B18 left it open (run 2 parked at its
  doorstep, run 3 died earlier on the PNG
  scope). This run carried a correctly-scoped
  §2 through the death point: the returned
  +13,631,488 B in two large blocks was real
  and was ABSORBED — the load grew the arena
  from 85,061,632 at the boundary to the
  100,630,528 ceiling, spending the returns
  and 15.57 MB of fresh extent besides, and
  still arrived at the same 65,581 B request
  with 4.11 MB free in 7,833 fragments. The
  boundary has nothing left to give: every
  return the programme has (claim-sized take,
  workspace release, slot return-at-release)
  fired in this single run.
- Everything carried still holds: stages 1–3,
  ETC1 cleanliness, the FSSLOT bracket, the
  claim-sized take at BEGIN, creation carried.

CONVICTED:
- **The 96 MiB extent itself, in Azahar.** Three
  consecutive builds (M5B17 on fallback routes,
  M5B18 §1-only, M5B19 with the full corrected
  boundary) died at the identical 65,581 B
  request with the arena pinned at 100,630,528.
  The load leg's appetite inside this emulator
  exceeds the binary's declared process extent
  by more than any boundary mechanism can
  return. Per the brief's stop rule, this rung
  does not iterate; the case goes structural
  (closing section).

UNANSWERED:
- The hardware read (below — it is now the
  sharpest open question in the programme).

## Verdict

**GATE FAIL — stage 4. M5B19 is HELD. No test
card, no delivery**, per the standing rule
(deliver only on a full gate pass). MAP REACHED:
absent — the twelfth asking goes to whatever
answers the closing section.

## Closing section — the structural case

The wall is no longer a mechanism; it is a
number. The yavin1 load leg, as Azahar executes
it, needs more than the 96 MiB process extent
the binary declares (uordblks at death
96,519,712 of a 100,663,296 B extent; the arena
can grow no further, and its last 4.11 MB is
dust). Two structural answers exist. Neither is
a rung-sized patch; both are named here with
their prices, in the order the evidence ranks
them.

**1. The hardware read — take it before
re-pricing anything.** This gate's death is
real, but it is an AZAHAR death, and the
emulator's load-leg appetite is convicted
inflated: 2,474 textures with RGBA8 fallbacks
staging through process-side buffers, the
linear heap exhausted at 1,792 B free — while
on hardware the same textures are ETC-sized
and the linear model reads entirely different.
The precedent is direct and recent: M5B13's
line reached FURTHER on Nate's hardware with
this same 96 MiB extent (creation completed
there with ≈24 MB of post-carve linear free;
Azahar's equivalent reading in M5B15 was a
2,176 B death), and the M5B17 gate already
recorded Azahar's process numbers as
texture-path-inflated rather than faithful.
Whether yavin1 loads inside this extent on
the real device is genuinely unsettled — no
build in the M5B17–B19 line has ever been run
on hardware. The cost of the read is one
diagnostic run of a gate-failed build (the
Sam programme's B40/B41 precedent: Nate's
explicit call, his eyes as the instrument).
If the load completes on hardware, the extent
was never the wall — Azahar's texture path
was, and the gate standard gains a priced
emulator-divergence entry for this leg. If it
dies on hardware at the same request, the
extent case below is convicted in both
environments and the re-price proceeds on
facts, not on an emulator's appetite.

**2. The extent re-price — if the hardware
read convicts the extent, re-price it as a
structural change, with its own brief.** The
process heap is the binary's own declaration
(main=96 MiB; the exit COMMIT read 185,843,712
B = 177.2 MiB with linear=48 MiB declared
alongside). Raising main is not a define tweak
to smuggle into a rung: it re-prices the split
against the linear heap and against the
title's total memory grant on the New 3DS,
and it invalidates the layout every container
price since M5B13 was measured against — the
campaign table, the music funding, the
container census all re-derive from the new
extent. The measured ask, from this run: the
load died needing a 65,581 B contiguous span
with 4.11 MB shredded free, mid-load (FSSLOT
53 serves in) — the honest re-price starts
from the death's uordblks (96,519,712) plus
the load's remaining appetite past the death
point, which no run has yet measured because
no run has passed it. That measurement is
itself part of the structural brief (a
deliberately over-extent diagnostic build in
the emulator can take it, at whatever extent
the host allows, purely to price the real
one). The hunk's campaign growth (taspir2,
priced 18–22 MiB) then re-prices inside the
same brief — it was always the same wall,
one map later.

**What does NOT follow from this gate:** any
further boundary, container, or scope
iteration inside the 96 MiB extent. That space
is exhausted — three builds, three mechanisms,
one identical death certificate. The next JK
build is either a hardware-read diagnostic or
an extent re-price, and choosing between them
is a decision above this rung.

## Unproven residue (carried, per the gate standard)

- MAP REACHED / stage 5: never observed on any
  M5-rung build in Azahar.
- The hardware read of the load leg (closing
  section, item 1).
- The load's appetite past the 65,581 B death
  point: unmeasured in any environment.
- Campaign claims above yavin1 (taspir2's
  18,087,936 B take) are twin-proven only
  (ARENACHURN leg 7), never gate-driven.
- Music in-game, save/load, the Witness's UDP
  discovery (W31HEAD fired on core 2; discovery
  itself remains the standing never-fired item —
  this run's W31END reads discrx=0).

## Evidence

- Run 1 (ship, full manual drive):
  `phase2/scratch/azahar-m5b19-visual/
  evidence-20261208-181509/` — frames
  `stage1-menu.png`, `stage2-difficulty.png`,
  `stage3-creation.png`, `stage4-saber.png`
  (+ `stage1-after-probes.png`, the calibration
  probes) and `run1-ship-m5b19.log` +
  `run1-ship-m5b19-witness.log` preserved in
  full (death certificate at log lines
  4563/4591).
- Twin: `…/evidence-arenachurn-twin/
  arenachurn-twin-m5b19g.log` (RESULT PASS,
  legs 0–7) + `m5b19g-witness.log`.
- Brief: `phase2/m5b19-brief.md`. Impl:
  `phase2/m5-19-impl.md`.
