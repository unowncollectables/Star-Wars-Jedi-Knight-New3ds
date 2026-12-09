# STAR WARS JEDI KNIGHT — M5B27 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B27.cia`, CIA **32.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 32768 = 32.0.0), SHA1
`3f7a78c5b3c877807854137b0d31012b34e0b1ea`.
M5B27 = M5B25 whole + M5B26 (WSMUSIC + BOTTOMFLIP) + M5B27
(FSMOVE) (PR #1, head fea1e62f; impl record
`phase2/m5-27-impl.md`), built as-is with his
`phase2/build-m5-27.sh`. The gate is additive reporting:
it changed no code and held no delivery.

**Gate target:** the harness
(`scratch/azahar-m5b27-visual/gate.sh` + `drv.sh`, the M5
visual-gate harness carried per-rung) **installs the CIA
into Azahar's emulated SD and boots the installed title**
(`…/title/00040000/04a4c200/content/a056c093.app`). It does
not boot the .3dsx.

**One run, the full real-user path, touch driven:**
boot → NEW → difficulty → creation → saber screen →
BEGIN GAME → yavin1 load. TAP targets calibrated against
the engine's own receipts (bottom-screen origin (480,478),
UI = 2×(root − origin); NEW receipt (100,224) → root
(530,590); NEXT/BEGIN receipt (520,456) → root (740,706)) —
the same receipt-verified targets as M5B19–B25. Evidence:
`phase2/scratch/azahar-m5b27-visual/evidence-20261209-215522/`
(stage frames + `m5b27-run1.log` + `m5b27-witness-run1.log`).

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Frame `stage1-menu.png`: STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo clean and correct, NEW/LOAD/CONTROLS/SETUP/EXIT legible, clean dark-blue backdrop. White centre emblem = the standing F2-family emulator seat (same as M5B21–B25). Bottom panel dark with M5B27 tag + KEYS pill. |
| 2 — difficulty | **PASS** | Frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI (highlighted)/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible — identical in shape to M5B23–B25. |
| 3 — creation | **PASS** | Frame `stage3-creation.png`: CHARACTER CREATION complete — SPECIES Twi'lek Female, COLOR swatches in colour, APPEARANCE HEAD/TORSO/LEGS, BACK/EXIT/NEXT. Character model still a white silhouette — the standing seat, unchanged. Pre-BEGIN TexInit failures: **23 hard + 24 ETC-mipmap + 24 RGBA8-fallback = 71 lines** — exactly M5B23–B25's census. |
| 4 — saber | **PASS** | Frame `stage4-saber.png`: LIGHTSABER CREATION — Standard Saber, HILT Arbiter, BLADE COLOR swatches, COMBAT STYLE: MEDIUM, BEGIN GAME legible; washed-white backdrop = the same standing seat as M5B21–B25 stage 4. |
| 5 — the load | **COMPLETES ITS FILE WORK — then the B25 park, identical** | Receipts and end-state certificate below. MAP REACHED remains absent in Azahar. |
| 6 — in-game | **UNREACHED** | The first in-game frame never presented. |

## The load — every carried receipt reproduces M5B25

BEGIN receipts all fired (MODELDUMP freed=19,848,006,
byte-identical to B21–B25; BSPSLOT claim-sized carve
8,153,500; BOUNDARY RESET fordblks=8,004,928 — B25 run 1's
exact figure; JKBTM state=LOADING). The load's file work
ran to completion, on B25 run 1's numbers to the byte:

| Receipt | M5B27 gate | M5B25 gate run 1 |
|---|---|---|
| FAILEDCOPY copies / bytes | 353 / 45,189,632 | 353 / 45,189,632 |
| IMAGESLOT serves | 134 | 134 |
| GLMHUNK serves | 15 | 15 |
| MUSIC serves | 9 | 9 |
| PACK16 final | rgb565=60 rgba4=5 saved=10,628,480 | identical |
| **Z_Malloc failures** | **0** | **0** |

The mid-load frame (`stage5-load-a.png`) catches the
bottom panel live: LOADING, FILES 949, TIME 1M58S,
progress bar, current file SHIP_ITEM01.PNG, BSP DONE,
ZONE 40.9 MB — the pump drawing and counting as in B24/
B25 — while the top screen presents the level's opening
text ("A long time ago in a galaxy far, far away....").
BOTTOMFLIP's orientation verdict itself is hardware's to
give (Azahar's bottom presentation is its own seat, as
with BOTTOMFIX); the panel's liveness is all the gate
claims.

## The end state — the spawn-threshold park, unchanged

The run ends exactly where both M5B25 runs ended:

- The engine log's last line is `DISPATCH Sys_UnloadDll:
  no-op (static link)` — the load's final step. No
  Z_Malloc failure, no Sys_Error, no W31END.
- The Witness sampler's final samples show the engine
  parked: `wp=SUBMIT(7) engwp=SWAP_RET(5)`, engdwell
  110,794 ms and counting at the last live sample,
  engframes frozen at 19,627, `live=LOAD` with loaddur
  frozen at **219,759** ms (B25: 219,559 / 216,880). Both
  streams then stop entirely and Azahar returns to its
  title list with its process alive (`stage5-load-b.png`)
  — the whole guest halted mid-submit.

**What this gate can and cannot say.** The two new rungs'
fixes act at or past the point where Azahar stops: WSMUSIC
serves the post-load cinematic decode scratch, FSMOVE
fires on save/config renames, BOTTOMFLIP is a hardware
presentation question. The gate therefore **cannot
separate M5B27 from M5B25** — both complete the load and
park at the same emulator seat — and it convicts nothing
in the new code: **zero `M5B26 WSMUSIC` lines** (the
7.16 MB workspace request is never reached in Azahar) and
**zero `M5B27 FSMOVE` lines** (no rename failed; the
autosave attempt sits past the park). Whether the park is
a build property or an Azahar submit-path artifact
remains exactly the open question it was after B25, and
the hardware run decides it the same way: on the console
this build either presents the map (a programme first) or
hangs at the same threshold — and if it gets past it, the
WSMUSIC receipt at the cinematic and any FSMOVE line at
the autosave are the new code's first real reads.
