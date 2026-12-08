# STAR WARS JEDI KNIGHT — M5B18 brief (23.0.0)

Predecessor: `m5-17-impl.md`, `m5b17-azahar-visual-gate.md`.
The rung: **the claim-sized BSPSLOT carve + the
creation→load heap boundary.** M5B17 proved both its
spends and convicted its own headline mechanism in
deferred form; this rung spends the gate doc's priced
decision space, in its order.

## Conclusions spent (all applicable research, named)

1. **M5B17 gate, stage 4 (the conviction this rung
   answers):** at BEGIN, with BIGSLOT holding the
   11,802,401 B GLA and the hunk live, the deferred
   18,874,368 B carve FAILED (`run3-ship-m5b17.log`
   line 1459) — the fragmented heap has no 18 MiB
   contiguous span at the creation→load boundary.
2. **The same run's decisive measurement (the
   claim-sizing proof):** the claim that triggered the
   failed carve — CM's disk image, 8,153,500 B — then
   SUCCEEDED through Z_Malloc's libc fallback, and the
   load ran ~2,800 lines deeper on fallback routes
   before dying elsewhere. An 8.15 MB contiguous take
   existed at BEGIN; the 18.87 MB census-bound take
   did not. Claim-sizing is convicted by the run's own
   evidence, not by hope.
3. **Claim shape (M5B7 routing, unchanged):** on the
   SP path the slot has exactly one claimant per map —
   CM's cached disk image (TAG_BSP_DISKIMAGE); the
   renderer parses from the cached image (no second
   claim). The image is retained as the respawn cache
   and releases at the next CM_LoadMap's ditch-old
   step / CM_DeleteCachedMap. A map's claim = its BSP
   file size.
4. **Prices (campaign-container-table.md §1/§4):**
   yavin1's claim 8,153,500 B; campaign max taspir2
   18,006,317 B → the slot's census bound stays
   18,874,368 B as the CEILING. Every map's claim is
   in the table; the growth ladder is priced by it.
5. **M5B17's second death (the boundary problem):**
   even with the image served (by fallback), the load
   died at a 65,581 B TAG_FILESYS request with the
   process heap 96.3% consumed, fordblks=3,766,656 in
   7,676 blocks. The zone held only 32.9 MB of the
   96.8 MB in use — the load leg's appetite is
   dominated by non-zone libc consumers. So §1 alone
   may not close stage 4; §2 is pre-named, evidence-
   scoped, and conditional (below).
6. **M5B17 stage 3 (carried, proven):** the BSPSLOT
   deferral carried creation — the 225,963 B death of
   M5B15 ×3 / M5B16 never fired. The deferral stays;
   §1 changes only WHAT the first-use take asks for.
7. **Container-patterns discipline:** census = floor,
   generosity = directive; a container that cannot
   grow names its blocking budget line. BSPSLOT's
   growth path's blocking line is the process heap's
   contiguous span at the claim instant — receipted
   per claim by §1's lines, so a future failure names
   its price instead of re-opening the question.
8. **Carried proven (unchanged):** the ETC1
   PACK-PIXIDX fix (KAT-gated, frame-proven stage 1),
   the FSSLOT structural bracket, the F3/F4 input
   fixes, music Option A (12 MiB, linear), every other
   container at its M5B17 size and timing.

## HELD register (named, with reasons)

- **Hunk region campaign growth** (priced 18–22 MiB,
  campaign-container-table §4): a later-map wall
  (taspir2), not yavin1's; growth displaces the same
  process pool this rung is trying to close stage 4
  with. Held until MAP REACHED exists.
- **MAPGLA growth:** not required (worst reachable
  pair fits, 335,876 B spare — table §2). Held.
- **Music Option B (11 MiB) / C (IMAGESLOT shrink):**
  pre-priced triggers only; neither fires on this
  rung's evidence. Held.
- **Stereo (#40) and aspect:** Nate's decisions,
  papers build-ready. Held for his word.
- **The hardware read on the load leg:** genuinely
  open (M5B17 gate doc) — Azahar's process appetite
  is inflated by its texture path; whether the carve
  or the load dies on hardware is NOT settled. The
  standing rule stands anyway: delivery only on a
  cleared gate. Not this rung's shortcut.

## §1 — Claim-sized first-use take (the headline spend)

In `z_memman_pc.cpp`'s BSPSLOT, replace the fixed-size
one-shot init with a claim-sized ensure, keeping the
M5B17 deferral (first use is still the carve point):

- **Take size:** `take(iNeed) = min(roundup(iNeed,
  256 KiB), JK_BSP_SLOT_BYTES)`. The 256 KiB quantum
  absorbs the header/tail and the +1 B renderer-read
  sibling shape so a map's second claim never re-carves
  over bytes. yavin1's take: 8,388,608 B (vs the
  18,874,368 B that failed). taspir2's take:
  18,087,936 B, inside the bound.
- **No backing:** malloc(take). Success → carve
  receipt naming take + claim + claimant. Failure →
  the FAILED line names the TAKE (what was actually
  asked), and the failure is latched PER TAKE SIZE
  (a later claim needing a different take retries; a
  same-take claim falls back without re-printing).
- **Growth:** backing held but too small for a claim,
  slot FREE → malloc the new take FIRST; on success
  free the old backing and adopt (growth receipt:
  old → new, claim); on failure keep the old backing
  and fall the claim back loudly (growth-failed
  receipt; latched per take size like the carve).
  The backing is never surrendered for a growth that
  hasn't already succeeded.
- **Held-undersize:** a claim larger than the backing
  while the slot is HELD cannot grow under a live
  block → fallback with its own receipt (held size +
  claim named). Unreachable on the SP path by §3 of
  the spend list; the receipt exists so the shape can
  never arrive silently.
- **Oversize:** a claim whose iNeed exceeds the
  census bound keeps today's oversize fallback,
  decided BEFORE any carve attempt.
- **Stats:** the BSPSLOT stats line prints the
  current backing (the take) AND the bound, with the
  not-initialised / init-failed / held / free states
  kept readable.
- **Boundary census (instrumentation riding §1):**
  at the FIRST BSP-class claim attempt, one-shot,
  print the mallinfo line (M5ZMALLINFO format) plus
  Z_Details_f()'s tag table — the death-dump evidence,
  taken at BEGIN instead. This is §2's scoping
  instrument: it names the creation leg's residents
  at the boundary, by tag, before the load spends
  anything.

## §2 — Heap reset at the creation→load boundary (CONDITIONAL)

Implemented ONLY if §1's build fails stage 4 in the
gate (carve taken but the load still dies on process-
heap exhaustion, or the claim-sized take itself
fails). Scope from §1's boundary census + the gate
run's mallinfo: free/rebuild the creation leg's dead
tenants at the boundary (the census names them by
tag; the reset touches only what the census convicts
as dead-at-BEGIN). The mechanism (tag-free at the
server-spawn boundary vs a UI-shutdown flush) is
chosen from that evidence, not before. If §1 closes
stage 4 alone, §2 is NOT built and the census stands
as its receipt.

## §3 — Host gate: ARENACHURN leg 7 (BSPSLOT claim ladder)

The churn twin gains a leg driving the REAL
Z_Malloc/Z_Free path with TAG_BSP_DISKIMAGE claims:
(i) yavin1's claim (8,153,500) serves from the slot
with backing == 8,388,608; (ii) release; (iii) the
taspir2 claim (18,006,317) grows the backing to
18,087,936 and serves; (iv) a second claim while held
takes the busy fallback; (v) release; (vi) a small
claim serves from the grown backing (no shrink). The
leg ends with a gate-only reset that frees the
backing and zeroes the slot's statics, so the twin's
continued boot receipts stay comparable to M5B17's.
(The served-claim LoadStarted hook firing in the
twin is a known leg artifact, noted in the leg's
comment.)

## §4 — Relabel, build, gates

- Relabel M5B17 → M5B18 (quote-aware pass, literals
  only, comments preserved). TAG=M5B18 drives log
  name, header, bottom-screen tag, witness tag.
- CIA version **23.0.0** (VER = 23 << 10 = 23552);
  TMD parsed back from the shipped CIA before any
  delivery claim.
- Host gates: ARENACHURN (legs 0–7) PASS; ship boot
  receipts (W31HEAD JK/18, MUSIC ladder unchanged,
  both structural bypasses, MENU REACHED, zero
  BSPSLOT lines before BEGIN).
- Full Azahar visual gate, stages 1–5, isolated
  harness, installed-CIA boot. **Gate priority:
  Jak > Sam > JK — this gate flies last and yields
  the display.**
- **MAP REACHED is the headline receipt.** CIA +
  test card delivered ONLY on a full gate pass,
  with the written unproven-residue list. A stage-4
  failure after §1 triggers §2 (one iteration); a
  failure after §2 is filed as the rung's verdict
  with the decision space re-priced — not silently
  retried.

## §2 ACTIVATION (recorded Dec 8, 2026, after gate run 1)

§1's build ran the full gate: stages 1–3 PASS, and at
BEGIN the claim-sized carve TOOK (backing=8,388,608,
serve 8,153,500, LOAD STARTED) — then the load died at
M5B17's exact request (65,581 B TAG_FILESYS) with the
arena at the extent ceiling, fordblks=3,410,552 in
7,954 blocks. §2's trigger as written above ("carve
taken but the load still dies on process-heap
exhaustion") is MET, and §2 is implemented in the same
build, scoped by run 1's boundary census:

- The census acquits the zone's creation tags (zone =
  23.2 MB of 83.7 MB in use; FILESYS identical at the
  death = permanent; MODEL_GLM is the renderer's
  session cache, not the UI's to free). No tag-free.
- The provably dead weight is container backing:
  workspace + PNG arenas both livepayload=0 at the
  boundary (5,242,880 B each, empty) → returned at the
  boundary via JKArena_ReleaseBacking; they re-carve
  lazily on next claim.
- The slot's own backing sat idle from CM's early
  release to the death (state=free in the dump) →
  JKBSPSlot_Release now returns it; the next claim
  re-carves claim-sized.
- Total returned across the boundary + the load's
  first minutes: 18,874,368 B in three large blocks,
  against a death that was contiguity, not totals.

Full record: `m5-18-impl.md`; gate: `m5b18-azahar-
visual-gate.md`.

## §5 — The small debt: TEXTURE-SPEC correction

M5B17's KAT §6 hand-encode proved hand == layer ≠
tex3ds: the JK encoder faithfully implements
`~/workspace/jak-3ds-port/phase1/textures/
TEXTURE-SPEC.md`, and the SPEC's selector/byte-order
convention is the outlier. File the correction note
in that directory (the convicted convention stated
completely; the spec named as superseded on that
point; the Jak converter `fr3_to_tex.cpp` flagged
for the same audit). The Jak tree's code is NOT
edited from this lane.
