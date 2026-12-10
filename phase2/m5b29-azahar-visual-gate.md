# STAR WARS JEDI KNIGHT — M5B29 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B29.cia`, CIA **34.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 34816 = 34.0.0), SHA1
`87d041da906dd3c47e685f6be199768da88120c7`.
M5B29 = M5B27 whole + M5B28 (BOTTOMCROP) + M5B29
(LOGBATCH) (PR #1, head 0fd5579d; impl record
`phase2/m5-29-impl.md`), built as-is with his
`phase2/build-m5-29.sh`. The gate is additive reporting:
it changed no code and held no delivery.

**Gate target:** the harness
(`scratch/azahar-m5b29-visual/gate.sh` + `drv.sh`, the M5
visual-gate harness carried per-rung) **installs the CIA
into Azahar's emulated SD and boots the installed title**
(`…/title/00040000/04a4c200/content/d309b532.app`). It does
not boot the .3dsx.

**One run, the full real-user path, touch driven:**
boot → NEW → difficulty → creation → saber screen →
BEGIN GAME → yavin1 load. TAP targets are the
receipt-verified ones from M5B19–B27 (bottom-screen origin
(480,478), UI = 2×(root − origin); NEW → root (530,590);
NEXT/BEGIN → root (740,706)); presses held 600 ms (a
350 ms tap fell between input polls at Azahar's reduced
speed and had to be repeated once, at NEW). Evidence:
`phase2/scratch/azahar-m5b29-visual/evidence-20261210-001104/`
(stage frames + `m5b29-run1.log` + `m5b29-witness-run1.log`).

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Frame `stage1-menu.png`: STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo clean and correct, NEW/LOAD/CONTROLS/SETUP/EXIT legible, clean dark-blue backdrop. White centre emblem = the standing F2-family emulator seat (same as M5B21–B27). Bottom panel dark with M5B29 tag + KEYS pill. |
| 2 — difficulty | **PASS** | Frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI (highlighted)/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible — identical in shape to M5B23–B27. |
| 3 — creation | **PASS** | Frame `stage3-creation.png`: CHARACTER CREATION complete — SPECIES Twi'lek Female, COLOR swatches in colour, APPEARANCE HEAD/TORSO/LEGS, BACK/EXIT/NEXT. Character model still a white silhouette — the standing seat, unchanged. Pre-BEGIN TexInit failures: **71 lines total (23 hard)**, classified identically to M5B27's log under the same classifier — exactly M5B23–B27's census. |
| 4 — saber | **PASS** | Frame `stage4-saber.png`: LIGHTSABER CREATION — Standard Saber, HILT Arbiter, BLADE COLOR swatches, COMBAT STYLE: MEDIUM, BEGIN GAME legible; washed-white backdrop = the same standing seat as M5B21–B27 stage 4. |
| 5 — the load | **COMPLETES ITS FILE WORK — then the B25/B27 park, identical** | Receipts and end-state certificate below. MAP REACHED remains absent in Azahar. |
| 6 — in-game | **UNREACHED** | The first in-game frame never presented. |

## The load — every carried receipt reproduces the line

BEGIN receipts all fired (MODELDUMP freed=19,848,006,
byte-identical to B21–B27; BSPSLOT claim-sized carve
8,153,500; BOUNDARY RESET fordblks=8,004,928 — B25 run 1's
exact figure; JKBTM state=LOADING). The load's file work
ran to completion:

| Receipt | M5B29 gate | M5B27 gate (B25 run 1) |
|---|---|---|
| FAILEDCOPY copies | 353 | 353 (353) |
| FAILEDCOPY bytes | 44,005,888 | 45,189,632 (run 2: 50,362,880 — bytes are run-variant; the copy count is the stable receipt) |
| IMAGESLOT serves | 134 | 134 |
| GLMHUNK serves | 15 | 15 |
| MUSIC serves | 9 | 9 |
| PACK16 final | rgb565=60 rgba4=5 saved=10,628,480 | identical |
| **Z_Malloc failures** | **0** | **0** |

The mid-load frame (`stage5-load-a.png`) catches the
bottom panel live — and, for the first time in Azahar,
**complete**: JEDI KNIGHT header and M5B29 tag at the top,
LOADING, the stage line (COMMON INITIALIZATION…), FILES
950, TIME 2M01S, progress bar, current file
SHIP_ITEM04_GLOW.JPG, BSP DONE, ZONE 40.9 MB, under the
top screen's opening crawl text. In B25/B27 the panel's
top rows were cut (the [0, vTop] sampling BOTTOMCROP
replaces); here the header and status rows the crop used
to eat are on screen. That is BOTTOMCROP's gate-visible
effect; as with BOTTOMFIX/BOTTOMFLIP before it, the final
orientation verdict is the hardware photo's to give.

## LOGBATCH — what the gate can see

Nothing in the log's content, and that is itself the
check: the run's log totals **6,429 lines (B27: 6,400)**,
of which **4,685 are `GL ` lines (B27: 4,627)** — the
batching lost nothing, including at the tail (the final
FAILEDCOPY line and the closing `Sys_UnloadDll` both
reached the file; non-GL lines still flush at once and
carry the buffer with them, as designed). What LOGBATCH
changes is SD-write *timing* — ~7,000 per-line flushes at
60–110 ms collapse to ~55 — and Azahar's host filesystem
does not price guest SD writes the way the console's card
does, so the gate cannot measure the saving. Claude's
stated check is the hardware run's: LOAD STARTED → the
map, against M5B25's 763 s.

## The end state — the spawn-threshold park, unchanged

The run ends exactly where M5B25 and M5B27 ended:

- The engine log's last line is `DISPATCH Sys_UnloadDll:
  no-op (static link)` — the load's final step. No
  Z_Malloc failure, no Sys_Error, no W31END.
- The Witness sampler's final samples show the engine
  parked: `wp=SUBMIT(7) engwp=SWAP_RET(5)`, engdwell
  116,311 ms and counting at the last live sample,
  engframes frozen at 13,394, `live=LOAD` with loaddur
  frozen at **223,474** ms (B27: 219,759; B25: 219,559 /
  216,880). Both streams then stop entirely and Azahar
  returns to its title list with its process alive
  (`stage5-load-b.png`) — the whole guest halted
  mid-submit.

**What this gate can and cannot say.** LOGBATCH's effect
is hardware-timing only; BOTTOMCROP's panel completeness
is visible here but its orientation verdict is hardware's;
WSMUSIC and FSMOVE still act at or past the park
(**zero** of each in this log, as in B27's). The gate
therefore convicts nothing in the two new rungs and
separates M5B29 from M5B27 only on the panel's
completeness. Whether the park is a build property or an
Azahar submit-path artifact remains the open question it
has been since B25 — and on hardware this build's load
already completes and reaches the map (the M5B27-run
fact), so the hardware run's headline read is the one
Claude named: the LOAD STARTED → map time against 763 s,
plus the bottom panel's photo for BOTTOMCROP.
