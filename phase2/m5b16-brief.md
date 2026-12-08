# STAR WARS JEDI KNIGHT — M5B16 brief (21.0.0)

**Status:** build rung. Tag `JK/16`, title `0x0004000004A4C200`,
build number rides the CIA **major** field: **21.0.0**, TMD
parse-back verified from the artifact before delivery, as every
M5 build. Push paths staged, **not pushed**.

**Why this rung exists:** M5B15's Azahar visual gate
(`m5b15-azahar-visual-gate.md`) PROVED the F3/F4 input fixes
(touch drives NEW → difficulty → NEXT → the creation asset
stream — the chain no earlier rung produced once) and decided
F2 emulator-only with proof. The gate then stopped at a memory
wall in the creation load, deterministic ×3, and the gate doc
routed the next step explicitly: a layout/container lane. This
is that lane. **M5B15's F3/F4 fixes are carried unchanged** —
they are convicted, fixed, and proven; nothing in this rung
touches the seam or the bottom module's arbitration.

---

## 0. CONCLUSIONS SPENT — M5B16

1. **THE WALL, CONVICTED — the FSSLOT was seized at
   FS_Startup by a resident structural allocation, and never
   served a single transient in the M5B15 run.** The gate
   log's own lines (arm A, `evidence-runA2-055627/
   a2-dead-run-m5b15.log`; the manual run B2 has the same
   shape):

   - Line 51, during `----- FS_Startup -----`, immediately
     after FSSLOT init (line 40): the run's ONLY FSSLOT serve
     — `size=780099 name=?`.
   - Line 1189, the shutdown census: `FSSLOT size=5242880
     state=held held=780099 serves=1 busyfallbacks=21
     oversizefallbacks=0 pinfallbacks=6 peakpayload=780099`.
     The slot was held, by that one allocation, for the whole
     session.
   - The 780,099 B allocation is `FS_LoadZipFile`'s
     `buildBuffer` (files.cpp:1945): `(number_entry ×
     sizeof(fileInPack_t)) + Σ(name lengths)` for a big pk3 —
     the pack's **permanent file directory** (`pack->buildBuffer
     = buildBuffer`, files.cpp:2009; freed only by `FS_FreePak`
     at FS shutdown, which a session never reaches). It is a
     lifetime resident allocated with `TAG_FILESYS`, not a
     whole-file read: no read name is in flight (`name=?`),
     which is why both name-based guards are blind to it.
     The second structural alloc (420,897 B — the other big
     pk3's buildBuffer) took the busy fallback at line 52 and
     rode libc, served, as it had in every earlier build.
   - **Why M5B14 created the seizure:** before M5B14 the
     claim floor was 1 MiB; 780,099 B is below it, so the
     directory build never entered the route and the slot
     served the ≥1 MiB transients (M5B13: FSSLOT served,
     zero busy fallbacks on hardware). M5B14 lowered the
     floor to 256 KiB to catch the 524,3xx spike class —
     and the same change admitted the resident. The spike
     fix and the seizure are one edit.
   - **Why the routing cannot see it:** the claim predicate
     is (tag == TAG_FILESYS) ∧ (size in band) ∧ ¬(two
     name-defined exceptions: per-map GLA by name, pin-class
     by extension). It has no lifetime axis. A resident and
     a transient are indistinguishable to it — the M5B5
     disease (a pin seizing the transient container) in a
     third costume: first the .glm morph (name-refused,
     M5B11), then the per-map GLA (name-claimed elsewhere,
     M5B12), now a structural resident no name describes.

   **The creation leg's FILESYS appetite, censused from the
   gate log** (whole run, arm A — the menu/frontend stream
   and the creation stream are one continuous asset flow;
   creation-proper was cut short by the death, see below):

   | Band | FSSLOT serves | Busy fallbacks | Pin-class refusals | FS-arena misses |
   |---|---|---|---|---|
   | [256 KiB, 512 KiB) | 0 | 5 / 1,575,057 B | 0 | 5 |
   | [512 KiB, 1 MiB) | 1 / 780,099 B (the resident) | 7 / 3,696,898 B | 0 | 7 |
   | [1 MiB, 10 MiB) | 0 | 9 / 12,583,317 B | 6 / 8,031,646 B | 15 |
   | **Total** | **1** | **21 / 17,855,272 B** | **6 / 8,031,646 B** | **27 / 25,886,918 B** |

   Genuine transient reads served by their container:
   **0 of 21**. The 524,3xx spike class (ocr_a, ergoec,
   anewhope, menu_boxes_left/right, charmenu_bottom) is 6 of
   the 7 sub-1 MiB busy fallbacks — the exact class the floor
   was lowered to serve, bouncing off the seized slot. The
   creation stream proper (post-NEXT) contributed one
   measured band read (`jedi_tf/face.png`, 367,619 B, busy)
   before the wall; the fuller creation appetite is
   unmeasurable from a run the wall truncated — the M5B16
   gate measures it for the first time, with the band served.
   The fatal request itself (225,963 B, TAG_FILESYS) is
   **below the band floor** — a by-design libc ride. It died
   of the heap state the fallback traffic helped create:
   at death, mallinfo reads arena=100,605,952,
   uordblks=99,376,208, fordblks=1,229,744 in 2,596 blocks —
   no 226 KB hole in the main heap — while LINEAR free=2,176
   (Azahar's RGBA8-inflated texture span; see item 2 for why
   that number prices nothing). Honest limit, recorded: how
   much of the main heap's state is the 43.7 MB of fallback
   churn vs Azahar's texture CPU copies is not separable
   from the emulator seat. What is proven is the seizure,
   the 0-of-21 service, and the comparative control —
   M5B13 on hardware, slot serving, completed this same
   creation leg and died later, elsewhere (item 2).

   **THE FIX (this rung's headline spend): structural
   allocations never enter the band route.** files.cpp's
   `FS_LoadZipFile` brackets its directory-build allocations
   with a new zone-layer hook pair, `JK_FS_StructuralBegin/
   End` (a depth counter in z_memman_pc.cpp, the
   read-name hooks' idiom), and Z_Malloc's FILESYS band
   route (FSSLOT claim + FS-arena attempt + BIGSLOT claim)
   is skipped while the depth is non-zero — those
   allocations take the plain libc route they took in every
   build through M5B13, when they sat below the floor. One
   log line per suppressed in-band allocation
   (`FSSLOT structural bypass size=%d (pk3 directory build —
   resident, not a read; libc route by design)`), counted
   in the FSSLOT stats line (`structbypass=`), so the
   accounting stays attributable and a regression names
   itself. The bracket covers exactly the three Z_Mallocs
   of FS_LoadZipFile (buildBuffer, fs_headerLongs, pack) —
   the complete structural class: a tree-wide grep confines
   TAG_FILESYS to files.cpp + z_memman_pc.cpp, and
   files.cpp's other TAG_FILESYS sites are FS_ReadFile
   itself (the transient), FS_ListFiles temporaries
   (transient, freed, and sub-band in practice), and the
   small searchpath structs (below the floor). **Alternatives
   examined and rejected:** (i) *multi-holder FSSLOT* (free-
   list conversion of the 5 MiB backing) — re-opens the
   M5B5 pin-sediment disease in the band's own container,
   and at 5 MiB cannot serve the 4,194,349 B menu-background
   transient alongside 1,200,996 B of residents anyway: it
   does not fix the observed run without the suppression
   too, so the suppression is the root fix and the slot
   keeps its proven single-holder shape (M5B13: zero busy
   fallbacks with the slot serving); (ii) *revive the FS
   arena for structural allocs* — a second container, a
   linear funding fight (item 2), to hold 1.2 MB of known
   residents that libc already serves without a recorded
   failure; dominated. Residual exposure, named as the
   shipped design names its own: a future in-band structural
   resident allocated outside the bracket would seize the
   slot the same way — the stats line's `state=held` at
   exit remains its signature, and the churn gate's new
   leg 6 (§3) makes the bracket itself a gated property.

2. **THE MUSIC ARENA, RE-PRICED against the measured
   creation appetite — Option A STANDS (12 MiB, linear,
   eager); no code moves.** The M5B14 funding rested on the
   load road's numbers before creation was ever reached
   against the M5B14 layout. Creation now has numbers, and
   they are hardware numbers:

   - M5B13 (no music carve; post-carve linear free
     25,519,104 B) **completed creation on hardware** and
     carried the yavin1 load to phase 5's tail, spending
     12,775,936 B of linear beyond the carves in total
     (death-dump free 12,743,168 B). Creation's linear
     appetite is therefore bounded above by 12,775,936 B —
     creation plus most of a level load, together.
   - With the 12 MiB music carve, post-carve free is
     12,936,192 B ≥ 12,775,936 B: **the measured appetite
     fits inside what Option A leaves**, residual margin
     160,256 B — the funding paper's arithmetic, now with
     the creation leg inside the measurement instead of
     ahead of it.
   - M5B15's Azahar counter-reading (the creation stream
     consumed all 11,363,328 B of post-carve free before
     dying mid-creation) is **not a pricing input**: the
     gate log records ~2,150 `C3D_TexInitMipmap ETC …
     failed — falling back to RGBA8` lines — Azahar's GL
     layer builds effectively every texture uncompressed,
     up to 8× the per-texture linear cost. The emulator's
     linear model was already refuted by hardware once
     (24,612,480 B claimed for yavin1 vs 12,775,936 B
     measured, for a *longer* leg). Azahar linear readings
     bound nothing; they are recorded in the gate doc as
     emulator readings, never as prices.
   - **Alternatives examined:** *defer the carve until
     after creation* (fund at first music request) —
     **rejected**: the request can fire at the load's
     tightest moment (M5B13's miss fired during the load
     unwind), and a 12 MiB contiguous linearAlloc after
     the load has spent the free span is the M5B4 disease
     (carve at the heap's youngest is the standing
     discipline of every container in this line — BSP,
     hunk, BIGSLOT, FSSLOT, MAPGLA, IMAGESLOT all eager).
     *Shrink to 11 MiB (Option B)* — **not taken; kept as
     the pre-priced trigger**: if any hardware run's
     post-load `LINEAR free=` trajectory breaks the
     160,256 B margin assumption, the next rung drops the
     arena to 11 MiB on this paragraph's authority, no new
     paper. *Option C (IMAGESLOT 8→5)* — Nate's word only;
     not taken. *Process-side funding* — refused by the
     measured death band (60,817,408 B floor; the shipped
     layout already sits at it).
   - **The trade, stated explicitly:** music's proven
     fatal need (the 1,973,547 B request died on the libc
     heap in two consecutive runs) keeps **first claim**
     on the linear slack over completed-load comfort,
     because creation's linear appetite is now *measured*
     and fits — and because what creation actually died of
     in both M5B13 (524,333 B FILESYS, process heap) and
     M5B15 (225,963 B FILESYS, process heap) was the
     **process heap**, whose creation-leg disease is item
     1's fix, not a linear number. The blocking budget
     line for everything else that wants linear is the
     160,256 B residual: MAPGLA growth and the dedicated
     sub-band arena stay deferred behind it (§2).

3. **F1 — the backdrop discriminator RE-FLIES on a build
   that survives the menu.** In M5B15 the etc= arm-B boot
   died at the same wall (the 367,619 B face.png read,
   creation stream) and the gate filed F1 inconclusive.
   The discriminator itself needs only the menu: arm B
   (`sdmc:/jka/etc-ab-armb`; mipmapped RGBA8 textures build
   uncompressed, gl_texture.c's `jkaEtcABArmB`) vs arm A,
   backdrop frames compared at a menu soak. M5B16's gate
   flies arm B as a dedicated menu-soak boot on the ship
   binary (the wall's fix means the boot also survives
   whatever comes after, but the F1 read is taken at the
   menu, where it lives). Read, per the decision tree:
   backdrop clean in B + confetti in A → the ETC1
   conversion of this texture class is convicted and the
   known-answer plan's same-day sequence arms (the codec
   fix itself is NOT in this rung — §2); confetti in both
   → the codec is acquitted for the backdrop and the hunt
   moves to state/data (D3's seat). Either read is filed
   in the gate doc with both arms' frames. [texture-
   fidelity-decision-tree; etc1-known-answer-plan;
   m5b15-azahar-visual-gate F1]

4. **F3/F4 — CARRIED, UNCHANGED, re-proven in this gate.**
   The staged anchored tap and the pill arbitration ship
   byte-identical; the gate's clicktest run re-flies the
   end-to-end touch proof on the M5B16 binary (NEW →
   difficulty → NEXT → creation stream) so the carried fix
   is re-receipted on the build that ships, per the
   no-retest rule's other side: a fix is only proven on
   the binary that carries it. [m5-15-impl §§1–2]

5. **Carried M5B14/M5B15, unchanged:** all twelve M5B14
   spends and the M5B15 rung's instruments (the eight
   in-game instruments, D2/D3, class-81 brackets, witness
   fixes, exit funnel, save F2/F3, input G4–G13, bottom
   UI). The only code changes in this rung are §0.1's
   bracket + route guard, the FSSLOT stats field, the
   churn gate's leg 6 (gate twin only), and the per-rung
   string relabel (M5B15→M5B16 log literals, JK/15→JK/16
   witness tag by derivation).

---

## 1. Where M5B15 left the road

Stages 1–2 PASS on frames; F4/F3 proven on the ship binary;
F2 decided emulator-only (bottom draws/transfers live by
counter, the every-frame twin still white — Azahar's
presentation of the bottom target; the hardware card's
H1–H3 photos remain the first real reading). Stage 3 driven
through NEXT, then the wall (§0.1). Stages 4–5 unexercised.
**MAP REACHED: absent — ninth asking** (the M5B14 card's
count carries). The road from here is unchanged
(`load-road-m5b14.md`): W1 the sub-band — now convicted one
level deeper than the M5B14 brief knew (not the band's
shape but its seizure) and fixed at that level; W2 the
unsurveyed rest of phase 5; W3 phase 6 (priced, covered,
never yet run); W4 the music set at the phase-7 boundary
(funded, item 2); W5 first in-game measurement; W6
transitions.

## 2. HELD — named, with reasons (not in M5B16)

- **F1's codec fix** — routed by this gate's arm-B read
  (§0.3); a codec change is a rung of its own behind the
  known-answer gate, never a passenger. If arm B still
  cannot discriminate on M5B16 (e.g. the boot dies before
  a menu soak for a new reason), F1 stays HELD with that
  reason named in the gate doc.
- **The dedicated sub-band arena (6 MiB linear, census
  Option B)** — deferred by the M5B14 triage, triggers
  unchanged (a completed load's `LINEAR free=` re-pricing;
  a busy-fallback or pin death convicting the slot shape;
  Nate ruling Option C). Item 1's fix strengthens the
  deferral: the slot shape's one convicted failure was
  the seizure, now closed at the root; the arena's return
  conditions have not fired.
- **Hunk region growth (18 / 21–22 MiB)** — a later-map
  wall (taspir2/t2_rancor), process funding refused by
  the death band today; trigger unchanged (the first run
  whose HUNKCENSUS bill approaches the region).
- **MAPGLA growth (14 MiB comfort step)** — resolved
  NO-GROWTH by the campaign census (worst reachable pair
  11,198,460 B fits the shipped 11,534,336 B backing);
  trigger unchanged (a transition receipts the busy
  fallback on hardware).
- **Music Option B (11 MiB)** — the pre-priced trigger
  fallback of §0.2, not a spend. **Option C (IMAGESLOT
  8→5 MiB)** — only with Nate's word.
- **Stereo TOGGLE + HYBRID aspect** — Nate's decisions
  (dashboard #40); both build-ready paper, execute the
  day he answers. Nothing in this rung touches the
  present path.
- **Everything else in `m5b14-brief.md` §6** — unchanged
  (texture D4/D5 and the perf optimisations sequenced
  behind measurements; the desktop-save fixture load
  riding the first MAP REACHED card; the registry
  classes audit-owed with no current-line instance; the
  full clean-exit teardown deprioritised by Nate).

## 3. Build items

### 3.1 The structural bracket (z_memman_pc.cpp, files.cpp)
- New hook pair beside the read-name hooks:
  `JK_FS_StructuralBegin(void)` / `JK_FS_StructuralEnd(void)`
  over a depth counter, with the design note written in
  the FSSLOT block-comment idiom (the seizure's evidence,
  the class definition, the residual exposure).
- Z_Malloc: the FILESYS band route is entered only when
  the structural depth is zero. A suppressed allocation
  at or above `JK_FS_ARENA_MIN` prints the bypass line
  once and increments the bypass counter; below the floor
  it is indistinguishable from any libc ride (no line).
  The BSP-hint claim is untouched (the hint is raised only
  around tr_bsp's FS_ReadFile; it cannot be in flight
  inside the bracket, and the route guard sits in the
  FILESYS branch where the claims live).
- files.cpp: extern declarations beside the read-name
  hooks'; `FS_LoadZipFile` calls Begin after the
  `unzGetGlobalInfo` success check and End immediately
  before `return pack;` (the function's only post-
  allocation exit), so the bracket covers the buildBuffer,
  fs_headerLongs, and pack allocations and nothing else.
- FSSLOT stats: `structbypass=%d` added to all three
  forms of the stats line (not-initialised prints 0).

### 3.2 Churn gate leg 6 (gate twin only, JK_GATE_ARENACHURN)
The seizure pattern, synthetic, through the real path:
(i) under the structural bracket, a 780,099 B TAG_FILESYS
request (the buildBuffer shape) must NOT land in FSSLOT,
must leave the slot free, and must increment the bypass
counter by exactly one; (ii) control: the same request
shape at 524,333 B with NO bracket and NO read name must
claim FSSLOT (the suppression is the bracket, not the
size or the missing name) and release on free; (iii) the
leg-5 spike shape (three 524,333 B named reads) must
still serve 3/3 after both. Any miss fails the gate.

### 3.3 Relabel
Quote-aware M5B15→M5B16 pass over string literals in the
m4 tree + gl-layer (the M5B15 convention: string literals
only, historical comment citations preserved). The tree
ships with zero M5B15 string literals; BUILD_TAG=M5B16
drives the log filename, header, bottom-screen tag, and
the JK/16 witness tag by derivation.

## 4. Gates (the build does not ship without these)

- **Churn gate:** ARENACHURN legs 0–5 PASS as before,
  **leg 6 PASS** (§3.2). RESULT PASS or the build fails.
- **Boot/menu (ship binary, isolated dir):** W31HEAD
  JK/16, JKBTM init receipt, `MUSIC arena init OK
  backing=12582912 (linear heap, free before=… after=…)`,
  the descending linear ladder (MAPGLA → IMAGESLOT →
  MUSIC), MENU REACHED, zero `Failed to alloc`, and —
  the rung's signature receipts — **two `FSSLOT structural
  bypass` lines at FS_Startup (780,099 + 420,897 class)
  and the first transient band serve landing in FSSLOT**
  (no `state=held held=780099` anywhere).
- **THE ship gate — the Azahar visual gate, in full on
  the ship binary** (`m5b16-azahar-visual-gate.md`):
  stage 1 boot → menu legible; stage 2 NEW → difficulty;
  stage 3 creation driven THROUGH NEXT **and through the
  creation load** (the menu presents; frames inspected);
  stage 4 the yavin1 load leg; stage 5 in-game frames.
  Plus the two side programmes in the same gate: the
  clicktest run (§0.4) and the arm-B menu soak (§0.3).
  Delivery only if the gate clears through stage 5 or
  names an Azahar-unexercisable stage with its exact
  reason and its proof (the emulator-divergence doctrine:
  a stage the emulator cannot exercise is named, never
  waved — and a death the evidence convicts as the
  emulator's own, e.g. linear exhaustion under the RGBA8
  fallback with the process heap demonstrably healthy and
  the band fully served, is filed as exactly that, with
  the M5B13 hardware control cited).

## 5. The card — receipts in order

One run, Academy, real-user path (boot → menu → creation
→ BEGIN → load), intro played. The M5B14 card's receipts
stand (§5 of `m5b14-brief.md`), with these amended by
this rung:

1. **W1′ — the band, served:** at FS_Startup, the two
   structural bypass lines; through menu and creation,
   `FSSLOT serve` lines for the band's transients (the
   524,3xx spike by name among them) and **zero** `FSSLOT
   busy fallback` lines for transient reads; the exit
   stats read `state=free` (or a named transient held),
   never `held=780099`.
2. **Creation completes:** the creation menu presents
   (the stage no M5 build has reached since M5B13's
   hardware run) and BEGIN starts the load.
3. Receipts 3–10 of the M5B14 card unchanged (MAPGLA/
   BSPSLOT serves, phase-6 entry, HUNKCENSUS, **MAP
   REACHED — tenth asking**, the music set's 8 serves
   with zero misses and the `LINEAR free=` re-pricing
   readings, all eight in-game instruments, the exit
   receipts, the H1–H3 bottom-UI photos).
4. **Second boot — the etc= arm B:** already flown in
   the gate (§0.3); the card's arm-B item is discharged
   by the gate doc's F1 read unless the gate could not
   discriminate, in which case it reverts to a card item
   with the gate's reason attached.

---

*Sources: `m5b15-azahar-visual-gate.md` (the wall, the
census lines, F1–F6), `m5-15-impl.md`, `m5b14-brief.md`
§§0/2/5/6 (the triage, the card, the held register),
`music-arena-funding.md`, `subband-filesys-census.md`,
`campaign-container-table.md`, `process-heap-anatomy.md`,
`load-road-m5b14.md`, `etc1-known-answer-plan.md`,
`texture-fidelity-decision-tree.md`,
`~/workspace/programme-support/container-patterns.md`,
`~/workspace/programme-support/emulator-divergence.md`.*
