# STAR WARS JEDI KNIGHT — M5B19 brief (24.0.0)

Predecessor: `m5-18-impl.md`, `m5b18-azahar-visual-gate.md`
(the gate doc's re-priced decision space, item 1, is
this rung's spend, taken exactly as priced).
The rung: **the corrected-scope boundary reset** —
one scope line in proven machinery, nothing else.

## Conclusions spent (all applicable research, named)

1. **M5B18 §1 is PROVEN (the claim-sized take):**
   at BEGIN the 8,388,608 B take for yavin1's
   8,153,500 B claim fits the remaining extent
   (100,663,296 − 84,963,328 = 15,699,968 ≥
   8,388,608; the 18,874,368 B census-bound take
   never could), the serve lands, and the load
   starts — receipts in three gate runs plus
   ARENACHURN leg 7 on both M5B18 builds. Carried
   unchanged.
2. **M5B18 §2's machinery works as designed:**
   the boundary reset's receipts, the post-reset
   mallinfo (fordblks 1,260,512 → 11,741,344), the
   slot's return-at-release, and the `released`
   stats state all fired exactly as written, twice.
   The machinery is not the problem; its scope is.
3. **The conviction this rung answers (M5B18 gate
   run 3):** §2's PNG half convicted itself. The
   PNG arena is LOAD-BEARING during the load — run
   1's census measured its peak growing 1,050,624
   → 2,099,200 B across the load leg — and
   releasing its backing at the boundary lost the
   re-carve gamble: `png arena init FAILED
   (backing 5242880 bytes)`, PNG rode libc, and
   the load died at a 2,097,152 B TAG_TEMP_PNG
   claim with fordblks=26,475,376 in 8,958 blocks.
   PNG must never be boundary-released.
4. **The workspace half is acquitted by the same
   run:** the workspace arena re-carved mid-load
   and drained clean (death dump: livepayload=0,
   one free block). Its release is benign.
5. **The slot's return-at-release is unindicted:**
   run 3 died on the PNG claim, not on totals;
   the return fired and read `released` in both
   §2 runs. Kept.
6. **The priced yield of the corrected scope:**
   workspace 5,242,880 B + slot return 8,388,608 B
   = **+13,631,488 B in two large blocks** across
   the boundary and the load's first minutes,
   against run 1's death — a 65,581 B contiguous
   request with 3,410,552 B free in 7,954 blocks
   (a contiguity death at the extent ceiling).
7. **The M5B18 run-2 lesson (gate discipline):**
   one of the three runs wedged on the previously
   convicted GX-queue park class (Witness sampler
   frozen at identical timestamps, waypoint
   UPLOAD/SWAP_RET). A run that wedges that way is
   recorded as the park class — inconclusive,
   counted neither for nor against the build.
8. **Carried proven (unchanged):** the ETC1
   PACK-PIXIDX fix (KAT-gated, frame-proven), the
   FSSLOT structural bracket, the F3/F4 input
   fixes, music Option A (12 MiB, linear), every
   other container at its M5B18 size and timing,
   the BSPSLOT deferral + claim-sizing.

## HELD register (named, with reasons)

- **Hunk region campaign growth** (priced 18–22
  MiB): a later-map wall (taspir2), not yavin1's.
  Held until MAP REACHED exists.
- **MAPGLA growth:** not required (worst reachable
  pair fits). Held.
- **Music Option B (11 MiB) / C (IMAGESLOT
  shrink):** pre-priced triggers only. Held.
- **Stereo (#40) and aspect:** Nate's decisions.
  Held for his word.
- **The extent re-price + the hardware read:**
  NOT this rung's spend. They are this rung's
  pre-named closing section: if the gate still
  dies at the ceiling with the corrected scope,
  the gate doc closes with the structural case
  (extent re-price; the hardware read per the
  M5B13 precedent — that line reached further on
  hardware with the same 96 MiB extent) instead
  of a further in-rung iteration.

## §1 — The corrected scope (the rung's only spend)

In `JKBSPSlot_BoundaryCensus`
(`m4/code/qcommon/z_memman_pc.cpp`), the boundary
reset releases **the workspace arena only**.
`&jkArenaPng` is removed from the reset's release
set: the PNG arena keeps its backing for the
whole load and serves exactly as it did before
§2 existed. `JKBSPSlot_Release`'s
return-at-release is kept verbatim. Nothing else
in the machinery changes — the census, the
reset's one-shot placement, the release
precondition (provably empty, one free block),
and every receipt line keep their M5B18 shape.

Expected gate signature of the corrected scope:
post-reset fordblks rises by the workspace
backing only (≈1,260,512 → ≈6.5 MB, not run 2/3's
11,741,344), and NO `png arena init FAILED` line
can appear — PNG never re-carves.

## §2 — Relabel, build, gates

- Relabel M5B18 → M5B19 (quote-aware pass,
  literals only, comments preserved; the design
  block gains an appended M5B19 paragraph
  recording the scope correction, per the file's
  convention).
- CIA version **24.0.0** (VER = 24 << 10 =
  24576); TMD parsed back from the shipped CIA
  before any delivery claim.
- Host gates: ARENACHURN (legs 0–7) PASS on the
  twin; ship boot receipts (W31HEAD JK/19, MUSIC
  ladder unchanged, both structural bypasses,
  MENU REACHED, zero BSPSLOT lines before BEGIN).
- Full Azahar visual gate, stages 1–5, isolated
  harness, installed-CIA boot, real user path.
  **Gate priority: Jak > Sam > JK — this gate
  flies last and yields the display.** A run
  wedged on the GX-queue park class is recorded
  as such (inconclusive) and re-run, not counted.
- **MAP REACHED is the headline receipt.** CIA +
  test card delivered ONLY on a full gate pass,
  with the written unproven-residue list.
- **Stop rule:** if stage 4 still dies at the
  ceiling, this rung does NOT iterate. The gate
  doc's closing section carries the structural
  case (extent re-price / the hardware read),
  and the build is HELD with that as its verdict.
