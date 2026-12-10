# STAR WARS JEDI KNIGHT — M5B30 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B30.cia`, CIA **35.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 35840 = 35.0.0), SHA1
`8b230cb2857c2bc86def334f448013fe0d6319df`.
M5B30 = M5B29 whole + Ghost's three targets from
hardware-verdict-m5b29.md §7 (impl record
`phase2/m5-30-impl.md`). Ghost's own build — the full
gate doctrine applies, and this record is part of the
delivery, not an afterthought.

**Gate target:** the harness
(`scratch/azahar-m5b30-visual/gate.sh` + `drv.sh`, the M5
visual-gate harness carried per-rung) **installs the CIA
into Azahar's emulated SD and boots the installed title**
(`…/title/00040000/04a4c200/content/8857a27f.app`). It
does not boot the .3dsx.

**One run, the full real-user path, touch driven:**
boot → NEW → difficulty → creation → saber screen →
BEGIN GAME → yavin1 load. TAP targets are the
receipt-verified ones from M5B19–B29 (bottom-screen
origin (480,478), UI = 2×(root − origin); NEW → root
(530,590); NEXT/BEGIN → root (740,706)); presses held
600 ms. Evidence:
`phase2/scratch/azahar-m5b30-visual/evidence-20261210-020858/`
(stage frames + `m5b30-run1.log` + `m5b30-witness-run1.log`).

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Frame `stage1-menu.png`: STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo clean and correct, NEW/LOAD/CONTROLS/SETUP/EXIT legible, clean dark-blue backdrop. White centre emblem = the standing F2-family emulator seat (same as M5B21–B29). Bottom panel: JEDI KNIGHT header + M5B30 tag, status strip + KEYS pill. |
| 2 — difficulty | **PASS** | Frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI (highlighted)/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible — identical in shape to M5B23–B29. |
| 3 — creation | **PASS** | Frame `stage3-creation.png`: CHARACTER CREATION complete — SPECIES Twi'lek Female, COLOR swatches in colour, APPEARANCE HEAD/TORSO/LEGS, BACK/EXIT/NEXT. Character model still a white silhouette — the standing seat, unchanged. Pre-BEGIN TexInit failures: **71 lines**, the identical census to M5B29's gate under the same count. |
| 4 — saber | **PASS** | Frame `stage4-saber.png`: LIGHTSABER CREATION — Standard Saber, HILT Arbiter, BLADE COLOR swatches, COMBAT STYLE: MEDIUM, BEGIN GAME legible; washed-white backdrop = the same standing seat as M5B21–B29 stage 4. |
| 5 — the load | **COMPLETES ITS FILE WORK — then the B25/B27/B29 park, identical** | Receipts and per-target reads below. MAP REACHED remains absent in Azahar. |
| 6 — in-game | **UNREACHED** | The first in-game frame never presented (the park, below). |

**Panel completeness:** the mid-load frame
(`stage5-load-a.png`) shows the bottom panel **complete
with its header** — JEDI KNIGHT wordmark and M5B30 tag
at the top, LOADING, the stage line (COMMON
INITIALIZATION…), FILES 353 / TIME 0M40S, the progress
bar, the current file (OCR-A.FONTDAT), BSP/ENTITIES/ZONE
slots, and the status strip with the pulse dot — over
the top screen's loading art. The panel BOTTOMCROP
completed in B29's gate stays complete; nothing in
M5B30's panel work regressed it.

## The load — carried receipts reproduce the line

BEGIN receipts all fired (MODELDUMP freed=**19,848,006**,
byte-identical to B21–B29; BSPSLOT claim-sized carve
8,153,500; BOUNDARY RESET fordblks=**8,004,928** —
B29 gate's exact figure; JKBTM state=LOADING). The
load's file work ran to completion:

| Receipt | M5B30 gate | M5B29 gate |
|---|---|---|
| FAILEDCOPY copies (final in-log) | 385 | 353 (run 2: 385-class bytes variance; count is run-variant in Azahar) |
| FAILEDCOPY bytes | 50,780,672 | 45,189,632 (run-variant) |
| IMAGESLOT serve lines | 132 | 134 |
| GLMHUNK serves | 15 | 15 |
| MUSIC serves | 9 | 9 |
| PACK16 final | rgb565=60 rgba4=5 saved=10,628,480 | identical |
| **Z_Malloc failures** | **0** | **0** |

Log totals: 6,464 lines (B29: 6,429), 4,657 `GL ` lines
— LOGBATCH's shape holds, tail complete through
`Sys_UnloadDll`.

## The three targets — what the gate can see

**T1 SNDSLOT — the route is live; the deferred carve
fired exactly as designed, and Azahar's linear heap
never gave it room.** Two receipts: the pre-BEGIN census
prints the aggregate `not-initialised … carveattempts=0`
(no routed claim before the load — correct), and during
the load (line 4122) the first routed claim attempted
the carve: `M5B30 SNDSLOT carve deferred (linear
free=768, attempt 1)`. The 768 is Azahar's load-window
linear squeeze — byte-identical to B29 hardware's
LOAD STARTED census figure — and it never lifted in the
emulator (the creation texture set holds linear through
the whole Azahar load; the release that frees it happens
at map entry, past the park). So the carve never landed
in Azahar, no serve was possible, and the claim rode the
libc route with zero behavioural change — the load
completed its file work on the line's numbers. Attempts
beyond the first are silent by design until the 64th,
and no closing aggregate prints in Azahar (zone dumps
print at MAP REACHED / on failure; neither occurs in the
park) — the attempt total is therefore not receipted by
this log. On hardware, B29's arc (free=768 at LOAD
STARTED → 38,736,000 at the in-game census) says the
room appears at map entry, and the cinematic's rawdata
claims are the load's last sound traffic; whether the
carve lands before the 3,578,112 B claim is the hardware
run's question, and its log will carry the answer either
way (init OK with its attempt count, serve lines, or the
aggregate's carveattempts beside a miss). This is the
WSMUSIC/FSMOVE gate shape from B25–B29: the mechanism is
proven live, its decisive moment sits past the park.

**T2 FSMOVE — unexercised in Azahar, as in B29's gate.**
Zero FSMOVE fires in this log: the first rename succeeded
throughout (the fallback is an SD-behaviour path —
Azahar's emulated SD does not refuse the replace the way
the console's card does). The outcome string is in the
shipped ELF and the code path is the B27-proven fallback
with the print added; the receipt's first real read is
the hardware run's, where B29 fired four times.

**T3(a) TEXSUBCHK panel cadence — firing, and the B29
blind window is closed.** 353 `TEXSUBCHK tex=1` checks in
this log (B29's gate: subs 1–7 and silence). Subs 1–8
read **MATCH** through creation, as before. The
load-window checks read **DIFF** — with a strict
signature: each check's readback equals the *next*
check's staged checksum (sub=345 readback=1eb6bac9 =
sub=346 staged; sub=346 readback=d8523123 = sub=347
staged; unbroken chain). Every readback is a genuine
staged checksum from the immediately following sub —
never garbage, never a repeated stale value — which is
positive evidence the uploads land, one sub later than
the armed snapshot: during the load the panel re-uploads
faster (load pump + pulse) than the witness's 2-frame
retire window advances at Azahar's load-time frame rate.
No GONE / NOREAD lines. On hardware the panel is
coalesced to ≤10 Hz while frames tick at full rate, so
the window closes inside one sub interval and the checks
read clean MATCH — or convict for real. **Panel drop /
full-re-upload events: zero logged** — the panel's own
TexSub was never dropped in this run (the first-drop line
would have printed), so the drop/recovery pair stays
armed for the hardware run, where B29's counters
(texSubFrozen 142 → 472, dropped held at 237) describe a
different pressure class.

**T3(b) INGAME hook — armed, trigger unreached in
Azahar.** The JKBTM state lines run BOOT → MENU →
CREATION → MENU → CREATION → LOADING and stop: Azahar
parks before CA_PRIMED, the hook's earliest trigger —
the same wall that keeps MAP REACHED itself absent.
The hook's first possible read is the hardware run
(B29's arc reaches CA_PRIMED at map entry).

## The end state — the spawn-threshold park, unchanged

- The engine log's last line is `DISPATCH Sys_UnloadDll:
  no-op (static link)` — the load's final step. No
  Z_Malloc failure, no Sys_Error, no W31END.
- The Witness sampler's final samples show the engine
  parked: `wp=SUBMIT(7) engwp=SWAP_RET(5)`, engdwell
  105,496 ms and counting, engframes frozen at 15,178,
  `live=LOAD` with loaddur frozen at **217,033** ms
  (B29: 223,474; B27: 219,759). Both streams then stop
  and Azahar returns to its title list with its process
  alive (`stage5-load-b.png`) — the whole guest halted
  mid-submit.

**What this gate can and cannot say.** The real user
path is intact and legible end to end; the load
completes its file work on the line's numbers with zero
allocation failures; the panel is complete and its
witness now reports through the load instead of going
silent after creation. All three targets' decisive
moments — the SNDSLOT carve landing and serving the
cinematic's rawdata, FSMOVE's outcome lines, the INGAME
transition — sit at or past map entry, where Azahar has
parked since B25 and hardware has passed in every run
since (B25, B27, B29 all complete the load and reach the
map on console). The hardware run is the verdict for
each, exactly as the §7 falsifiers name them.
