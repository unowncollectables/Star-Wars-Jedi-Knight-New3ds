# STAR WARS JEDI KNIGHT — M5B18 Azahar Visual Gate

**Build:** `builds/jka3ds-M5B18.cia`, CIA **23.0.0**
(TMD parse-back verified: title 0x0004000004a4c200,
version_raw 23552 = 23.0.0).
**Binaries gated:** run 1 — the §1-only build, SHA1
`1f419652a8d2b0344d1c4cbc860e9ff36322c0af`; runs 2–3 —
the §1+§2 build, SHA1
`0e1a9f58bf735e5fd02a2652ff105467568db913`.
**Host gates (both builds):** ARENACHURN twin
(`builds/jka3ds-M5B18G.cia`) RESULT PASS, legs 0–7,
fails=0 skips=0. §1 leg 7:
`take1=8388608 take2=18087936 busyadded=1`. §2 leg 7:
`take1=8388608 take2=18087936 take3=1835008
busyadded=1` (the return-at-release ladder).
**Path driven (every run):** boot → NEW → difficulty
→ creation (completes, presents) → saber screen →
BEGIN GAME → yavin1 load. Real user path, touch
driven, no auto-launch. JK gated last in the standing
priority (Jak > Sam > JK).

## Environment note — the service restart

A service restart hit at ~17:45 UTC (Dec 8) while
this gate was queued. It killed the first run-3 boot
attempt mid-install (evidence dir
`evidence-20261208-174518` — aborted; **no receipts
from that window are counted**). Run 3 below was
re-run cleanly after the restart
(`evidence-20261208-174602`). Runs 1–2 also shared
the VM with other lanes' Azahar instances (emulator
speed 19–36%); run 3 ran alone (56–89%).

## Stage verdicts

| Stage | Verdict | Evidence |
|---|---|---|
| 1 — menu | **PASS** (×3 runs) | Menu frame: logo + NEW/LOAD/CONTROLS/SETUP/EXIT legible, backdrop the clean dark-blue panel art — **no confetti** (the M5B17 ETC1 PACK-PIXIDX fix holding in the M5B18 binary). Emblem white = the decided F2-family emulator seat. |
| 2 — difficulty | **PASS** (×3 runs) | SELECT SKILL LEVEL, PADAWAN/JEDI/JEDI KNIGHT/JEDI MASTER, BACK/EXIT/NEXT legible; the standing white band identical to M5B17's stage-2 frame of the same screen. |
| 3 — creation | **PASS** (×3 runs) | CHARACTER CREATION presents (SPECIES Twi'lek Female, COLOR, APPEARANCE HEAD/LEGS, BACK/EXIT/NEXT), PREVIEWDRAW receipts live, SKINFRAME split stream clean. **No 225,963 B death in any run** — the M5B17 deferral + M5B18 claim work carried the leg every time. |
| 4 — the load | **FAIL** | Three runs, three endings, none MAP REACHED — see below. |
| 5 — in-game | **UNREACHED** | No run completed the load. |

## Stage 4, run by run

**Run 1 (§1 build, `evidence-20261208-164719`).**
The claim-sized carve **TOOK at BEGIN**: BOUNDARY
census (mallinfo arena=84,963,328 uordblks=83,702,816
fordblks=1,260,512 ordblks=8,176) →
`BSPSLOT claim-sized carve taken … size=8153500` →
`init OK backing=8388608` → serve 8,153,500 → LOAD
STARTED. The take fits the remaining extent
(100,663,296 − 84,963,328 = 15,699,968 ≥ 8,388,608;
the census-bound take never could). The load then
died at **M5B17's exact request** —
`Z_Malloc(): Failed to alloc 65581 bytes
(TAG_FILESYS)` — arena at the ceiling
(100,630,528), fordblks=3,410,552 in 7,954 blocks:
a contiguity death at the extent ceiling. §1 alone
does not close stage 4. (§2's trigger, as
pre-registered in the brief.)

**Run 2 (§1+§2 build, `evidence-20261208-173215`).**
§2 fired exactly as designed: BOUNDARY RESET
released both empty arena backings (post-reset
fordblks 1,260,512 → 11,741,344), carve took, and at
CM's release the slot **returned its 8,388,608 B
backing**. The load then **wedged solid** at texture
2465 (FSSLOT 51, IMAGESLOT 87): the Witness sampler
froze at identical timestamps (seq=159182,
engframes=2457, draws=141279, waypoint UPLOAD /
SWAP_RET) and never advanced again — the
previously-convicted GX-queue park class (M5B16's
library-race finding, held out of this rung's
scope), here freezing the whole process, sampler
included. **Inconclusive on the totals question** —
the park struck ~at the run-1 death's serve counts,
before the 65,581 B request could acquit or convict
§2. Receipts preserved in the evidence dir; the
park is not M5B18's mechanism and is not counted
for or against §2.

**Run 3 (§1+§2 build, post-restart, clean,
`evidence-20261208-174602`).** §2 fired as designed
again (post-reset fordblks=11,741,336; slot backing
returned; stats read `released`). Then the reset's
PNG scope convicted itself: the load's first PNG
claim tried to re-carve the released arena and
**`png arena init FAILED (backing 5242880 bytes) —
tag stays on the libc path`** — the 5.24 MB re-carve
found no contiguous home in the by-then-churned
pool (the M5B5-era lazy-carve lesson, relearned).
PNG rode libc for the rest of the load and died at
**`Z_Malloc(): Failed to alloc 2097152 bytes
(TAG_TEMP_PNG)`** (FSSLOT 33, IMAGESLOT 42) with
fordblks=26,475,376 in 8,958 blocks — again a
contiguity death, earlier and on a different
request. The workspace arena, by contrast,
re-carved mid-load and drained clean (death dump:
livepayload=0, one free block) — its release is
benign. The slot's return-at-release is unindicted:
run 3 died on the PNG claim, not on totals.

## What this gate proves and does not prove

PROVEN:
- **§1, the claim-sized take, is correct and
  sufficient at the boundary** (carve receipts in
  three runs; the extent arithmetic closes in the
  log: the 8,388,608 B take fits the 15,699,968 B of
  remaining extent, the 18,874,368 B bound take
  cannot). ARENACHURN leg 7 passes on both builds.
- **§2's machinery works as written** — the reset's
  receipts, the post-reset mallinfo, the
  return-at-release, and the `released` stats state
  all fired exactly as designed, twice.
- Everything M5B17 proved still holds: ETC1 frame
  cleanliness, the FSSLOT structural bracket (both
  bypasses at FS_Startup, every run), stages 1–3.

CONVICTED:
- **§2's PNG scope.** The PNG arena is load-bearing
  during the load (run 1's census: its peak grew
  1,050,624 → 2,099,200 across the load leg) and
  must never be boundary-released; its re-carve is
  exactly the mid-load fragmented-heap gamble the
  container programme exists to remove.

UNANSWERED:
- **The totals question** — whether §2's returned
  headroom (workspace 5,242,880 + slot 8,388,608 =
  13,631,488 B in large blocks, PNG kept) closes
  run 1's 65,581 B death. Run 2 parked at its
  doorstep; run 3 died earlier on the PNG scope.
  No run has yet carried a correctly-scoped §2
  through the death point.
- The hardware read (unchanged from M5B17): the
  process heap is the binary's own declaration and
  faithful; the load leg's appetite inside it is
  Azahar-inflated (RGBA8 staging). Whether yavin1
  loads inside this extent on Nate's hardware
  remains genuinely open.

## Verdict

**GATE FAIL — stage 4. M5B18 is HELD. No test
card, no delivery**, per the standing rule (deliver
only on a full gate pass). Per the brief, the §2
iteration is spent; the failure is filed as the
rung's verdict with the decision space re-priced
below — not silently retried.

## Decision space, re-priced for the next rung

1. **§2 with the corrected scope (the priced first
   spend):** boundary reset releases the WORKSPACE
   arena only; the PNG arena keeps its backing and
   its proven service; the slot keeps
   return-at-release. Expected pool effect:
   +13,631,488 B in two large blocks across the
   boundary and the load's first minutes, against a
   death that needed a 65,581 B contiguous span with
   3.41 MB shredded free. The change is one line of
   scope in already-proven machinery — but it is
   the NEXT rung's spend, on this gate's evidence,
   not a quiet patch to this one.
2. **If (1) still dies at the ceiling:** the
   remaining answers are structural, in M5B17's
   pricing order — the hunk's campaign growth is a
   different wall; the honest next questions are
   the extent itself and the hardware read (the
   M5B13 precedent reached further on hardware with
   the same 96 MiB extent and ETC-sized textures).
3. **The park is becoming a gate tax:** one of the
   §2-era runs wedged on the convicted GX-queue
   library race. If it keeps eating gate runs, it
   stops being a held footnote and becomes the
   programme's blocker — that call is above this
   rung.

## Unproven residue (carried, per the gate standard)

- MAP REACHED / stage 5: never observed on any
  M5-rung build in Azahar.
- The totals question (above).
- The hardware read of the load leg (above).
- Campaign claims above yavin1 (taspir2's
  18,087,936 B take) are twin-proven only
  (ARENACHURN leg 7), never gate-driven.
- Music in-game, save/load, the Witness's UDP
  discovery (W31HEAD fired on core 2 in every run;
  discovery itself remains the standing
  never-fired item from the Witness programme).

## Evidence

- Run 1: `phase2/scratch/azahar-m5b18-visual/
  evidence-20261208-164719/` (frames + preserved
  engine/Witness logs).
- Run 2: `…/evidence-20261208-173215/` (frames +
  `run2-ship-m5b18.log` + Witness log, park
  freeze at seq=159182).
- Run 3: `…/evidence-20261208-174602/` (frames +
  `run3-ship-m5b18.log` + Witness log).
- Aborted restart window: `…/evidence-20261208-
  174518/` (install only; no receipts counted).
- Twins: `…/evidence-arenachurn-twin/
  arenachurn-twin-m5b18g.log` (§1 build) and
  `arenachurn-twin-m5b18g-ss2.log` (§2 build).
- Brief: `phase2/m5b18-brief.md` (§2 activation
  recorded there). Impl: `phase2/m5-18-impl.md`.
