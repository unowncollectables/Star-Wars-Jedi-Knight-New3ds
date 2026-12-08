# STAR WARS JEDI KNIGHT — M5B18 Implementation Record

**Brief:** `phase2/m5b18-brief.md` (conclusions
spent, HELD register, §1–§5; §2 activation recorded
in the brief after gate run 1).
**Gate:** `phase2/m5b18-azahar-visual-gate.md` —
**FAIL at stage 4; M5B18 HELD, not delivered.**

## §1 — Claim-sized first-use take (DONE, PROVEN)

All in `phase2/m4/code/qcommon/z_memman_pc.cpp`
(the BSPSLOT is private to that file):

- `JKBSPSlot_EnsureBacking(iNeed, psClaimant)`
  replaces the fixed one-shot init: take =
  roundup256K(iNeed) capped at `JK_BSP_SLOT_BYTES`
  (18,874,368 — the census bound is now a ceiling,
  not a size). Oversize is decided before any carve
  (oversize fallback, backing untouched). Growth:
  malloc-new-first, free the old backing only on
  success, only while the slot is FREE. A claim
  larger than the backing while HELD takes the
  named held-undersize fallback (counter
  `jkBspHeldUndersizeFallbacks`). A failed take
  latches per take size (`jkBspSlotFailedTake`) —
  no retry storm.
- Take arithmetic (header 48 B + tail 4 B on the
  claim): yavin1 8,153,500 → **8,388,608**;
  taspir2 18,006,317 → **18,087,936**; academy5
  1,601,177 → **1,835,008**.
- **Boundary census** at the first BSP-class claim:
  mallinfo (M5ZMALLINFO format) + `Z_Details_f()`
  tag table, printed BEFORE the carve — §2's
  scoping instrument, and the run-1 evidence base.
- Stats line prints `size=<current take>
  bound=18874368` (+ the `released` state added
  under §2).
- The slot's design-block comment carries an
  appended M5B18 paragraph (prior text preserved,
  per the file's convention).

Gate proof: carve receipts at BEGIN in three runs
(`init OK backing=8388608 (claim-sized take; census
bound 18874368)`), serve 8,153,500, LOAD STARTED;
the extent arithmetic closes in run 1's log
(remaining extent 15,699,968 ≥ take 8,388,608 >
the old bound take's shortfall). Twin proof:
ARENACHURN leg 7 (below).

## §2 — The boundary reset + return-at-release (DONE; scope partially convicted)

Activated on run 1's evidence, exactly as the
brief pre-registered (carve taken, load still died
on process-heap exhaustion). Scoped by run 1's
boundary census: the zone held only 23,176,031 B
of 83,702,816 in use and its creation tags are
permanent (FILESYS identical at the death) or the
renderer's session cache (MODEL_GLM — not the
UI's to free), so **no tag-free was implemented**;
the provably dead weight was container backing:

- `JKArena_ReleaseBacking(JKArena_t*)`: returns an
  arena's backing iff the arena's own accounting
  proves it empty (pBase present, livepayload==0,
  free list measured as exactly one block spanning
  the backing); resets the struct to pre-init
  (bTried cleared) so the next claim re-carves
  lazily.
- The boundary reset (one-shot, inside the census
  call, after the census prints): releases the
  workspace and PNG arenas, then prints a
  post-reset mallinfo. Run receipts: fordblks
  1,260,512 → 11,741,344 (run 2) / 11,741,336
  (run 3).
- `JKBSPSlot_Release` returns the slot's backing
  at release (`backing returned to the pool
  (8388608 bytes)`); the stats line gained the
  `released` state.
- Design-block comment carries the §2 paragraph.

Gate outcome (detail in the gate doc): machinery
fired exactly as designed in both §2 runs. The
**PNG half of the scope is convicted** — run 3's
re-carve failed (`png arena init FAILED`), PNG
rode libc, and the load died at a 2,097,152 B
TAG_TEMP_PNG claim. The workspace release is
benign (re-carved and drained clean in run 3).
The slot return is unindicted. The totals question
§2 was spent on remains unanswered (run 2 wedged
on the held GX-park class at the death's
doorstep). The corrected scope — workspace-only
reset — is priced as the next rung's first spend
in the gate doc's decision space; per the brief
it is NOT silently applied to this rung.

## §3 — Carried, untouched

ETC1 PACK-PIXIDX fix, FSSLOT structural bracket,
F3/F4 input fixes, all containers (hunk region,
BIGSLOT, FSSLOT, MAPGLA, IMAGESLOT, music arena) —
no code changes; gate receipts re-verified in
every run (music ladder 23,946,240 → 11,363,328
linear-free identical; both structural bypasses at
FS_Startup; W31HEAD `build=JKA3DS-M5B18 core=2`).

## §4 — Relabel, builds, host gates

- Relabel M5B17→M5B18: 121 string literals across
  the 11 standard files (`phase2/scratch/
  m5b18-relabel.py`); zero M5B17 literals remain
  (comments keep historical tags by design). New
  code was written with M5B18 literals directly.
- Build script `phase2/build-m5-18.sh` (TAG=M5B18,
  VER=23552, variants S/C/PV/G/W/F/U). Ship builds:
  §1 build SHA1 `1f419652a8d2b0344d1c4cbc860e9ff36322c0af`;
  §1+§2 build SHA1 `0e1a9f58bf735e5fd02a2652ff105467568db913`
  (both 2,566,592 B class; same output filename).
  **TMD parse-back verified** (both): title
  0x0004000004a4c200, version_raw 23552 = **23.0.0**.
  Only pre-existing warnings; nothing from the new
  code.
- ARENACHURN twins (`jka3ds-M5B18G.cia`):
  **RESULT PASS (fails=0 skips=0), legs 0–7** on
  both builds. Leg 7 (§2 build) asserts the
  return-at-release ladder: take 8,388,608 →
  release → backing 0 → fresh take 18,087,936 →
  busy fallback while held → release → backing 0 →
  own-size take 1,835,008 → release → backing 0;
  the leg re-wakes both arenas after the boundary
  reset fires inside it, so leg 3's audit measures
  them whole. Both twins booted on to MENU REACHED
  with the standard receipts.

## §5 — TEXTURE-SPEC correction (DONE)

`~/workspace/jak-3ds-port/phase1/textures/
TEXTURE-SPEC-CORRECTION.md` — states hand == layer
≠ tex3ds (hand-encode of sabermenu_box: hand==layer
2,693/4,096 blocks, hand==tex3ds 0), supersedes the
spec's ETC1 colour-block paragraph with the
convicted convention (colour block = little-endian
u64 word; selector index = ((1−p1)<<1) | (p1^p2)
at 180°-rotated within-block scan positions, scan
position (3−x)*4 + (3−y), p1 = 1 − (v>>1) in bytes
4/5, p2 = p1 ^ (v&1) in bytes 6/7; negative deltas
two's complement), notes tiling and the ETC1A4
alpha plane are NOT indicted and stand, and flags
`fr3_to_tex.cpp` for the same audit. Jak code was
not edited (the note is documentation, filed where
the spec lives; it rides the Jak push set, not
this rung's).

## Push staging

`~/workspace/repo-push/jk-m5-rung18.paths` — staged,
**NOT pushed** (push only on Nate's word, copying
from the live tree).
