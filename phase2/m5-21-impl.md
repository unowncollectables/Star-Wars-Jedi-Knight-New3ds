# M5B21 — build note (Claude hand-back, built as-is)

**What it is:** M5B19 whole + Claude's MODELDUMP,
from PR #1 on unowncollectables/Star-Wars-Jedi-Knight-New3ds
(head `claude/project-thread-70yvpq` @ e5ad3fff,
base main @ 57b09f01 = the M5B19 push — provenance
clean). Built under Nate's Claude hand-back rule:
his changes as they are, no edits; the Azahar gate
added as reporting only.

## Claude's delta (3 files, placed as-is)

- `phase2/m4/rd-vanilla/tr_model.cpp` (+41 lines):
  the MODELDUMP block in
  `RE_RegisterMedia_LevelLoadBegin` — on every
  change of map name, `RE_RegisterModels_DeleteAll()`
  (the engine's own `eForceReload_MODELS` /
  `devmapmdl` path) drops the model-binary cache
  **before** the load instead of at LevelLoadEnd,
  printing the `JK MODELDUMP … freed=` receipt.
  Opt-out: `-DJK_NO_MODELDUMP_ON_MAPCHANGE`.
- `phase2/build-m5-21.sh` (added): the M5B19 build
  script with TAG=M5B21, VER=26624 (26.0.0 — clears
  his private M5B20 test CIA at 25.0.0). Run
  unmodified; log `phase2/build-m5-21-ship.log`,
  exit 0.
- `phase2/modeldump-before-load.md` (added): his
  design record — reasoning, receipt, falsifier.

## The build

- CIA: `builds/jka3ds-M5B21.cia` — 2,567,616 B,
  SHA1 `7861c85d077d5a3a8bd0dd9bb039c9bc576a7266`.
  Sibling `builds/jka3ds-M5B21.3dsx` (4,239,952 B)
  and `phase2/dist/M5B21.elf`.
- TMD parse-back (parser validated against the
  M5B19 CIA first): **title 0x0004000004A4C200,
  version_raw 26624 = 26.0.0**. ELF self-identifies
  (BUILD_TAG M5B21 strings; the run's log is
  `m5b21.log`).
- No SD changes. The 26.0.0 stamp installs over the
  25.0.0 M5B20 test CIA and every earlier M5 build.

## Gate outcome (summary; full record in
## `phase2/m5b21-azahar-visual-gate.md`)

Azahar visual gate, **booting the installed CIA**
(the M5 harness installs the CIA and boots its
.app — not the .3dsx). One run, real user path:
menu PASS, difficulty PASS, creation PASS (saber
screen reached), load FAIL, in-game UNREACHED.

At BEGIN both receipts the test card names are
present:

- `JK MODELDUMP map=yavin1 prev=(menu) models=9
  bytes before=19848006 after=0 freed=19848006` —
  **freed ≈ 19.8 MB**, as designed.
- `BSPSLOT claim-sized carve taken for claim
  size=8153500` → `init OK backing=8388608` — the
  M5B18 fix his M5B20 test lacked, present and
  exercised.

The load travelled past every M5B17–B19 death
point (MAPGLA served, IMAGESLOT 55 serves) and
died on a **new** request — `Z_Malloc 1303181 B
(TAG_FILESYS)` with fordblks=21,736,904 in 9,240
blocks at arena=100,581,376: the same contiguity
disease, deeper in and on a larger request, every
container healthy. Clean Sys_Error exit, W31END
present. **MAP REACHED remains absent in Azahar.**
Claude's falsifier read: freed printed 19,848,006
(151,994 B under his 20 MB line) and the load
still died TAG_FILESYS at the ceiling — the margin
bought distance, not arrival; his record names the
extent re-price as the next structural step.

**The hardware question is unchanged and now
better-margined:** whether yavin1 reaches the map
on Nate's console. Watch `m5b21.log` at BEGIN for
the MODELDUMP freed= line (~20 MB) and the BSPSLOT
claim-sized carve taken line.
