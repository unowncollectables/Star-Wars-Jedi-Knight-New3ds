# STAR WARS JEDI KNIGHT — M5B17 impl (22.0.0)

Brief: `m5b17-brief.md`. Predecessor: `m5-16-impl.md`,
`m5b16-azahar-visual-gate.md`.

Status: §3.1 (BSPSLOT deferral), §3.2 (carve audit), §3.3
(ETC1 fix behind the KAT) and §3.4 (relabel) are LANDED and
host-proven; the build is made and TMD-verified; the full
gate ran in clear windows under the Dec 8 priority order.
**Outcome: M5B17 is HELD — the gate fails at stage 4 (the
deferred carve cannot be taken at first use; §5). The
backdrop fix and the first completed creation in the
programme are both proven on frames.**

---

## 1. §3.1 — the BSPSLOT lazy carve (z_memman_pc.cpp)

Done as briefed. The eager `JKBSPSlot_Init()` call is removed
from `Com_InitZoneMemory`; the init block comment records the
deferral and its evidence, and the slot's own design block
comment carries an appended "M5B17 — THE CARVE DEFERS TO
FIRST USE" correction in the file's idiom (prior text
preserved as record). `JKBSPSlot_Alloc` already called
`JKBSPSlot_Init()` lazily on entry; a grep confirms it is
now the init's ONLY caller, so the carve point is exactly
the first BSP-class claim. One receipt line was added at the
top of `JKBSPSlot_Init`, printed before the existing
init-OK line:

```
M5B17 BSPSLOT deferred carve taken at first BSP-class claim (claimant follows)
```

The failure shape is unchanged: a failed take prints the
existing `init FAILED` line and BSP-class reads fall back
to the arena/libc routes, loud. Stats forms unchanged (the
slot reads `not-initialised` until the carve — the
deferral's negative receipt in any menu-phase zone dump).

## 2. §3.2 — the carve audit

The brief's §0.2 table stands as the audit; it rests on the
M5B16 gate's death snapshot (`M5ZMALLINFO arena=100544512
uordblks=99239816 fordblks=1304696 ordblks=2602`; FSSLOT
`serves=20` free at the death; BSPSLOT `serves=0`; hunk
live=2,924,926; BIGSLOT serves=1 held=11,802,401).
Dispositions: BSPSLOT DEFER (this rung); hunk / BIGSLOT /
FSSLOT KEEP eager (each serves inside the menu/creation
leg); workspace + PNG arenas KEEP at 5,242,880 B each —
the shrink the tasking floated is REFUSED on the brief's
numbers (leg-local peaks 524,288 / 1,050,624 B vs binding
load-leg peaks of 4,194,304 B each; 5 MiB is already the
census price, and the deferral buys 14× the measured
shortfall without touching them); MAPGLA / IMAGESLOT /
MUSIC are linear-heap carves, a different budget, KEEP
(MUSIC at Option A as priced in m5b16-brief §0.2).

The missed-carve grep the brief demanded: outside
z_memman_pc.cpp's container set, the only init-time
process-heap takes of note are the Witness socket buffer
(memalign 0x100000 = 1 MiB, process) and the sound DMA
buffer (16 KiB, linear). Neither has the serves=0-through-
creation property at a size that matters against an
18,874,368 B deferral and a ~1.3 MB shortfall; both are
named here as found-and-dispositioned (KEEP, with that
reason), so the audit's set is complete.

## 3. §3.3 — the ETC1 fix, behind the known-answer gate

Executed per `etc1-known-answer-plan.md`, in its order:
fidelity → corpus → vectors → producers → sanity → block
diff → hand-encode → verdict → fix → re-run as gate. All
tooling and evidence under `phase2/scratch/m5etc1/kat/`.

### 3.1 Fidelity (§3.1 of the plan) — PASS

A fresh host build of `etc1_verify` from the shipped
`gl-layer/src/etc1_codec.c` reproduces all five M5B3
samples to the recorded 2-decimal RMSE (3.04 / 4.36 / 2.91
/ 0.64 / 0.57) AND byte-identically against pristine
copies of the shipped `.etc` outputs (kept in
`kat/fidelity/`; md5s recorded in the run logs). The host
tool is the device codec; downstream reads are meaningful.

### 3.2 Corpus and vectors

Corpus frozen as briefed (MANIFEST + sha256 per image):
the convicted defendant itself, `gfx/menus/
main_background.tga` (1024×1024, GPU_ETC1A4 — it has real
alpha), `charmenu_bottom` and `sabermenu_box` (creation/
menu pane class), `jedi_tf/face.png`, plus the plan's
C2–C4 (tree1_alpha, templewall, console_bg). Input
contract pinned from gl_texture.c: the corpus `.abgr` is
the layer's post-flip [A,B,G,R] grid; the ABGR→PNG→ABGR
round-trip is byte-asserted in corpus_extract.py.

Vectors per §4, each with its forcing argument
machine-checked by full parameter-space enumeration
(kat_lib.zero_error_assignments): V-A1/V-A2 (alpha),
V-D1..V-D7 (table pairs), V-D8a/b/c (table 7, split three
ways — the full modifier set cannot co-occur in one
zero-error subblock; deviation recorded in the manifest),
V-D9/V-D10 (negative deltas −1/−3, added by this rung: the
D1–D8 family only exercises delta +1), V-I1 (individual;
(253,0,0)/(0,0,253) — solid 255 is not exactly
representable), V-F1/V-F2 (flip 0 / flip 1 — the plan's
flip labels are swapped vs the spec; recorded), V-P1..P3
(decode-position), V-E1, and **V-X1**, added by this rung:
an asymmetric selector pattern with a unique zero-error
assignment that does NOT satisfy v(rot180(p)) = v(p)^1.
V-X1 exists because the diagnosis (§3.3) found every
GREYIDX-pattern vector degenerate between the two
candidate selector readings; V-X1 is the discriminator
that convicted.

### 3.3 The sanity failure, and the diagnosis it forced

The §3.2 sanity decode FAILED as designed on first run —
the referee's streams read as garbage (RMSE 86–108)
against the then-current spec decoder in both row
orientations, while the layer read 1.8–3.2. The failure
was resolved empirically, step by step, before any block
diff was trusted (all instruments in `kat/diag_*.py`):

1. **Alpha is clean.** The A4 alpha plane decodes at
   RMSE 0.0–2.8 under the spec reading as shipped (8 B
   alpha first, sequence n = x*4+y column-major, low
   nibble if n even, ×17, not byte-reversed). V-A1's
   alpha channel is exact.
2. **Tiling is clean.** The spec tile order (tiles
   raster, in-tile Morton bx+2*by) beats every
   alternative tried on every test image.
3. **Colour blocks are little-endian u64 words.**
   Byte-reversing each referee colour block makes its
   field bytes agree with the layer's on shared
   assignments. (Device-order = tex order: .t3x payloads
   upload verbatim in the 3DS homebrew flow, and the
   M5B16 arm-A confetti is what bases-read-from-selector-
   bytes looks like.)
4. **The selector definition is not the raw index, and
   the scan is rotated.** Two candidate readings survived
   to the end and the symmetric vectors cannot separate
   them (the (1−v)%4 identity makes them coincide on
   every GREYIDX pattern). The grey/colour solid probes
   separated the index definition; the one-deviant probe
   separated the scan (a deviant at image (0,0) lands at
   stream scan position 15, block position unchanged —
   within-block 180° rotation, block grid untouched);
   **V-X1 convicted the pair exactly**: under
   index = ((1−p1)<<1) | (p1^p2) with scan position i
   belonging to pixel (3 − i//4, 3 − i%4), V-X1's
   referee block decodes at RMSE 0.000; the three rival
   readings give 3.7 / 4.7 / 6.0. The same reading decodes
   every forced vector at 0.0 and the whole corpus at
   encoder grade (console_bg referee 45.0 → 1.8;
   templewall 19.5 → 3.2; the backdrop 12.7 → 2.2).
5. **Negative deltas are two's complement** (V-D9/V-D10
   ad-hoc probes first, then permanent vectors; both
   exact under the corrected reading).
6. **A4 referee property (not a convention):** tex3ds
   zeroes the RGB of alpha==0 pixels (measured: decoded
   RGB ≈ 0 exactly in the a==0 bucket over 2.5M pixels;
   true RGB for a≥1). A4 colour evidence is therefore
   restricted to visible pixels — produce.py's
   judge_rmse and blockdiff's ALPHA-REGION exclusion
   implement exactly that.
7. **ALPHA-QUANT (measured, deliberately not matched):**
   the referee's alpha nibble is exactly (a >> 4) on all
   2,555,904 corpus A4 pixels; the layer rounds
   ((a*15+127)//255). A deterministic quantisation-rule
   difference in a direct packing — counted separately
   in the report, never a verdict class. The fix does
   NOT adopt it: round-to-nearest is the better
   quantiser and the hardware reads the plane
   identically either way.

### 3.4 The verdict (pre-fix)

`kat/DIFF-REPORT.prefix.md` (snapshot of the generated
report; `diff.prefix.json` beside it):

**VERDICT: CONVICTED: PACK-PIXIDX** — exactly one
convention class: 47,976 corpus blocks, plus every forced
vector failing on selector bits alone. The convicted
convention, stated completely: *the colour block is a
little-endian u64 word whose selector planes carry
index = ((1−p1)<<1) | (p1^p2) at 180°-rotated scan
positions; the layer packed the raw index in natural
scan order in canonical byte order.* CHOICE 146,925 /
CHOICE-SEARCH 672 + 12 (V-D8a/b/c, §3.6) / ALPHA-QUANT
26,015 / ALPHA-REGION 62,547 are the counted-separately
classes, per the plan. Two classifier shadows were
dissected and absorbed on the record before the verdict
was allowed to stand: 13 PACK-TABLE + 3 PACK-BASE blocks
(console_bg's repeated motif) are the same convention
expressing where the reinterpretation coincides on the
other fields — the (39,80) block dissects in full in the
working notes: the layer's own-convention decode of that
block is a good encode (SSE-tied table choice), and its
reference-convention re-read coincidentally reproduces
tex's selector grid, leaving the table field as the only
visible difference. The classifier's repack test (does
the convicted transform explain this block?) is what
absorbed them honestly.

### 3.5 The §6 hand-encode leg — the SPEC is the outlier

`kat/hand/THREE-WAY.md`: hand-encode of sabermenu_box
written from TEXTURE-SPEC.md + the Khronos layout only.
hand == layer on 2,693/4,096 colour blocks; hand ==
tex3ds on 0. Plan §6 case 2: the JK implementation
faithfully implements the spec; **the spec's convention
is wrong.** The correction is owed against
`~/workspace/jak-3ds-port/phase1/textures/TEXTURE-SPEC.md`
and the Jak converter (`fr3_to_tex.cpp`, which shares
the spec's selector/byte-order reading) must be audited
for the same convention before either programme ships
another ETC texture — filed here and in the gate doc;
the Jak tree itself is not edited from this lane.

### 3.6 The fix (gl-layer/src/etc1_codec.c only)

Three changes, all inside the codec, plus the header's
convention text corrected in etc1_codec.h:

1. `packSelectors`: emits the reference bits — for pixel
   (x,y) with table index v: scan position
   (3−x)*4 + (3−y), p1 = 1 − (v>>1) into bytes 4/5,
   p2 = p1 ^ (v&1) into bytes 6/7.
2. `jkaEtc1EncodeBlock`: emits the winning block
   byte-reversed (the little-endian u64 device order).
3. `jkaEtc1DecodeBlock`: canonicalises its input and
   assembles selectors with the same corrected
   definition, so the codec's own verification reads
   stay honest.

Untouched, per the brief: the alpha policy and its
rounding, the encoder search (span-guided order,
quantised-average bases), the RMSE escape, the tiling.
The codec's only consumer is gl_texture.c via
jkaEtc1EncodeLevelTiled (grep-verified); no persistent
cache of encoded bytes exists to invalidate.

### 3.7 The fix gate (plan §7, run via run_kat_postfix.sh)

- Fidelity: all five M5B3 RMSEs reproduce exactly
  post-fix (the encoder's quality did not move); the
  byte-compare against the shipped outputs differs BY
  DESIGN — that difference is the fix.
- Sanity: ALL PASS (produce.py's pass band gained a 5.0
  absolute floor, documented in the tool: post-fix the
  layer is exact on the forced vectors, so a purely
  relative band collapses onto the referee's measured
  approximations — V-A1 3.92, V-D8a 3.12 — and would
  file them as layout failures; a layout fault reads
  40–150).
- **Vectors: every BYTE-EXACT vector is byte-IDENTICAL
  to tex3ds** — V-D1..D7, V-D9, V-D10, V-I1, V-F1, V-F2,
  V-X1, V-P1, V-P3 fully IDENTICAL; V-A1/V-A2's alpha
  planes byte-identical (their colour halves sit in
  ALPHA-REGION by the referee's own zeroing). Named
  exception: V-D8a/b/c classify CHOICE-SEARCH — the
  enumerator proves a zero-error table-7 assignment
  EXISTS for each, but neither production encoder finds
  it (referee decodes 3.1–4.1; layer 0.0 on D8a via a
  different zero-error assignment than the referee's,
  4.56 on D8b/c). That is an encoder-search quality
  gap on both sides, not a convention: the table-7
  field packing itself is pinned by the same vectors'
  field reads. Closing it is encoder-search work,
  outside this rung's named convention and outside the
  plan's fix scope (§4.4 scopes the search out).
- Corpus: IDENTICAL 45,182 blocks; convention classes
  PACK-PIXIDX 3 / PACK-BASE 18 remain as **named,
  individually dissected search differences**, not a
  surviving convention: the 18 PACK-BASE blocks differ
  by exactly one quantisation step on one or two
  channels with selectors/tables identical and the
  direction alternating (layer higher on charmenu_bottom
  (6,39): 187 vs 170; lower on console_bg (17,45):
  (51,68,102) vs (68,85,119)) — a base-field packing
  fault cannot alternate direction; the 3 PACK-PIXIDX
  blocks are flip-partition equivalences on near-uniform
  blocks (templewall (154,11) and (250,191): flip 0 vs 1,
  same bases/tables, decodes 10.2 vs 8.3). Every other
  corpus block is IDENTICAL or CHOICE/CHOICE-SEARCH.
  `kat/DIFF-REPORT.postfix.md` is the generated record.

## 4. §3.4 — relabel

Done as briefed: the quote-aware pass
(`scratch/m5b17-relabel.py`, C scanner, string literals
only, comments preserved as historical record) relabelled
126 literals across 11 files (m4/platform3ds/{client_boot,
jk_witness, sys_3ds, sys_3ds_input, sys_3ds_sound}.cpp,
m4/code/{client/cl_main, qcommon/files, qcommon/
z_memman_pc, ui/ui_main}.cpp, gl-layer/src/{gl_core,
gl_texture}.c); with §1's new receipt line the tree
carries 127 M5B17 literals. Residual "M5B16" hits are all
inside comments (kept as record — one, jk_witness.cpp's
"M5B16 -> JK/15" comment, is a pre-existing inaccuracy:
the derivation takes the digits after the last 'B', so
M5B17 yields JK/17 correctly). No separate JK/16 or
log-filename literals exist; TAG in build-m5-17.sh drives
log name, header, bottom-screen tag and the witness tag
by derivation. build-m5-17.sh is created from
build-m5-16.sh (TAG=M5B17, VER=22528, variant tags
M5B17S/C/PV/G/W/F/U).

## 5. Build and gates — M5B17 HELD (gate fails at stage 4)

Builds (build-m5-17.sh): ship `builds/jka3ds-M5B17.cia`
(2,566,592 B, SHA1 1c4db66a589c40f83881183a6de04e37912aae48;
TMD parse-back: title 0x0004000004A4C200, version_raw
22528 = **22.0.0** ✓) and the ARENACHURN twin
`builds/jka3ds-M5B17G.cia`. Push paths staged at
`~/workspace/repo-push/jk-m5-rung17.paths`, NOT pushed.

Gates, in the brief's order (full record:
`m5b17-azahar-visual-gate.md`):

- **KAT gate: PASS** (§3.7).
- **Churn gate: PASS** — ARENACHURN RESULT PASS
  (fails=0 skips=0), legs 0–6 incl. leg 6; the twin's
  continued boot produced both FSSLOT structural
  bypasses in vivo, W31HEAD JK/17, MENU REACHED, and
  zero BSPSLOT lines anywhere in its log.
- **Boot/menu receipts (ship): PASS** — W31HEAD JK/17
  core=2, JKBTM init, MUSIC arena ladder identical to
  M5B16's (23946240 → 11363328), both bypasses at
  FS_Startup, MENU REACHED, zero Failed to alloc before
  BEGIN, no BSPSLOT init line before BEGIN.
- **Census invariance: PASS** — every texture both this
  run and M5B13 arm-A ETC-built carries an identical
  etcrmse=; the single absent M5B13 value (texture
  2119, 4.11) is an Azahar TexInit fallback in this
  run, not a moved value (gate doc).
- **Visual gate: FAILS AT STAGE 4.** Stage 1 PASS —
  **the backdrop is clean in arm A** (the ETC1 fix's
  frame receipt; menu legible). Stage 2 PASS
  (difficulty by the touch route; F3/F4 re-exercised
  end-to-end, TAP receipts at UI (12,16), (120,224),
  (522,456)). Stage 3 PASS — **creation completes its
  load and presents for the first time in the
  programme** (the deferral carried the leg; no
  225,963 B death). Stage 4 FAIL — at BEGIN, the
  deferred carve was claimed and **failed**:
  `M5B17 BSPSLOT init FAILED (backing 18874368 bytes)`
  (run-3 log line 1459); the load continued on fallback
  routes (FSSLOT 55 serves, IMAGESLOT 95, MAPGLA
  served) and died at a 65,581 B TAG_FILESYS alloc
  with the process heap 96.3% consumed and fragmented
  (ordblks=7676). Stage 5 not reached. **MAP REACHED:
  absent.**

**Disposition: M5B17 is HELD, not delivered; no test
card.** Both spends are proven (backdrop healed on
frames; creation completes), and the rung's headline
mechanism is convicted in its deferred form: the carve
that starves creation when eager cannot be taken when
deferred. The next brief's decision space — claim-sized
first-use take, a heap reset at the creation→load
boundary, and the genuinely-open hardware read on the
load leg's process appetite — is laid out with its
evidence in the gate doc's closing section.
