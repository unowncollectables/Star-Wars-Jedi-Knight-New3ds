# JK M5B17 — Azahar visual gate (FULL gate, stages 1–5)

*Run Dec 8, 2026, plain Azahar 2127.0.1, installed-CIA boot only,
isolated harness `phase2/scratch/azahar-m5b17-visual/` (display
:99). Ship binary: `builds/jka3ds-M5B17.cia`, SHA1
1c4db66a589c40f83881183a6de04e37912aae48, TMD parsed back from
the shipped CIA before the gate: title 0x0004000004A4C200,
version 22528 = **22.0.0**. Gate priority observed throughout
(Jak > Sam > JK): the gate waited out two resident Sam gates
(B39/B40 diagnostics) and flew in clear windows; two earlier
ship boots were killed by box re-provisioning before their
frames (their boot receipts are on file and agree with run 3's).
The full drive below is run 3, preserved entire at
`evidence-20261208-160104/` (frames + `run3-ship-m5b17.log` +
witness log).*

## Verdict: GATE FAILS AT STAGE 4 — M5B17 HELD, NOT DELIVERED

Both of the rung's spends landed and are proven below — the
ETC1 backdrop is healed on frames, and creation completes for
the first time in the programme. The wall moved to the load
leg: **the deferred BSPSLOT carve could not be taken at first
use**, and the yavin1 load died deep in its stream on a
65,581 B process-heap request. Stages 1–3 PASS; stage 4
FAILS on the brief's own pre-registered read; stage 5 was
never reached; MAP REACHED remains absent (the eleventh
asking goes to the next card).

## Host gates (all PASS, run before the visual gate)

- **KAT gate (the ETC1 fix's gate)** — PASS as filed in
  `m5-17-impl.md` §3.7: fidelity five-for-five; every
  BYTE-EXACT vector byte-identical to tex3ds post-fix
  (V-D8a/b/c the named CHOICE-SEARCH exception — neither
  production encoder finds the forced table-7 assignment;
  a search gap, not a convention); corpus convention
  classes zero apart from 21 individually dissected
  search-difference blocks (18 PACK-BASE one-step base
  choices in alternating directions, 3 PACK-PIXIDX
  flip-partition equivalences). Pre-fix verdict:
  **CONVICTED: PACK-PIXIDX** (`kat/DIFF-REPORT.prefix.md`).
  §6 hand-encode: hand == layer != tex3ds — TEXTURE-SPEC.md
  is the outlier; the correction is owed there and the Jak
  converter audit is filed (impl §3.5).
- **ARENACHURN RESULT PASS (fails=0 skips=0)** on the
  M5B17G twin, legs 0–6 including leg 6 (structural
  seizure); the twin's continued boot then produced both
  FSSLOT structural bypasses in vivo at FS_Startup
  (780099 + 420897), W31HEAD JK/17, and MENU REACHED.
  Log preserved at `evidence-arenachurn-twin/`.
- **Boot/menu receipts (ship binary):** W31HEAD
  `JK/17 ... core=2 ... build=JKA3DS-M5B17`; JKBTM init
  ok; `MUSIC arena init OK backing=12582912` with the
  ladder free before=23946240 after=11363328 (identical
  to M5B16's); both structural bypasses at FS_Startup;
  MENU REACHED; zero `Failed to alloc` anywhere before
  BEGIN; **no BSPSLOT init line before BEGIN** — the
  deferral's negative receipt holds on both binaries
  (the twin's whole log contains zero BSPSLOT lines).
- **Census invariance (decision-tree §1.2 (iii)): PASS.**
  Against the M5B13 arm-A census: every texture both runs
  ETC-built carries an identical `etcrmse=` (per-(dims,fmt)
  multiset comparison — M5B13's values are a subset of
  M5B17's longer run; e.g. texture 2118, conv=7b7982b1,
  etcrmse=2.88 in both). The one M5B13 value absent from
  M5B17's record (texture 2119, 128×256, 4.11) is named
  and acquitted: in this run its `C3D_TexInitMipmap ETC
  failed` under Azahar linear exhaustion and it fell back
  to RGBA8 — the value did not move; the ETC build did
  not happen. The codec change touched the packing only,
  exactly as gated.

## Stage verdicts

**Stage 1 — boot → menu: PASS, with the rung's headline
frame.** Frame `stage1-menu.png` inspected: STAR WARS
JEDI KNIGHT: JEDI ACADEMY logo legible; NEW / LOAD /
CONTROLS / SETUP / EXIT legible; **the backdrop is the
clean dark-blue tech-panel artwork wall to wall — no
confetti anywhere.** Against M5B16's arm-A frame of the
same menu (full-spectrum confetti) and its arm-B frame
(clean), the shipped arm-A build now renders the arm-B
picture: **the ETC1 fix is frame-proven.** (The central
circular emblem renders white — the F2-family emulator
presentation seat, decided in the M5B15 gate; bottom
screen pure white, the same decided F2 artifact.)

**Stage 2 — menu → difficulty: PASS.** Touch drive
(calibrated in-run: display→UI composed scale ×2.0,
verified against the engine's own TAP receipts): probe
tap UI (12,16), NEW tap at UI (120,224) with the full
F4 staged-tap receipt chain (anchor slam → delta → click
down/up). Frame `stage2-difficulty.png`: SELECT SKILL
LEVEL, PADAWAN / JEDI / JEDI KNIGHT / JEDI MASTER, BACK /
EXIT / NEXT all legible. The manual touch drive
re-exercises F3/F4 end-to-end on this binary — the
clicktest-marker variant remains deferred under the
priority order, as in M5B16, the manual drive being the
same code path with the same receipts.

**Stage 3 — creation THROUGH its load: PASS — the wall
is behind us.** NEXT tap at UI (522,456) → `JKBTM
state=CREATION`; the creation stream ran the full
charmenu set from FSSLOT (charmenu_bottom, sabermenu_box,
jedi_tf/face.png — M5B15's last read and M5B16's death
neighbourhood — all served), the model precache
completed, SKINFRAME receipts flowed, and the character
preview drew continuously (PREVIEWDRAW #14500+). Frame
`stage3-creation.png` inspected: CHARACTER CREATION
presents and is stable — SPECIES "Twi'lek Female", COLOR
swatches, APPEARANCE HEAD/LEGS selectors, BACK / EXIT /
NEXT legible; the preview figure renders pale in Azahar's
presentation (the preview surface's known emulator read;
its draw receipts are live). **No death certificate: the
225,963 B request that killed M5B15 ×3 and M5B16 never
fired — the BSPSLOT deferral carried the creation leg,**
exactly the 14×-cover trade the brief priced. The saber
screen followed on the next NEXT tap (frame
`stage4-saber.png`: LIGHTSABER CREATION — Standard
Saber, HILT Arbiter, BLADE COLOR, COMBAT STYLE: MEDIUM,
BEGIN GAME — all legible).

**Stage 4 — the yavin1 load leg: FAIL — the carve cannot
be taken at first use.** BEGIN GAME tap → `Server:
yavin1`; the loading artwork presented clean (frame
`stage4-load.png`: the saber-training art and logo,
textures correct, no confetti — the ETC1 fix holding on
the load path too). Two events, in order:

1. **Line 1459: `M5B17 BSPSLOT init FAILED (backing
   18874368 bytes) - renderer BSP reads stay on the
   arena/libc route`.** The deferred carve — the rung's
   headline — was claimed at first BSP use and the
   18,874,368 B contiguous take FAILED. At BEGIN the
   process heap already carries the creation leg's
   residency (BIGSLOT holding the 11,802,401 B humanoid
   GLA, hunk live ~2.97 MB, the zone, and a fragmented
   libc arena); the contiguous span the eager carve used
   to take from the young heap no longer exists. Per the
   brief §3.1, this outcome is read as this rung's
   failure, not an emulator event: the process heap is
   binary-declared and emulator-faithful.
2. The load continued on the fallback routes deep into
   the world stream — FSSLOT serves reached 55 with
   zero busy fallbacks, IMAGESLOT 95 serves, MAPGLA
   served the yavin1 humanoid GLA (2,178,413 B), 2,481
   textures built — and died at line 4243:
   **`Z_Malloc(): Failed to alloc 65581 bytes
   (TAG_FILESYS)`**, clean Sys_Error exit. Death
   certificate: `M5ZMALLINFO arena=100577280
   uordblks=96810624 fordblks=3766656 ordblks=7676` —
   the process heap 96.3% consumed and fragmented into
   7,676 ordinary blocks; the 64 KiB request found no
   contiguous room. Every container reads healthy at
   the death (FSSLOT free serves=55 busyfallbacks=0
   structbypass=2; BIGSLOT held; MAPGLA held;
   IMAGESLOT free serves=95). `LINEAR free=2304` with
   repeated `C3D_TexInit failed` lines immediately
   before the dump is Azahar's RGBA8 inflation
   exhausting the linear heap (2,481 textures) — named
   as the emulator's own per the standing doctrine; the
   process-heap death stands in the faithful budget and
   is filed as the build's.

**Stage 5 — in-game frames: NOT REACHED.** No frames
exist; none are claimed. MAP REACHED: absent.

## What the evidence names next (not in M5B17)

The deferral's trade is now measured on both sides:
eager, the carve starves creation (M5B14–B16); deferred,
creation completes but the carve is unpayable at first
use and the load dies crowded. The decision space the
next brief inherits, each option priced by this run:

- **Claim-sized carve at first use:** the slot's census
  price (18,874,368 B) is the largest-BSP bound; the
  yavin1 claim is smaller. A first-use take sized to the
  actual claimant (with the census bound kept for the
  maps that need it, or a grow-on-claim ladder) asks the
  fragmented heap for what this load actually needs.
- **A heap reset at the creation→load boundary:** the
  creation leg's libc tenants are dead at BEGIN; a
  targeted purge/re-form there is the defrag answer if
  the claim-sized take still fails.
- **The hardware read is genuinely open:** Azahar's
  load-leg process appetite is inflated by its texture
  path (2,481 textures, RGBA8 fallbacks staging through
  process-side buffers); on hardware the same leg runs
  ETC-sized. Whether the carve fails on hardware is
  NOT settled by this gate — but the brief's rule was
  delivery only on a cleared gate, so the question goes
  to the next rung's brief, not to Nate's card.

## Evidence

- Run 3 (ship, full manual drive): frames
  `stage1-menu.png`, `stage2-difficulty.png`,
  `stage3-creation.png`, `stage4-saber.png`,
  `stage4-load.png` + `run3-ship-m5b17.log` (the death
  certificate at lines 4215–4243, the carve failure at
  1459) + `run3-ship-m5b17-witness.log`, all in
  `evidence-20261208-160104/`.
- Twin: `evidence-arenachurn-twin/arenachurn-twin-m5b17g.log`
  (ARENACHURN RESULT PASS; bypasses in vivo; MENU REACHED).
- Two earlier ship boots (evidence-20261208-110448 twin
  boot; evidence-20261208-120429 ship boot) were killed
  by box re-provisioning mid-run; their receipts agree
  with run 3's where they overlap (bypasses, MUSIC
  ladder, MENU REACHED, zero BSPSLOT lines).
