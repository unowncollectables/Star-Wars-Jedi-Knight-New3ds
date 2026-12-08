# STAR WARS JEDI KNIGHT — M5B17 brief (22.0.0)

**Status:** build rung. Tag `JK/17`, title `0x0004000004A4C200`,
build number rides the CIA **major** field: **22.0.0**, TMD
parse-back verified from the artifact before delivery, as every
M5 build. Push paths staged, **not pushed**.

**Why this rung exists:** M5B16's Azahar visual gate
(`m5b16-azahar-visual-gate.md`) PROVED its own fix (the FSSLOT
structural bracket: 20/20 transients served, zero busy fallbacks,
the slot free at the death) and then died at the wall behind the
wall — the process heap 98.7% consumed at the creation death,
every container healthy. The gate named this rung's headline
exactly: **BSPSLOT serves=0 at the death** — an 18,874,368 B
carve taken at init whose first possible serve is the map load,
strictly after creation. And the same gate's arm-B flight
DISCRIMINATED F1 at last: ETC1 conversion of the menu-backdrop
texture class is convicted. This rung spends both findings:
defer the BSPSLOT carve to first use, and land the ETC1 codec
fix behind the known-answer plan's host gate. **M5B16's FSSLOT
routing fix, the F3/F4 input fixes, and the music arena at
Option A are carried unchanged** — proven work this rung does
not touch.

---

## 0. CONCLUSIONS SPENT — M5B17

1. **THE WALL BEHIND THE WALL, CONVICTED — the creation death
   is a process-heap total, and the BSPSLOT is its largest
   dead carve.** M5B16 gate, death certificate verbatim:

   - `M5ZMALLINFO arena=100544512 uordblks=99239816
     fordblks=1304696 ordblks=2602` — the process heap is
     98.7% consumed; the fatal `Z_Malloc(): Failed to alloc
     225963 bytes (TAG_FILESYS)` found no contiguous room.
   - `FSSLOT size=5242880 state=free held=0 serves=20
     busyfallbacks=0` — the M5B16 fix did its entire job;
     zero FS-arena misses; nothing rode libc that a container
     owns. The routing question is closed.
   - `BSPSLOT size=18874368 serves=0` at the death. The
     slot's only claimants are the CM cached disk image
     (TAG_BSP_DISKIMAGE, cm_load.cpp) and the renderer's
     hinted whole-BSP read (tr_bsp.cpp) — both are load-leg
     events, reached only via BEGIN after creation
     completes. Through the whole menu/creation leg the
     carve is provably dead weight.
   - The process heap is binary-declared (heaps main=96 MiB
     / linear=48 MiB) and emulator-faithful — this is a
     build failure, not an Azahar-unexercisable stage (the
     gate doc's argument; the RGBA8 inflation that
     disqualifies Azahar's *linear* readings does not touch
     the process heap). The hardware control agrees: M5B13
     completed creation on hardware against a smaller
     process footprint; M5B14 never reached creation
     anywhere; M5B15 ×3 and M5B16 ×1 die at the identical
     request with uordblks ≈99.2–99.4 MB.

   **THE FIX (this rung's headline spend): the BSPSLOT
   carve defers to first use.** Remove the eager
   `JKBSPSlot_Init()` from Com_InitZoneMemory; the carve
   fires inside `JKBSPSlot_Alloc` (which already calls the
   init lazily — the mechanism exists; only the eager call
   makes it early). Deferring frees 18,874,368 B of process
   heap across the menu/creation leg against a measured
   ≈1.3 MB shortfall — 14× cover. Receipts (§3.1) prove
   when the carve fires: no init line at zone init, a
   deferred-carve line at the first BSP-class claim, the
   serve lines after it. The eager-carve discipline is
   inverted for exactly one container, on exactly the
   evidence that inverts it: first use provably late, the
   carve provably fatal early. Every other container's
   first use is early or unproven-late (§0.2's audit) and
   keeps its timing.

2. **THE CARVE AUDIT — every other init-time carve,
   dispositioned.** The audit question is the
   serves=0-through-creation property on the *process*
   heap (the wall's budget). Evidence is the M5B16 gate's
   death snapshot + the line's own census record:

   | Carve | Bytes | Heap | Through creation (M5B16 evidence) | Disposition |
   |---|---|---|---|---|
   | BSPSLOT | 18,874,368 | process | serves=0; first serve is the load | **DEFER** (§0.1) |
   | Hunk region | 13,631,488 | process | live=2,924,926 at the death — holds tenants through the leg | KEEP eager — serves through creation; not the audited class |
   | BIGSLOT | 12,582,912 | process | serves=1, held=11,802,401 at the death — its tenant (the _humanoid.gla precache read) arrives inside the creation/model-precache stream | KEEP eager — serves within the creation leg itself |
   | FSSLOT | 5,242,880 | process | serves=20, free at the death | KEEP — the creation band's own container, M5B16-proven |
   | Workspace arena | 5,242,880 | process (lazy) | serves through the leg; leg peak payload 524,288 | KEEP at 5 MiB — see below |
   | PNG arena | 5,242,880 | process (lazy) | serves through the leg; leg peak payload 1,050,624 | KEEP at 5 MiB — see below |
   | MAPGLA | 11,534,336 | linear | serves at model precache | KEEP — linear heap, a different budget; the process wall does not reach it |
   | IMAGESLOT | 8,388,608 | linear | serves=19 at the death | KEEP — linear; serves through the leg |
   | MUSIC arena | 12,582,912 | linear | livepayload=0 through creation by design (first serve is the phase-7 music set) | KEEP Option A as priced — the deferral question was examined and rejected for this container in m5b16-brief §0.2 (contiguity at the load's tightest moment; eager-at-youngest discipline), and it is not a process-heap claimant |
   | FS arena | 0 | — | retired in M5B7 | — |
   | Texture staging pool | 1,048,576 | linear (lazy, first upload) | serves from the first upload | KEEP — already lazy by design |

   **Workspace/PNG — why "shrink to the creation-leg peak"
   is refused, with the numbers:** the death-snapshot peaks
   (524,288 / 1,050,624 B) are *leg-local* peaks of a run
   that died at creation; neither arena's binding peak
   lives in this leg. The workspace arena's proven all-time
   peak payload is 4,194,304 B (two full loads, rung-2
   record, restated at the arena defines in
   z_memman_pc.cpp), and the PNG arena's census worst case
   is a 4,194,304 B decode + its row-pointer array — both
   are *load-leg* events, in the very leg this build must
   survive (gate stages 4–5). 5 MiB is already the census
   price for that worst case (~0.8 MB spare, the M5B7
   pricing). Shrinking either arena toward its creation-leg
   peak would push the load leg's 4 MiB decode class back
   onto the libc route these arenas exist to cure — the
   M5B1 in-game death class — to buy headroom the headline
   fix already buys 14× over. If a future run's evidence
   convicts either arena's size, that run's impl names it;
   this rung spends nothing there.

3. **F1 DISCRIMINATED — ETC1 conversion of the backdrop
   texture class is CONVICTED.** M5B16 gate, arm B flown as
   a dedicated menu soak on the ship binary: the log names
   the arm before any texture verdict (`jkaGL M5B16 ETCAB
   arm=B`, 57 textures built fmt=RGBA8, 0 built fmt=ETC1);
   arm A's backdrop is full-spectrum confetti wall to wall,
   arm B's is the clean dark-blue tech-panel artwork. Per
   the pre-registered decision tree
   (`texture-fidelity-decision-tree.md`), that is the
   branch-(a) shape for this texture class: the fault is in
   the codec's *conventions*, not in any copy.

   **THE FIX (this rung's second spend), per
   `etc1-known-answer-plan.md` — host gate first, code
   second:** (i) run the plan's host pass now that the
   conviction it waited on is in — §3.1 fidelity check
   (the host tool must reproduce the M5B3 RMSE record on
   all five samples or nothing downstream means anything),
   corpus frozen with hashes (the creation-phase pane
   skins + the backdrop itself, `gfx/menus/
   main_background.tga`, as the convicted class's own
   defendant, beside C2–C4), the §4 known-answer vectors,
   both producers (layer `etc1_verify` vs tex3ds), the §5
   block diff + classification, and the §6 hand-encode leg
   against the Jak programme's TEXTURE-SPEC.md
   (spec-vs-implementation discrimination); (ii) the
   report must name **exactly one** convention (one class,
   one sub-class) or ENUM — a MIXED report starts no fix;
   the ambiguity is resolved with more vectors, still host
   work; (iii) correct that one convention in
   `gl-layer/src/etc1_codec.c` only (or the enum mapping
   in `texBuild`, if ENUM) — not the alpha policy, not the
   RMSE 10.0 escape, not the deferred build, not the
   reassert; (iv) `run_kat.sh` re-run as the fix gate:
   KAT vectors byte-exact, corpus convention classes zero
   (CHOICE excluded per the plan), and decision-tree
   §1.2 (iii) — the gate run's `fmt=` census and `etcrmse=`
   values invariant against the M5B13 arm-A census (a
   convention fix does not move the encoder's search; if
   `etcrmse=` moves, the change touched more than the
   convention and the build is rejected on its own log).
   The frame receipt is the ship gate's stage 1: the
   backdrop clean in arm A (shipped policy, no marker),
   same menu, against M5B16's `stage1-menu.png`.

4. **CARRIED, UNCHANGED, re-proven in this gate:** the
   M5B16 FSSLOT structural bracket (files.cpp bracket +
   z_memman route guard + `structbypass=` stats), the
   M5B15 F3/F4 input fixes (staged anchored tap, pill
   arbitration), the music arena at Option A (12 MiB,
   linear, eager; m5b16-brief §0.2 stands as its pricing),
   and all twelve M5B14 spends + M5B15/M5B16 instruments
   (the eight in-game instruments, D2/D3, class-81
   brackets, witness fixes, exit funnel, save F2/F3, input
   G4–G13, bottom UI). The only code changes in this rung
   are §3.1 (BSPSLOT deferral + its receipts), §3.3 (the
   one-convention codec fix), the churn/boot receipt
   updates those two force, and the per-rung relabel
   (M5B16→M5B17 log literals, JK/16→JK/17 witness tag by
   derivation).

5. **F2 — decided, not re-litigated.** The bottom screen's
   pure white in Azahar is an emulator presentation
   artifact, proven in the M5B15 gate (draws/transfers live
   by counter; the every-frame twin still white). The
   hardware card's H1–H3 photos on the next delivered build
   remain its first real reading.

6. **GATE PRIORITY (Nate, Dec 8, 2026): Jak first, then
   Sam, then JK — one Azahar at a time.** This rung's
   visual gate waits for a clear window (Sam's B39 gate
   was resident when this brief was written) rather than
   contending. Host gates (KAT, churn, boot receipts in
   the twin) are not Azahar-visual time and proceed in
   order; the ship-binary visual gate flies when the box
   is free, and the gate doc records the window it used.

---

## 1. Where M5B16 left the road

Stages 1–2 PASS on frames (menu legible; difficulty reached
by the touch route, re-exercising F3/F4 end-to-end). Stage 3
driven through NEXT, the creation stream served deeper than
any prior build (full charmenu set from FSSLOT, face.png
read), then the process-heap death (§0.1). Stages 4–5
unexercised. **MAP REACHED: absent — the count stands at
the tenth asking on this rung's card.** The road from here
is unchanged (`load-road-m5b14.md`): W1 the sub-band —
closed at the root in M5B16 (the seizure) and now at the
total (the carve that outlived its leg); W2 the unsurveyed
rest of phase 5; W3 phase 6 (priced, covered, never yet
run); W4 the music set at the phase-7 boundary (funded,
Option A); W5 first in-game measurement; W6 transitions.

## 2. HELD — named, with reasons (not in M5B17)

- **Hunk region growth (18 / 21–22 MiB)** — a later-map
  wall (taspir2/t2_rancor), process funding refused by the
  death band today; trigger unchanged (the first run whose
  HUNKCENSUS bill approaches the region). The BSPSLOT
  deferral does not fund it: the deferred bytes are spent
  by the load leg's own BSP serves the moment they exist.
- **MAPGLA growth (14 MiB comfort step)** — resolved
  NO-GROWTH by the campaign census (worst reachable pair
  11,198,460 B fits the shipped 11,534,336 B backing);
  trigger unchanged (a transition receipts the busy
  fallback on hardware).
- **Music Option B (11 MiB)** — the pre-priced trigger
  fallback of m5b16-brief §0.2, not a spend. **Option C
  (IMAGESLOT 8→5 MiB)** — only with Nate's word.
- **The dedicated sub-band arena (6 MiB linear, census
  Option B)** — deferred by the M5B14 triage, triggers
  unchanged (a completed load's `LINEAR free=` re-pricing;
  a busy-fallback or pin death convicting the slot shape;
  Nate ruling Option C). M5B16's fix strengthened the
  deferral: the slot shape's one convicted failure was
  the seizure, closed at the root.
- **Stereo TOGGLE + HYBRID aspect** — Nate's decisions
  (dashboard #40); both build-ready paper, execute the
  day he answers. Nothing in this rung touches the
  present path.
- **ETC1 scope beyond the named convention** — if the KAT
  report names a convention whose correction heals the
  level-0 stream but a residue remains (e.g. a mip-chain
  layout question the level-0 corpus cannot see), the
  residue is named here as held with its reason, and the
  stage-1 frame read decides whether it is live. The fix
  does not grow past the report.
- **Everything else in `m5b14-brief.md` §6** — unchanged
  (texture D4/D5 and the perf optimisations sequenced
  behind measurements; the desktop-save fixture load
  riding the first MAP REACHED card; the registry classes
  audit-owed with no current-line instance; the full
  clean-exit teardown deprioritised by Nate).

## 3. Build items

### 3.1 The BSPSLOT lazy carve (z_memman_pc.cpp)
- Remove the eager `JKBSPSlot_Init()` call from
  Com_InitZoneMemory; the init block comment is rewritten
  to record the deferral and its evidence (the eager set
  is now: hunk region, BIGSLOT, FSSLOT; the linear group
  unchanged). `JKBSPSlot_Alloc` already calls
  `JKBSPSlot_Init()` on entry — that call becomes the
  carve point, unchanged in shape.
- Receipts: (i) the existing init line
  (`M5B17 BSPSLOT init OK backing=18874368`) now prints at
  first serve, wherever that is — its *position in the
  log* is the proof; (ii) one new line at the carve,
  printed by JKBSPSlot_Init on its first successful
  backing take: `M5B17 BSPSLOT deferred carve taken at
  first BSP-class claim (claimant follows)` — so a reader
  never has to infer the deferral from an absence;
  (iii) the stats forms are unchanged (not-initialised
  until the carve, then the state form) — a menu-phase
  zone dump reading `BSPSLOT … not-initialised` is the
  deferral's negative receipt.
- Failure shape, kept loud: if the 18 MiB malloc fails at
  first use, the existing `init FAILED` line prints and
  BSP-class reads fall back to the arena/libc routes
  exactly as a failed eager init fell back — the gate's
  stage 4 reads that outcome as this rung's failure, not
  as an emulator event (the process heap is
  emulator-faithful, §0.1).
- The churn gate (twin only) gains no leg: its legs 0–6
  never claimed the slot. The twin's boot receipts change
  only in the init line's absence at zone init, recorded
  in the impl.

### 3.2 The carve audit
No code. The audit is §0.2's table, restated in the impl
with the death-snapshot lines it rests on. Any carve the
audit missed (an init-time process-heap take outside
z_memman_pc.cpp's container set) is named in the impl if
found, or the impl states the grep that found none.

### 3.3 The ETC1 fix (gl-layer/src/etc1_codec.c)
Executed per §0.3: KAT host pass under
`phase2/scratch/m5etc1/kat/` (tooling + frozen corpus +
DIFF-REPORT.md), the one named convention corrected, the
KAT re-run as gate. If the report names ENUM, the fix is
the enum mapping at texBuild's format assignment in
gl_texture.c instead — equally singular, and the impl
says which. If the report is MIXED, this item lands
nothing and the impl files the ambiguity + the added
vectors that resolve it (still a valid rung outcome for
this item; the build then ships §3.1 alone and the
backdrop item reverts to the card as an open F1, exactly
as the M5B16 brief handled an undiscriminated F1).

### 3.4 Relabel
Quote-aware M5B16→M5B17 pass over string literals in the
m4 tree + gl-layer (the standing convention: string
literals only, historical comment citations preserved —
§3.1/§3.3's new code is written with M5B17 literals
directly, and the BSPSLOT block comment's history is
updated to cite the deferral as M5B17's change, prior
rungs' text preserved as record). The tree ships with
zero M5B16 string literals; BUILD_TAG=M5B17 drives the
log filename, header, bottom-screen tag, and the JK/17
witness tag by derivation.

## 4. Gates (the build does not ship without these)

- **KAT gate (host):** §3.1-of-the-plan fidelity check
  PASS on all five M5B3 samples; post-fix `run_kat.sh`:
  every BYTE-EXACT vector byte-exact against tex3ds,
  corpus convention classes zero (CHOICE counted
  separately, excluded), the §6 three-way read filed.
  (Pre-fix, the same run is the conviction instrument —
  its report is filed either way.)
- **Churn gate:** ARENACHURN legs 0–6 PASS as before
  (leg 6 is the M5B16 seizure pattern). RESULT PASS or
  the build fails. The deferred BSPSLOT changes no leg;
  the twin's census receipts must still show the FSSLOT
  structural bypass firing in vivo at FS_Startup.
- **Boot/menu (ship binary, isolated dir):** W31HEAD
  JK/17, JKBTM init receipt, `MUSIC arena init OK
  backing=12582912 (linear heap, free before=… after=…)`,
  the descending linear ladder (MAPGLA → IMAGESLOT →
  MUSIC), MENU REACHED, zero `Failed to alloc`, the two
  FSSLOT structural bypass lines at FS_Startup, the first
  transient band serve in FSSLOT — and the deferral's
  negative receipt: **no `BSPSLOT init` line anywhere
  before BEGIN**, with any menu-phase zone dump reading
  the slot `not-initialised`.
- **Census invariance (decision-tree §1.2 (iii)):** the
  gate run's `fmt=` census and per-texture `etcrmse=`
  values compared against the M5B13 Azahar arm-A census
  (scratch/azahar-m5b13 log): same texture set by dims,
  etcrmse invariant per texture. A moved value rejects
  the codec change on its own log.
- **THE ship gate — the Azahar visual gate, in full on
  the ship binary** (`m5b17-azahar-visual-gate.md`), in a
  clear window per §0.6: stage 1 boot → menu legible
  **with the backdrop clean** (the ETC1 fix's frame
  receipt, arm A shipped policy); stage 2 NEW →
  difficulty; stage 3 creation driven THROUGH NEXT **and
  through the creation load** (the creation menu
  presents; frames inspected); stage 4 the yavin1 load
  leg — carrying the deferred-carve receipt (the carve
  line + first BSPSLOT serve inside the load, none
  before it); stage 5 in-game frames. Plus the clicktest
  re-proof of F3/F4 on this binary if the window allows
  (the M5B16 gate deferred it under the priority order;
  the manual touch drive is the same code path with the
  same receipts and is the minimum). Delivery only if
  the gate clears through stage 5 or names an
  Azahar-unexercisable stage with its exact reason and
  its proof (the emulator-divergence doctrine: a stage
  the emulator cannot exercise is named, never waved —
  and a death the evidence convicts as the emulator's
  own, e.g. linear exhaustion under the RGBA8 fallback
  with the process heap demonstrably healthy, the band
  fully served, and the carve receipts clean, is filed
  as exactly that, with the M5B13 hardware control
  cited).

## 5. The card — receipts in order

One run, Academy, real-user path (boot → menu → creation
→ BEGIN → load), intro played. The M5B16 card's receipts
stand (§5 of `m5b16-brief.md`), with these amended by
this rung:

1. **W1″ — the carve, deferred and then taken:** no
   `BSPSLOT init` line before BEGIN; inside the load,
   the deferred-carve line followed by the CM disk image
   and renderer BSP serve lines; the exit stats read the
   slot's serves with zero busy fallbacks.
2. **The backdrop, healed:** the default boot's menu
   photo — backdrop clean dark-blue tech-panel art, no
   confetti (against the M5B16 gate's arm-A frame of the
   same menu). No marker file; `ETCAB arm=A` line in the
   log.
3. Receipts 1–10 of the M5B16 card otherwise unchanged
   (the band served, creation completes, MAPGLA/BSPSLOT
   serves, phase-6 entry, HUNKCENSUS, **MAP REACHED —
   tenth asking**, the music set's serves, all eight
   in-game instruments, the exit receipts, the H1–H3
   bottom-UI photos — F2's first real reading).

---

*Sources: `m5b16-azahar-visual-gate.md` (the wall, the
death certificate, the F1 discrimination),
`m5-16-impl.md` (the routing fix, the audit's raw
numbers), `m5b15-azahar-visual-gate.md` (F1–F6, the F2
proof), `m5b14-brief.md` §§0/2/5/6, `etc1-known-answer-
plan.md` (the KAT pass, §§1–9), `texture-fidelity-
decision-tree.md` §1 (branch (a): the diff, the fix
discipline, the §1.2 gates), `music-arena-funding.md`,
`subband-filesys-census.md`, `campaign-container-table.md`,
`process-heap-anatomy.md`, `load-road-m5b14.md`,
`~/workspace/jak-3ds-port/phase1/textures/TEXTURE-SPEC.md`
(the conventions' source document, §6's hand-encode
basis), `~/workspace/programme-support/container-
patterns.md`, `~/workspace/programme-support/
emulator-divergence.md`.*
