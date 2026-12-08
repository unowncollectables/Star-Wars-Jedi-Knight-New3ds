# JK M5B16 — implementation record

*Brief: `phase2/m5b16-brief.md` (conclusions-spent §0, HELD §2).
Gate: `phase2/m5b16-azahar-visual-gate.md` — **FAILS at stage 3;
M5B16 is HELD, not delivered.** This record carries the lane's
three jobs as they landed.*

## Job 1 — the creation-leg census and the FSSLOT routing fix

**Census** (M5B15 gate run A2, the whole run, by size band; the
creation leg proper contributed one measured band read before the
truncation — jedi_tf/face.png, 367,619 B, busy — so the census is
the run the creation leg dies in):

| Band | FSSLOT serves | Busy fallbacks | Bytes (busy) |
|---|---|---|---|
| [256 KiB, 512 KiB) | 0 | 5 | 1,575,057 |
| [512 KiB, 1 MiB) | 1 (the resident) | 7 | 3,696,898 |
| [1 MiB, 10 MiB) | 0 | 9 (+6 pin-class, 8,031,646 B) | 12,583,317 |
| **Total** | **1** | **21** | **17,855,272** |

Plus 27 FS-arena misses / 25,886,918 B. Transients served: **0 of
21**.

**Why the slot served once — convicted from the routing code and
the gate log.** The single serve (log line 51, during FS_Startup)
was `size=780099 name=?` — FS_LoadZipFile's **buildBuffer**
(`m4/code/qcommon/files.cpp`): the pk3's permanent file directory,
a lifetime resident (freed only by FS_FreePak at FS shutdown). The
claim predicate (tag + size band + two name-based exceptions) has
**no lifetime axis**, and the buildBuffer is not an FS_ReadFile,
so both name guards are blind to it (name="?"). M5B14's band-floor
lowering (1 MiB → 256 KiB) admitted it: at 780,099 B it had ridden
libc in every build through M5B13 — whose hardware run had the
slot serving transients with zero busy fallbacks and completed
creation. Seized at startup, the single-holder slot never freed;
all 21 transients busy-fell to the libc/zone route. The second
structural alloc (420,897 B, the other big pk3's buildBuffer)
busy-fell and served fine from libc — the residents were never
the problem; the seizure was.

**Fix — the structural suppression bracket** (chosen over a
multi-holder free-list FSSLOT, which re-opens the M5B5
pin-sediment disease and cannot fit the 4,194,349 B transient
beside 1,200,996 B of residents in 5 MiB anyway; and over reviving
the FS arena for structural allocs, dominated):

- `z_memman_pc.cpp`: `JK_FS_StructuralBegin/End` +
  `jkFSStructuralDepth` / `jkFSStructuralBypass` beside the
  read-name hooks, with the design note; the FILESYS band route
  in Z_Malloc is skipped while depth > 0, with one bypass line
  per suppressed in-band alloc (`M5B16 FSSLOT structural bypass
  size=%d (pk3 directory build - resident, not a read; libc route
  by design)`); all three FSSLOT stats forms gained
  `structbypass=%d`.
- `files.cpp`: FS_LoadZipFile brackets the directory build —
  Begin after the unzGetGlobalInfo success check, End immediately
  before `return pack;` (the function's only success return; the
  bracket covers buildBuffer + fs_headerLongs + pack and nothing
  else).
- Churn-gate leg 6 (twin only): a bracketed 780,099 B alloc must
  NOT land in FSSLOT (bypass +1 exactly, slot left free); an
  unbracketed unnamed 524,333 B control MUST claim it
  (suppression is the bracket, not size/name); three named spike
  reads then serve 3/3.

**Proof:** ARENACHURN PASS incl. leg 6; in the ship gate run both
bypasses fired at FS_Startup (780,099 + 420,897) and the slot
served 20/20 transients with zero busy fallbacks and was `free`
in the death-time stats. The fix is convicted-good independently
of the stage-3 outcome.

## Job 2 — the music arena re-price: Option A stands, no code moves

Measured basis: M5B13's hardware run (no music carve; post-carve
linear free 25,519,104 B) completed creation AND carried the
yavin1 load to phase 5's tail, spending 12,775,936 B of linear
beyond the carves in total. With the 12 MiB carve, post-carve
free is 12,936,192 B ≥ 12,775,936 B → residual margin
**160,256 B**. M5B15/M5B16's Azahar linear readings were NOT used
as a pricing input (universal ETC→RGBA8 fallback inflates
per-texture cost up to 8×; the emulator's linear model was
already refuted by hardware: 24,612,480 claimed vs 12,775,936
measured). Defer-the-carve REJECTED (contiguity after the load
spends the free span; M5B13's music miss fired during load
unwind, the tightest moment; eager-at-youngest is the standing
discipline of every container in the line). Option B (11 MiB)
remains the pre-priced trigger fallback. Option C (IMAGESLOT
8→5 MiB) is Nate's word only — not taken. Process-side funding
refused by the measured death band (process carve floor
60,817,408 B; the shipped layout is already at it).

**The trade, stated:** music's proven fatal need (a 1,973,547 B
request died on the libc heap in two consecutive runs) keeps
first claim on linear slack; the 160,256 B residual is the
blocking budget line for every other linear claimant (sub-band
arena + MAPGLA growth stay deferred behind it). **Post-gate
amendment:** the stage-3 death has since convicted the *process*
heap as the binding budget for creation (see the gate doc) — that
conviction does not reach this re-price, which is a linear-heap
question; the process-heap rung it names (BSPSLOT carve
deferral) is a separate, new build decision.

## Job 3 — F1 re-fly: DISCRIMINATED (see the gate doc)

ETC1 conversion of the backdrop texture class convicted: arm A
confetti vs arm B clean artwork, same menu, same binary, arm
named in the log before any texture verdict (57 RGBA8 / 0 ETC1
in arm B). F1 leaves the HELD register as a convicted codec
defect; the fix rung sits behind the etc1-known-answer-plan gate
and is not in this build.

## Build + layout

- Relabel: quote-aware pass, M5B15→M5B16 inside string literals
  only — 128 literals across 11 files; zero M5B15 literals
  remain; 27 historical comment citations preserved per
  convention.
- CIA `builds/jka3ds-M5B16.cia` (SHA1
  96c401d814dc1e47599f941fb6b8ac603f9ba743), version **21.0.0**
  (21504) in the MAJOR field, title 0x0004000004A4C200 — TMD
  parsed back from the shipped CIA and verified before the gate.
- Layout unchanged from M5B15 except the routing fix: linear
  48 MiB (carves MAPGLA 11,534,336 + IMAGESLOT 8,388,608 + MUSIC
  12,582,912 = 32,505,856; post-carve free 12,936,192 hardware
  expectation); process carves 60,817,408 (BSPSLOT 18,874,368,
  hunk region 13,631,488, BIGSLOT 12,582,912, FSSLOT 5,242,880,
  FS arena 0).
- F3/F4 input fixes carried unchanged from M5B15 (convicted,
  fixed, proven there; re-exercised end-to-end by this gate's
  manual touch drive).

## HELD register outcome

- F1: **DISCHARGED — convicted** (codec rung separate, behind
  the known-answer gate).
- HUNK later-map wall, MAPGLA no-growth: carried, untouched.
- Stereo #40 + aspect: Nate's decisions, untouched.
- NEW from this gate: the process-heap creation wall and its
  named rung (BSPSLOT carve deferral; alternates: workspace/PNG
  arena shrink against measured peaks, zone re-price) — a new
  build decision for the parent/Nate, not silently folded into
  any future build.
- No test card was written: the gate failed, so there is nothing
  to hand Nate. `builds/jka3ds-M5B16.cia` is internal-only.
