# STAR WARS JEDI KNIGHT — M5B25 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B25.cia`, CIA **30.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 30720 = 30.0.0), SHA1
`54b5306dec47c6268b3044a82b91fedc15befeb4`.
M5B25 = M5B24 whole + FAILEDCOPY + BOTTOMFIX (PR #1, head
da660d91; impl record `phase2/m5-25-impl.md`), built as-is
with his `phase2/build-m5-25.sh`. The gate is additive
reporting: it changed no code and held no delivery.

**Gate target:** the harness
(`scratch/azahar-m5b25-visual/gate.sh` + `drv.sh`, the M5
visual-gate harness carried per-rung) **installs the CIA
into Azahar's emulated SD and boots the installed title**
(`…/title/00040000/04a4c200/content/1dab07b2.app`). It does
not boot the .3dsx.

**Two runs, same CIA, same path, same end state.** Run 1
(evidence-20261209-200902/) supplied the stage frames; run 2
(evidence-20261209-202225/) was driven on receipts alone.
Both runs travelled the full load and parked at the spawn
threshold (below) — the end state is deterministic across
boots, so it is recorded as a build property, not gate
noise. TAP calibration reproduced M5B24's receipts exactly
(NEW (100,224); NEXT/BEGIN (520,456)).

**Path driven (both runs):** boot → NEW → difficulty →
creation → saber screen → BEGIN GAME → yavin1 load. Real
user path, touch driven.

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Run 1 frame `stage1-menu.png`: STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo clean and correct, NEW/LOAD/CONTROLS/SETUP/EXIT legible, clean dark-blue backdrop. White centre emblem = the standing F2-family emulator seat (same as M5B21–B24). Bottom panel dark with M5B25 tag + KEYS pill. |
| 2 — difficulty | **PASS** | Run 1 frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible — identical in shape to M5B23/B24. |
| 3 — creation | **PASS** | Run 1 frame `stage3-creation.png`: CHARACTER CREATION complete — SPECIES Twi'lek Female, COLOR swatches in colour, APPEARANCE HEAD/TORSO/LEGS, BACK/EXIT/NEXT. Character model still a white silhouette — the standing seat from the remaining texture failures, unchanged. Pre-BEGIN hard TexInit failures: **23** (plus 24 ETC-mipmap fail + 24 RGBA8 fallback lines) — exactly M5B23/B24's counts. |
| 4 — saber | **PASS** | Run 1 frame `stage4-saber.png`: LIGHTSABER CREATION — Standard Saber, HILT Arbiter, BLADE COLOR swatches, COMBAT STYLE: MEDIUM, BEGIN GAME legible; washed-white backdrop = the same standing seat as M5B21–B24 stage 4. |
| 5 — the load | **DEEPER THAN ANY PRIOR RUNG — the heap wall did not fire; the run parks at the spawn threshold** | Death/park certificate below. MAP REACHED remains absent in Azahar. |
| 6 — in-game | **UNREACHED** | The first in-game frame never presented in either run. |

## FAILEDCOPY — proven, and it removed the heap death

Both runs print the FAILEDCOPY receipt from the creation era
onward (first: the 512×512 logo-class texture, 524,288 B).
Session totals:

| | Run 1 | Run 2 |
|---|---|---|
| FAILEDCOPY freed | 353 copies | 385 copies |
| FAILEDCOPY bytes | 45,189,632 | 50,362,880 |
| Hard TexInit failures (whole run) | 140 | 140 |
| IMAGESLOT serves | 134 | 130 |
| GLMHUNK serves | 15 | 15 |
| MUSIC serves | 9 | 9 |
| PACK16 final | rgb565=60 rgba4=5 saved=10,628,480 | identical |
| **Z_Malloc failures** | **0** | **0** |

Claude's estimate was ~30 MB held by 181 failed textures;
the gate's failed-build population is larger (140 hard
TexInit failures plus the mipmap-chain failures) and
FAILEDCOPY returned **45–50 MB** across the load. The
consequence is the headline: **the 65,581 B request that
killed M5B17, M5B19 and M5B24 never failed in either run —
there is no Z_Malloc death certificate.** BEGIN receipts
all fired in both runs (MODELDUMP freed=19,848,006,
byte-identical to B21–B24; BSPSLOT claim-sized carve
8,153,500; BOUNDARY RESET census fordblks=8,004,928 /
8,008,128; JKBTM state=LOADING). The load's file work ran
to completion: all image, model and music serves done,
LIGHTMAPDUMP printed, `Sys_UnloadDll` (the VM unload at
spawn) reached in both runs.

One caution line for the next rung: a census in each run
still shows `LINEAR free=768` under texture-upload
pressure — the linear pool runs dry at depth even with
the main heap healed. It did not kill either run, but it
is the thinnest margin left in the load.

## The end state — a deterministic park at the spawn threshold

Both runs end identically, and not with a certificate:

- The engine log's last line is `DISPATCH Sys_UnloadDll:
  no-op (static link)`. No Z_Malloc failure, no Sys_Error,
  no W31END.
- The Witness sampler's final samples show the engine
  parked: `wp=SUBMIT(7) engwp=SWAP_RET(5)` with engdwell
  at 110,765 ms (run 1) / 105,632 ms (run 2) and still
  counting, engframes frozen, `live=LOAD` with loaddur
  frozen at 219,559 / 216,880 ms. Seconds later both
  streams stop entirely (sampler included) and Azahar's
  render window closes while its process persists — the
  whole guest halted mid-submit.
- Azahar's own log tail shows the game in post-load spawn
  probing (searching `models/players/*default_yavin1/
  *default_yavin1.gla`, `*off.*` screenshot probes, deleting
  a not-yet-existing auto.sav) — the load had finished and
  the level was starting when the park took hold.

Read plainly: the yavin1 load now **completes its work**
in Azahar — the wall that killed every M5 rung from B17
to B24 is gone — and the run dies one step later, at the
first in-game submit/swap, in the GX-queue park family
(SUBMIT/SWAP_RET dwell, the class that wedged one M5B18
run). Whether that park is a build property on hardware
or an Azahar submit-path artifact is exactly what the
hardware run decides: on the console this build either
presents the map (a programme first) or hangs at the same
threshold with the Witness frozen at SUBMIT.

## Bottom screen — the width fix is not gate-testable

BOTTOMFIX targets a hardware-only bug (the 400-wide
framebuffer math on the 320-wide bottom target); Azahar
never showed the mirror/noise-strip defect, so its frames
can neither convict nor acquit the fix. For the record:
the load panel draws live in both runs (run 2 frame
`stage5-load-run2-a.png`: FILES count, TIME, progress bar,
stage line and the loading art in full colour, presented
in Azahar's usual mirrored bottom-target rendering), and
`loadpumps` never printed because neither run reached the
exit line — the counter's ticking on hardware remains
Nate's photo, as Claude framed it.
