# STAR WARS JEDI KNIGHT — M5B23 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B23.cia`, CIA **28.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 28672 = 28.0.0), SHA1
`c8188af6c23ba340fe052dd520953cd84bb71db7`.
M5B23 = M5B22 whole + Claude's one-line PACK16 double-free
fix (PR #1, head c60aca3b; impl record `phase2/m5-23-impl.md`),
built as-is with his `phase2/build-m5-23.sh`. The gate is
additive reporting: it changed no code and held no delivery.

**Gate target:** the harness
(`scratch/azahar-m5b23-visual/gate.sh` + `drv.sh`, the M5
visual-gate harness carried per-rung, adapted only for run
dir / CIA / log name) **installs the CIA into Azahar's
emulated SD and boots the installed title**
(`…/title/00040000/04a4c200/content/5b1c4d99.app`). It does
not boot the .3dsx.

**Path driven (one run):** boot → NEW → difficulty →
creation → saber screen → BEGIN GAME → yavin1 load. Real
user path, touch driven, calibrated in-run against the
engine's TAP receipts (bottom-screen origin (480,478),
UI = 2×(root − origin); NEW click receipt (100,224),
NEXT/BEGIN receipts (520,456)) — the same receipt-verified
targets as M5B19–B22. Evidence:
`phase2/scratch/azahar-m5b23-visual/evidence-20261209-135012/`
(stage frames + `run1-ship-m5b23.log` +
`run1-ship-m5b23-witness.log`).

**The headline check — the M5B22 park point is GONE.** The
M5B22 final build stopped at 188 log lines, last line
`...skipping ARB glow shader init`, main thread never
returning from the first frame-begin. This build's log
passes line 188 and keeps going — 1,033 lines by the menu
frame, frames advancing (fps≈49 in the status lines). The
one-line fix holds in the gate. (The identical park
reproduced on Nate's hardware for M5B22; the hardware run
of M5B23 is the confirming verdict.)

Azahar ran at 11–39% speed throughout (a Sam build shared
the VM); all verdicts below are frame/log based, not
timing based.

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** | Frame `stage1-menu.png`: STAR WARS / JEDI KNIGHT: JEDI ACADEMY logo **clean and correct** — the PACK16'd 512×512 logo texture that rendered scrambled (mirrored, striped) in M5B22 renders properly now. NEW/LOAD/CONTROLS/SETUP/EXIT legible, clean dark-blue backdrop. White centre emblem = the standing F2-family emulator seat (same as M5B21). Bottom panel dark with M5B23 tag + KEYS pill — not white; zero `texture 1: C3D_TexInit 512x256 failed` lines. |
| 2 — difficulty | **PASS** | Frame `stage2-difficulty.png`: SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible; the standing white header band identical to the M5B17–B21 stage-2 frames. |
| 3 — creation | **PASS** | Frame `stage3-creation.png`: CHARACTER CREATION presents complete — SPECIES Twi'lek Female, COLOR swatches in colour, APPEARANCE HEAD/TORSO/LEGS, BACK/EXIT/NEXT. **The blown-out panel of M5B21/B22-run-1 is healed**: the PACK16-carried UI art displays correctly. The character model still renders as a white silhouette and the appearance boxes white — the standing seat from the remaining texture failures (below), present in this form since before PACK16. |
| 4 — saber | **PASS** | Frame `stage4-saber.png`: LIGHTSABER CREATION presents — Standard Saber, HILT Arbiter, BLADE COLOR swatches, COMBAT STYLE: MEDIUM, BEGIN GAME legible; washed-white backdrop = the same standing seat as M5B21's stage 4. |
| 5 — the load | **FAIL — deeper than M5B21** | Death certificate below. MAP REACHED remains absent in Azahar. |
| 6 — in-game | **UNREACHED** | The load never completed. |

## Texture receipts (Claude's predicted reads)

- PACK16 fired from the first texture: session-final receipt
  `jkaGL PACK16 rgb565=44 rgba4=5 saved=7725952 bytes`.
- Hard `C3D_TexInit WxH failed` lines **before BEGIN: 23** —
  against M5B21's 77 and M5B22-run-1's 79. "Far fewer", as
  his script header predicts. (A further 24 pre-BEGIN lines
  are the handled ETC-mipmap → RGBA8 fallback pairs, a
  separate class.)
- The remaining 23 are the standing white-draw seat: the
  creation model silhouette and the saber backdrop above.

## Stage 5 — the run, receipt by receipt

BEGIN GAME → `Server: yavin1`:

- `JK MODELDUMP map=yavin1 prev=(menu) models=9 bytes
  before=19848006 after=0 freed=19848006` — byte-identical
  to M5B21/M5B22-run-1.
- `BSPSLOT claim-sized carve taken for claim size=8153500`
  → served → released, backing returned.
- `JKBTM state=LOADING` fired. The top screen presented
  the yavin1 loading art (three Jedi, purple sabers,
  starfield — frame `stage5-load-c.png`) **in full colour
  and correct**: a large PACK16-class texture displaying
  exactly as authored, mid-load.
- The load travelled **past M5B21's death point**:
  IMAGESLOT reached **77 serves** (M5B21 died at 55) and
  the MUSIC serve printed, before the end.

## The death certificate

`Z_Malloc(): Failed to alloc 131117 bytes (TAG_FILESYS)` —
a **new request** (M5B21: 1,303,181 B at 55 IMAGESLOT
serves). Census printed immediately before the failure:

- Every container healthy: BSPSLOT returned (serves=1,
  busyfallbacks=0), BIGSLOT held 11,802,401, MAPGLA held
  2,178,413, FSSLOT serves=38, IMAGESLOT serves=77 and
  free, hunk region 10,672,984 B free in one block, music
  arena fully free and untouched.
- **LINEAR free=23424** — the conspicuous number in this
  census (M5B21's death census showed LINEAR
  free=11,782,144 and died on arena contiguity). The wall
  has moved seats again: this load consumed the linear
  heap to 23 KB and died on a 128 KB FILESYS request with
  every dedicated container reporting healthy.
- Exit via the game's own `Sys_Error`; the Witness
  streamed to a clean **W31END**; the run's exit line
  reads `JKA3DS tag=M5B23 EXIT clean`; Azahar returned to
  its title list (frame `stage5-death.png`). No emulator
  fault, no park.

## The bottom-screen counter — not observed in Azahar

The exit line reads `JKBTM draws=10 transfers=10
lastState=LOADING witlive=1 loadpumps=0`: in this gate
the load pump **never presented** — bottom-panel crops
from three load frames are byte-identical, the visible
panel frozen at its CREATION-state content while the log
proves the state machine entered LOADING. Bottom-panel
transfers are a known unfaithful seat in Azahar in this
lineage (the F2 family; cf. M5B21 stage 1's white bottom
screen, M5B22's emulator-only bottom behaviours), and
the ticking counter has never been visually verified in
the emulator in any rung. **Whether the counter ticks
live is a hardware question** — it is the named watch
item on the M5B23 test card, exactly as Claude's run
instructions frame it ("watch the bottom-screen
counter").

## Verdict

M5B23 (c60aca3b): **the M5B22 boot park is FIXED** —
menu, difficulty, creation and saber all present, the
PACK16 art displays correctly everywhere it was checked
(logo, creation UI, loading art), pre-BEGIN texture
failures fell 77 → 23, and the load travelled deeper
than any M5 build before dying on the carried
TAG_FILESYS wall at a new address. The CIA ships per
the Claude rule, with this note alongside; Nate's
hardware run is the verdict on the park fix and the
bottom counter alike.
