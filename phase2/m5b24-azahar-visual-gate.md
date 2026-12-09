# STAR WARS JEDI KNIGHT — M5B24 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B24.cia`, CIA **29.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 29696 = 29.0.0), SHA1
`8eb44e00ae96ea5526c45cc26e1d0d9ce398974a`.
M5B24 = M5B23 whole + GLMHUNK + the always-open-frame load
pump (PR #1, head f36a9ee6; impl record
`phase2/m5-24-impl.md`), built as-is with his
`phase2/build-m5-24.sh`. The gate is additive reporting: it
changed no code and held no delivery.

**Gate target:** the harness
(`scratch/azahar-m5b24-visual/gate.sh` + `drv.sh`, the M5
visual-gate harness carried per-rung) **installs the CIA
into Azahar's emulated SD and boots the installed title**
(`…/title/00040000/04a4c200/content/1e53b7f4.app`). It does
not boot the .3dsx.

**Two runs.** Run 1 (evidence-20261209-171431/) supplied the
stage frames and the first load leg; its guest then stopped
silently mid-load with no certificate (below). Run 2
(evidence-20261209-173112/) was driven on receipts alone and
ran the load to a complete death certificate. A Sam B47 gate
shared the VM during run 1; run 2 ran at 45–89% emulator
speed. All verdicts are frame/log based, not timing based.

**Path driven (both runs):** boot → NEW → difficulty →
creation → saber screen → BEGIN GAME → yavin1 load. Real
user path, touch driven, calibrated against the engine's
TAP receipts (NEW click receipt (100,224) reproduced exactly
in run 1).

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Run 1 frame `stage1-menu.png`: STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo clean and correct, NEW/LOAD/CONTROLS/SETUP/EXIT legible, clean dark-blue backdrop. White centre emblem = the standing F2-family emulator seat (same as M5B21–B23). Bottom panel dark with M5B24 tag + KEYS pill. |
| 2 — difficulty | **PASS** | Run 1 frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible — identical in shape to M5B23's stage 2. |
| 3 — creation | **PASS** | Run 1 frame `stage3-creation.png`: CHARACTER CREATION complete — SPECIES Twi'lek Female, COLOR swatches in colour, APPEARANCE HEAD/TORSO/LEGS, BACK/EXIT/NEXT. Character model still a white silhouette — the standing seat from the remaining texture failures, unchanged since before PACK16. |
| 4 — saber | **PASS** | Run 1 frame `stage4-saber.png`: LIGHTSABER CREATION — Standard Saber, HILT Arbiter, BLADE COLOR swatches, COMBAT STYLE: MEDIUM, BEGIN GAME legible; washed-white backdrop = the same standing seat as M5B21–B23 stage 4. |
| 5 — the load | **FAIL — deeper than M5B23, with both M5B24 mechanisms PROVEN** | Death certificate below. MAP REACHED remains absent in Azahar. |
| 6 — in-game | **UNREACHED** | The load never completed. |

## Texture receipts (carried from M5B23, unchanged by the delta)

- PACK16 session-final receipt (run 2):
  `jkaGL PACK16 rgb565=44 rgba4=5 saved=7725952 bytes` —
  byte-identical totals to M5B23.
- Hard `C3D_TexInit WxH failed` lines **before BEGIN: 23**,
  plus 24 handled ETC-mipmap → RGBA8 fallback pairs —
  exactly M5B23's counts in both runs.

## The two M5B24 mechanisms — both proven in the gate

**GLMHUNK serves.** Both runs print **15 GLMHUNK serves**.
The first batch (creation-era pins) includes the M5B23
hardware killer itself: `models/players/jedi_tf/model.glm`
served from the hunk (hunklive=9,587,631). After MODELDUMP
frees the menu pins at BEGIN, the map's own batch serves
again (alora, rebel, jedi_hf/hm/kdm/rm/zf, luke, rosh_penin,
tavion_new), hunk live peaking at 9,491,672 — under the
10 MiB cap. Run 1 saw one designed fallback
(`jedi_zf/model.glm` 1,337,597 B → libc route, "hunk
miss/cap"); run 2 served that same model from the hunk.
The death census (run 2) shows the routing's effect:
**hunk arena live=11,312,100 of 13,631,488** (peak same) —
the region that sat ~90% empty through M5B23's load now
carries the model pins, HUNKREGION serves=2132.

**The load pump presents — in Azahar, for the first time.**
Run 2's exit line: `JKBTM draws=173 transfers=173
lastState=LOADING witlive=1 loadpumps=162`. Against
`loadpumps=0` in every prior rung (M5B21–B23, gate and
hardware alike). Run 1's frame `stage5-load-a.png` shows
what those pumps draw: the bottom panel mid-load with the
stage line ("…INITIALIZATION COMP…"), **TIME 0M19S**, a
progress bar, the current file, ENTITIES/ZONE counters
(crop: `btm-stage5-load-a.png`; the panel content differs
from the menu-state crop `btm-stage1-menu.png`). The
counter question that stayed open through three builds —
"does it tick, or is Azahar just blind here?" — is
answered: the pump was the bug, the fix draws, and it
draws in the emulator too. The hardware run still gives
the confirming verdict on the real panel.

## Stage 5 — run 2, receipt by receipt

BEGIN GAME → `Server: yavin1`:

- `JK MODELDUMP map=yavin1 … freed=19848006` —
  byte-identical to M5B21–B23.
- `BSPSLOT claim-sized carve taken for claim
  size=8153500` → served → released at the census.
- `JKBTM state=LOADING` fired; the yavin1 loading art
  presented in full correct colour (run 1 frame
  `stage5-load-a.png`).
- The load travelled **past M5B23's death point**:
  IMAGESLOT reached **85 serves** (M5B23: 77) and the
  MUSIC arena served repeatedly, before the end. Load
  bracket: 123,959 ms of guest time (witness W31LIVE
  loaddur), against M5B23's shorter Azahar leg.

## The death certificate (run 2)

`Z_Malloc(): Failed to alloc 65581 bytes (TAG_FILESYS)` —
**the identical 65,581 B request that killed M5B19**,
recurring now three walls later. Census printed
immediately before the failure:

- Process heap: arena=100,597,760, uordblks=98,339,000,
  **fordblks=2,258,760 in 8,253 blocks** — 2.26 MB free,
  no block big enough. Contiguity, again.
- **LINEAR free=1536** — the linear heap essentially
  empty at the death (M5B23's death census: 23,424).
- Every dedicated container healthy: BSPSLOT released
  (serves=1, busyfallbacks=0), BIGSLOT held 11,802,401,
  MAPGLA held 2,178,413, FSSLOT serves=44, IMAGESLOT
  serves=85 and free, music arena served and holding,
  hunk live 11,312,100 with largest free block 2,304,536.
- Exit via the game's own `Sys_Error`; the Witness
  streamed to a clean **W31END**; exit line reads
  `JKA3DS tag=M5B24 EXIT clean`; COMMIT at exit
  185,880,576 bytes (177.3 MiB). No emulator fault.

## Run 1's silent stop — reported as observed

Run 1's guest stopped ~38.6 s (guest time) into the load
bracket, at IMAGESLOT serve 52, mid texture-upload
(texture 2246's mip chain). No death certificate, no
W31END, no exit line; the witness file froze at the same
guest instant (its sampler is an independent thread —
in every prior park in this lineage it kept streaming);
Azahar's own service log ends at the same moment with
the engine's routine FS wildcard probes; host CPU for
the emulator fell to ~0 and its main window returned to
the title list. Run 2 — same CIA, same path — passed
that point without incident and ran 3× deeper to a clean
certificate, which is why run 1's stop is recorded as an
**emulator/host event, not a build property**: a guest
fault in this lineage has never once taken the sampler
down with it, and the identical software travelled past
the spot on the very next boot. It is recorded here in
full because the gate reports what it saw; it does not
change the build's verdicts, which rest on run 2 and on
run 1's frames.

## Verdict

M5B24 (f36a9ee6): **both of Claude's fixes proven in the
gate** — GLMHUNK routes the model pins into the hunk
(the M5B23 killer model served from the region; the
region 83% live at the death instead of 90% empty), and
the load pump draws (loadpumps=162; the counter visible
mid-load in frames). Menu, difficulty, creation and saber
all present as in M5B23; pre-BEGIN texture failures
unchanged at 23. The load travelled deeper than M5B23
(85 vs 77 IMAGESLOT serves, ~124 s bracket) and died on
the carried wall's oldest address: the 65,581 B
TAG_FILESYS request, against a process heap holding
2.26 MB in 8,253 pieces and a linear heap at 1,536 B.
The CIA ships per the Claude rule, with this note
alongside; Nate's hardware run is the verdict — Claude's
named questions are the boot, the counter counting up on
the real panel, and whether the map finally reaches.
