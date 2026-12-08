# STAR WARS JEDI KNIGHT — M5B19 Implementation Record

**Brief:** `phase2/m5b19-brief.md` (conclusions
spent, HELD register, §1–§2, stop rule).
**Gate:** `phase2/m5b19-azahar-visual-gate.md` —
**FAIL at stage 4; M5B19 HELD, not delivered.**
The gate doc's closing section carries the
structural case, per the brief's stop rule.

## §1 — The corrected scope (DONE; fired exactly as designed)

One scope line in `JKBSPSlot_BoundaryCensus`
(`phase2/m4/code/qcommon/z_memman_pc.cpp`): the
boundary reset's release set is now
`{ &jkArenaWorkspace }`. `&jkArenaPng` is removed;
the PNG arena is never passed to
`JKArena_ReleaseBacking` and keeps its backing
for the whole load. Everything else in the
machinery is byte-identical to M5B18: the census,
the reset's one-shot placement after the census
prints, the release precondition (backing present,
livepayload==0, free list measured as exactly one
block spanning the backing), the post-reset
mallinfo, and `JKBSPSlot_Release`'s
return-at-release. The design block gained the
appended M5B19 paragraph (prior text preserved,
per the file's convention); the reset's own
comment block and the ARENACHURN leg-7 comments
record the corrected scope.

Gate receipts (ship run): `BOUNDARY RESET
workspace arena backing released (5242880 bytes,
livepayload=0, one free block)` — the ONLY
release line; post-reset mallinfo fordblks
1,358,816 → 6,601,704 (the workspace backing
only; M5B18's two-arena runs read 11,741,344).
`png arena init FAILED` count in the full run:
**0** — PNG never re-carved, because it was
never released. Carve taken at BEGIN
(backing=8,388,608, serve 8,153,500, LOAD
STARTED); slot backing returned at CM's release
(line 2287). The corrected scope's expected yield
(+13,631,488 B in two large blocks) was delivered
to the pool — and absorbed by the load's own
growth (the arena grew 85,061,632 → 100,630,528,
its ceiling, across the load leg). The load still
died at the 65,581 B TAG_FILESYS request. The
totals question M5B18 left unanswered is answered
by this run, negatively; see the gate doc.

## §2 — Carried, untouched

M5B18 §1 (claim-sized take + boundary census),
the ETC1 PACK-PIXIDX fix, the FSSLOT structural
bracket, the F3/F4 input fixes, music Option A,
all containers at M5B18 sizes and timings — no
code changes. Gate receipts re-verified in the
ship run: music ladder identical (linear free
before=23,946,240 after=11,363,328), both
structural bypasses at FS_Startup, W31HEAD
`build=JKA3DS-M5B19 core=2`, zero BSPSLOT lines
before BEGIN.

## §3 — Relabel, builds, host gates

- Relabel M5B18→M5B19: 137 string literals across
  the 11 standard files
  (`phase2/scratch/m5b19-relabel.py`); zero
  M5B18 literals remain (the 19 surviving hits in
  z_memman_pc.cpp are comments, historical by
  design). New code was written with M5B19
  literals directly.
- Build script `phase2/build-m5-19.sh` (TAG=M5B19,
  VER=24576, variants S/C/PV/G/W/F/U). Ship build:
  `builds/jka3ds-M5B19.cia`, 2,567,104 B, SHA1
  `693884caa5c4d9a27d2415b2b9c643c14db96f75`.
  **TMD parse-back verified**: title
  0x0004000004a4c200, version_raw 24576 =
  **24.0.0** (parser validated against M5B18's
  known 23552 first). Only pre-existing warnings;
  nothing from the changed code.
- ARENACHURN twin (`jka3ds-M5B19G.cia`):
  **RESULT PASS (fails=0 skips=0), legs 0–7.**
  Leg 7: `take1=8388608 take2=18087936
  take3=1835008 busyadded=1` — the claim ladder
  unchanged; inside the leg, the boundary reset
  fired on its first claim and released the
  workspace backing ONLY (post-reset fordblks
  6,297,632 in the twin's younger heap), and
  leg 3's final audit measures both arenas whole
  (workspace re-carved by the leg's wake, PNG
  never released). Twin booted on to MENU REACHED
  with the standard receipts (W31HEAD JK/19 on
  core 2, MUSIC ladder identical, both structural
  bypasses).

## Push staging

`~/workspace/repo-push/jk-m5-rung19.paths` —
staged, **NOT pushed** (push only on Nate's word,
copying from the live tree).
