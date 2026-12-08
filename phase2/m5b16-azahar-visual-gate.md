# JK M5B16 — Azahar visual gate (FULL gate, stages 1–5)

*Run Dec 8, 2026, plain Azahar 2127.0.1, installed-CIA boot only,
isolated harness `phase2/scratch/azahar-m5b16-visual/` (display :97).
Ship binary: `builds/jka3ds-M5B16.cia`, SHA1
96c401d814dc1e47599f941fb6b8ac603f9ba743, TMD parsed back from the
shipped CIA before the gate: title 0x0004000004A4C200, version
21504 = **21.0.0**. Gate priority note: mid-gate, Nate's standing
order (Dec 8 — Jak, then Sam, then JK) arrived; the arm-B boot then
in flight was the only Azahar on the box, its discriminating frame
was taken, and the emulator was yielded immediately after. The
clicktest-marker re-proof run was NOT flown (see Stage 2/3 note);
no other gate time was consumed.*

## Verdict: GATE FAILS AT STAGE 3 — M5B16 HELD, NOT DELIVERED

The lane's own fix is convicted-good and is NOT the failure: the
FSSLOT served the creation stream 20/20 with zero busy fallbacks.
The wall behind it is now named exactly (below). Stages 4–5 were
never reached; MAP REACHED remains absent (tenth asking stands on
the next card).

## Stage verdicts

**Stage 1 — boot → menu: PASS.** W31HEAD JK/16, JKBTM init
receipt, `MUSIC arena init OK backing=12582912` with the carve
ladder (free before=23946240 after=11363328), MENU REACHED.
Frame `evidence-20261208-074444/stage1-menu.png` inspected: logo
and NEW / LOAD / CONTROLS / SETUP legible. Bottom screen pure
white (F2, decided emulator-only with proof in the M5B15 gate —
not re-litigated).

**Stage 2 — menu → difficulty: PASS.** Touch tap on NEW (TAP
receipts at UI (100,224)) → difficulty frame
`stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN / JEDI /
JEDI KNIGHT / JEDI MASTER, BACK / EXIT / NEXT all legible. (The
keyboard A-press did not take in this harness; the touch route —
the F3/F4 path itself — drove every transition of this gate,
which re-exercises those fixes end-to-end on this binary: TAP
anchor/delta/click receipts at NEW and at NEXT, difficulty
reached, creation state entered. The clicktest-marker variant of
the same proof was deferred under the Dec 8 gate-priority order;
the manual drive is the same code path with the same receipts.)

**Stage 3 — creation THROUGH the load: FAIL — the wall, moved
and renamed.** NEXT tap → the creation stream ran deeper than any
prior build: the full charmenu set served from FSSLOT
(charmenu_bottom, sabermenu_box, jedi_tf/face.png — face.png was
M5B15's last successful read), `JKBTM state=CREATION` printed —
then the identical death: `Z_Malloc(): Failed to alloc 225963
bytes (TAG_FILESYS)`, clean Sys_Error exit (final frame is
Azahar's title list; the creation screen never stabilised for a
capture). Death certificate, this run:

- `M5ZMALLINFO arena=100544512 uordblks=99239816 fordblks=1304696
  ordblks=2602` — the process heap is 98.7% consumed; the 225,963 B
  request found no contiguous room.
- `FSSLOT size=5242880 state=free held=0 serves=20 busyfallbacks=0
  pinfallbacks=6 peakpayload=4194349 structbypass=2` — the
  container did its entire job and was FREE at the death. Zero
  FS-arena misses. The routing fix is complete; nothing rode libc
  that a container owns.
- BIGSLOT held=11802401 (serves=1, container-served), HUNKREGION
  live=2924926, MUSIC arena livepayload=0, IMAGESLOT serves=19
  free. LINEAR free=1152 — linear also exhausted (2,144 textures
  by the death, Azahar RGBA8-inflated; the linear reading prices
  nothing, per the standing emulator caveat).

**Why this is a build failure and not an Azahar-unexercisable
stage:** the process heap is binary-declared (COMMIT: heaps
declared main=96 MiB linear=48 MiB) and emulator-faithful — the
RGBA8 inflation that disqualifies Azahar's *linear* numbers does
not touch the process heap. The hardware control is explained,
not contradicted: M5B13 completed creation on hardware with a
process carve total ≈10.5 MB smaller (the M5B14 workspace + PNG
decode arenas, 5,242,880 B each, did not exist in its layout);
M5B14 never reached creation anywhere; M5B15 (×3) and M5B16 (×1)
die at the identical request with uordblks ≈99.2–99.4 MB. The
creation leg's process appetite plus the 60,817,408 B carve set
exceeds the 96 MiB main heap by ≈1.3 MB at this point in the
stream.

**The named next rung (NOT in M5B16 — a new build decision):**
the death-time stats name the candidate directly — **BSPSLOT
size=18874368 serves=0 at the death**: the 18.9 MB BSP container
is carved at init but its first possible serve is the map load,
strictly after creation. Deferring the BSPSLOT carve until first
use (the eager-carve discipline inverted for a container whose
first use is provably late) frees 18,874,368 B of process heap
across the whole menu/creation leg — 14× the measured shortfall.
Alternatives for the same lane: shrink the workspace/PNG arenas
against their measured peaks (workspace peakpayload=524288, png
peakpayload=1050624 at the death snapshot — both arenas are
5,242,880 B; a census-priced shrink frees ≈8 MB), or a zone-size
re-price. The BSPSLOT deferral is the largest, cleanest, and
doctrine-shaped (carve at first use when first use is late).

**Stages 4–5 — NOT REACHED** (creation load is their
predecessor). No frames exist; none are claimed.

## F1 — the backdrop discriminator: DISCRIMINATED AT LAST

Arm B flew as a dedicated menu soak on the ship binary
(`evidence-20261208-075502/`): the log names the arm before any
texture verdict — `jkaGL M5B16 ETCAB arm=B (bypass: mipmapped
RGBA8 textures build uncompressed RGBA8)`, 57 textures built
fmt=RGBA8, 0 built fmt=ETC1. Frame `stage1-menu-armB.png` against
run 1's arm-A `stage1-menu.png`, same menu:

- **Arm A (shipped ETC1 policy):** the backdrop is full-spectrum
  confetti noise wall to wall.
- **Arm B (RGBA8 bypass):** the backdrop is the clean dark-blue
  tech-panel artwork — circuit traces and panel lines, the real
  menu art. The confetti is gone everywhere the backdrop shows.

**Read, per the pre-registered decision tree: ETC1 conversion of
this texture class is CONVICTED.** F1 leaves the HELD register as
a convicted codec defect; the codec fix itself is a separate rung
behind the etc1-known-answer-plan gate and is NOT in M5B16. (A
white rectangle over the right-centre persists in arm B where arm
A showed confetti — the F2 seat, already decided emulator-only;
it does not blunt the discriminator, which reads on the backdrop
field.)

## Host gates (for the record)

- **ARENACHURN RESULT PASS (fails=0 skips=0)** on the M5B16G twin,
  including the new leg 6 (structural seizure: bypass added=1,
  service=fsslot-after-tenant); the twin's own continued boot then
  produced the fix's signature in vivo — `FSSLOT structural bypass
  size=780099` at the real FS_Startup, followed by genuine serves
  and MENU REACHED. Log preserved at
  `scratch/azahar-m5b16-visual/evidence-arenachurn-twin/`.
- Ship boot receipts: both structural bypasses at FS_Startup
  (780099 and 420897), 20 FSSLOT serves, zero busy fallbacks, zero
  arena misses, zero `Failed to alloc` before the stage-3 death.

## Evidence

- Run 1 (ship, manual drive): frames in
  `evidence-20261208-074444/` (stage1-menu, stage2-difficulty,
  stage3-creation = post-exit title list). The run's full engine
  log was rotated by the subsequent gate boots in the shared
  harness dir before preservation; every load-bearing line quoted
  above was read directly from it during the run (death
  certificate, serve census, bypass receipts), and the twin log +
  arm-B log preserve the same receipts independently.
- Run 3 (arm B): `evidence-20261208-075502/` (stage1-menu-armB.png
  + run3-armB-m5b16.log preserved in full).
- An earlier arm-B boot (evidence-20261208-075048) was killed by a
  runtime restart after MENU REACHED but before its frame; its
  log independently records arm=B engaged (57 RGBA8 / 0 ETC1).
