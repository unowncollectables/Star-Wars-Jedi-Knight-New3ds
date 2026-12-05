# M4-6 Implementation — The Sentinel Discriminator (tag M4BOOT6)

Implements §8 of `hardware-verdict-m4-5.md`. M4-5's DEMOTECHK gave
the first true witness: destination readbacks DIFF for tex
2056/2083, staged data provably stable, no legitimate content
change, the retire-list theory KILLED (staging provably outlived
the queued copies through the retire path; the picture never
healed in 10,010 frames). The fault is localised to the queued
copy's source/destination addressing — with one caveat standing:
both dest checksums shared the low halfword 0x9dc5 (~1/65536 by
chance), so the CPU readback of the VRAM window may itself be an
imperfect witness. M4-6 is the one more isolated M4 shot the
verdict's conditional allowed, built to decide three ways:

- **(a) the copy lands late** — readbacks converge to MATCH over
  the +1/+2/+10/+60 frame boundaries;
- **(b) the readback witness lies** — quads draw CORRECT while
  readbacks read DIFF;
- **(c) the queued copy itself is broken** — quads wrong +
  readbacks stably DIFF, classified by what actually landed.

## 1. The sentinel design

Three arms, ONE identical 64×64 RGBA8 pattern, uploaded three
ways. The pattern is a function of position — R = x·4 (ramp
across), G = y·4 (ramp down), B = 8 px checker 0xFF/0x30,
A = 255 — so byte content identifies position: a displaced copy
is *measurable*, not just detectable. Identical bytes across arms
make the cross-texture FNV comparison exact.

| Arm | Upload route | Decides |
|---|---|---|
| **CONTROL** | min filter GL_LINEAR set BEFORE TexImage2D → single-level build, uploaded at arm time while the host has NO frame open → citro3d's synchronous route | Validates the readback witness itself on a known-good upload. If even this reads DIFF, the witness is broken full-stop. |
| **DEMOTE-VRAM** | mipmapped build (default mipmap min filter), GL_LINEAR set after → demotePending; the rebuild fires at first bind mid-frame, inside the present hook's quad submit (emitState → jkaTexReassert), into VRAM | The exact demote path that corrupts the menu font, carrying known bytes. |
| **DEMOTE-LINEAR** | same demote, but `jkaForceLinearOnce` is set immediately before its first bind so its texBuild skips C3D_TexInitVRAM (linear C3D_TexInit, memcpy branch); the flag is cleared if the rebuild doesn't fire on that submit so it can never leak into a client rebuild | Splits (c): if LINEAR matches/draws right while VRAM doesn't, the fault is specific to the VRAM destination (the queued GX_TextureCopy into VRAM), not the demote mechanism or the staging. Its TRIGGER log line records the actual storage used — if it reads VRAM, the arm failed and the log says so. |

**Expected-bytes capture.** `uploadStagedLevel` copies the staged
level-0 buffer into `t->sentinelExpect` for sentinel-flagged
textures at every level-0 upload. The demote rebuild's upload is
the last before the trigger snapshot, and its bytes are identical
to the mipmapped build's (same cpuCopy, same staging route,
including the M4 row flip) — so the expectation is the exact
buffer the queued copy was handed, not a reconstruction.

**Trigger discipline.** The readback snapshot is taken only once
BOTH demote arms' demotePending flags have cleared (a warning
line logs if a demote doesn't fire on the first quad draw).
Boundary counts are presents after that trigger frame; because
presents are SYNCDRAW, at +1 the trigger frame's queued copy has
provably executed — a +1 DIFF cannot be "the copy hasn't run
yet" in the trivial sense.

**Readbacks.** From `jkaSentinelPresentHook` (called by
`jkaBackend_Present` after the in-frame check, before
C3D_FrameEnd) at +1/+2/+10/+60 presents after the trigger. Per
slot, one `SENTINEL READBACK` line: dest FNV vs expect FNV
(MATCH/DIFF), the data-pointer snapshot and live pointer, zero %,
**landOff** (offset where the expected buffer's first 32 bytes
appear inside the destination — the copy landed displaced),
**srcOff** (offset where the destination's first 32 bytes appear
inside the expected — the source read started displaced),
**cross** (dest FNV equals another slot's expect FNV — another
texture's bytes landed), and the first 16 bytes hex of dest and
expect. At +60: a `SENTINEL SUMMARY` line (per-slot MATCH@+n or
DIFF-at-all-boundaries + the branch reading) and a
`SENTINEL PHOTO POINT` line marking when the photo should be
taken.

**Quads.** The three textures draw as the LAST draws of every
frame while armed, 96×96 at y 68..164, x = 16 (CONTROL, white
border), 152 (DEMOTE-VRAM, red border), 288 (DEMOTE-LINEAR,
green border). Layer state is snapshotted and restored around
the draws so the menu underneath is undisturbed. A correct quad
shows red increasing right, green increasing down, blue/white
checker — judgeable in one photo with no font/art stack between
the texture and the eye.

**Sequencer.** `client_boot.cpp` at menu frame 40 (the M4-5
phase-B flip at frame 30 is unchanged and still fires first):
close the frame (`jkaGL_PlatformPresent(0)`) → `jkaGLSentinelArm()`
→ reopen (`jkaGL_PlatformBeginFrame()`) → one HLog line. The
close/reopen bracket is what puts the CONTROL upload on the
synchronous route.

## 2. Carry-overs and judgements

- **Retire list: KEPT.** Exonerated as the cause by M4-5's own
  deferred readbacks, harmless, and the discriminator must ride
  the exact M4-5 path — removing it would add a variable to the
  one experiment designed to have none.
- **DEMOTECHK stays live** for 2056/2083 (immediate + deferred
  readbacks, unchanged).
- **Exit ladder as-is.** Console as M4-5 had it (the
  quiet-screens rule binds the M5 line, not this M4 build).
- **Frozen title** 0x0004000004A4C200 / CTR-P-JKM4, 178 MB RSF,
  JK collection icon (verified embedded verbatim in the CIA).
- **Version: 6.0.0, honest.** makerom was passed `-ver 6144`;
  the shipped makerom drops minor/micro, so the build number
  rides the major field (raw = major×1024). TMD parse-back from
  the built CIA reads raw **6144 = 6.0.0** (byte-search method,
  calibrated against M4BOOT5.cia reading 5120 = 5.0.0 by the
  same method). This also clears the M4-5/M5CM0 5.0.0 collision.

## 3. Build provenance

Built in a tree copy (`phase2/scratch/m46-build-tree/phase2/`),
the M4-5 §9a method: the shared tree's m4 configuration is in
its M5 state, so the copy restores the M4 configuration from
`~/workspace/repo-push/jk/phase2/` (Makefile, source/main.cpp,
platform3ds/{client_boot,sys_3ds,sys_3ds_dispatch}.cpp),
`cm_probe.cpp` pruned, `code/game/*.cpp` symlinks pruned except
genericparser2.cpp, m2 symlinked to the shared tree. The four
gl-layer files (configuration-independent, shared by both lines)
were copied back into the shared tree after the build — their
diffs vs the shared tree are purely additive sentinel code, the
same pattern M4-5's changes followed. The m4/ configuration
files exist in their M4-6 form only in the build tree and in
this staging set.

Two build attempts died silently mid-compile (exit 2, logs stop
amid header warnings, different translation units each time —
exec-session/resource limits on a contended VM, not code
errors; the gl-layer with all sentinel code compiled clean in
the first attempt). A third run, launched fully detached,
completed: MAKE-OK, clean relink forced afterwards (two makes
had briefly overlapped in the same directory; the shipped ELF
is from a single uninterrupted link).

Artifacts: `builds/jka3ds-M4BOOT6.cia` (1,397,184 B, md5
0a03f0d3bbdc8511865a896d0f8c2da0), `builds/jka3ds-M4BOOT6.3dsx`,
ELF strings confirm SENTINEL/M4BOOT6/DEMOTECHK present.

## 4. Azahar gate

Isolated user dir (`phase2/scratch/azahar-m6/`, own config/pk3
symlinks/dspfirm — never the shared azahar-m4 dir), CIA install
route, 480 s. Evidence:
`phase2/scratch/azahar-m6/evidence-20261204-223911/`.

**Gate PASS on every criterion:** boot → `M4 MENU REACHED`;
phase A→B flip at menu frame 30; `SENTINEL SETUP` ×3 (identical
staged FNV 4502e9c5 across arms, expectCaptured=16384 for all);
frame-40 arm; the linear arm's forced-linear rebuild fired and
its TRIGGER records `storage=linear` (the arm did not fail);
`SENTINEL TRIGGER` AGREE ×3; READBACK lines at all four
boundaries; `SENTINEL SUMMARY` + `PHOTO POINT` printed; the
screenshot shows the three quads at their fixed positions with
the correct border colours; the end-of-gate START attempt landed
and the full exit ladder ran (`IN: START pressed` →
`JKA3DS tag=M4BOOT6 EXIT clean`); zero FATAL/panic/EB-ERROR
lines in 1,425+ log lines.

**What Azahar's readbacks did** (its texture storage diverges
from hardware — the M4-5 gate established this — so these are
plumbing results, not convictions): DEMOTE-LINEAR **MATCH at
+1** and every boundary after. CONTROL and DEMOTE-VRAM DIFF at
all boundaries with **zeros=100%** — Azahar keeps no CPU-readable
copy at the recorded VRAM addresses, and its quad interiors
render black (the same divergence that makes its menu font slab
— the photo question is hardware's alone). DEMOTECHK in Azahar
reproduced M4-5's hardware checksums exactly (2056: 545c9dc5,
2083: 6abc9dc5), which leads directly to §4a.

## 4a. The 0x9dc5 caveat is RESOLVED — analytically, pre-hardware

The verdict's caveat — both dest checksums share the low
halfword 0x9dc5, ~1/65536 by chance — is not a coincidence and
not evidence of a lying witness. FNV-1a of an **all-zero**
buffer whose length is a multiple of 2¹⁴ ends in 0x9dc5 (the
offset basis's own low halfword, restored by the prime's
multiplicative period over those lengths). Computed exactly:

| buffer | length | FNV(all-zero) | observed dest FNV |
|---|---|---|---|
| sentinel slots | 16,384 | **38699dc5** | 38699dc5 (Azahar) |
| tex 2083 | 524,288 | **6abc9dc5** | 6abc9dc5 (M4-5 hardware + Azahar) |
| tex 2056 | 1,048,576 | **545c9dc5** | 545c9dc5 (M4-5 hardware + Azahar) |

All three exact. Consequences:

1. **M4-5's hardware readbacks were all-zero buffers, full
   extent.** The recorded VRAM addresses of tex 2056/2083 held
   zeros — the queued copies did not land at the addresses the
   layer recorded. (An FNV collision with non-zero content is
   ~2⁻³² per buffer; the sentinel's own zeros=100% field
   independently confirms the readback reports zeros honestly.)
2. **The readback mechanism does not fabricate.** Branch (b)
   narrows: the witness reads the recorded address faithfully;
   what remains open is whether the recorded address is where
   the GPU actually samples from.
3. The hardware run's question is therefore precisely: **do
   the quads draw the pattern while the recorded addresses
   hold zeros?** Yes → the copies land at different addresses
   than recorded (destination/pointer bookkeeping is the
   defect; the GPU samples elsewhere). No (black/wrong quads)
   → the copies never land anywhere the GPU samples either,
   and the queued-copy path itself stands convicted with the
   zeros classification already in hand.

## 5. What each hardware outcome convicts

- **Any slot MATCH@+n after DIFF@earlier** → branch (a): the
  queued copy lands late; n names the latency. The menu defect
  becomes a presentation-timing problem (the rebuild's texture
  is bound before its copy lands), and the fix direction is
  ordering/synchronisation at bind, not the copy itself.
- **CONTROL DIFF at all boundaries** → the readback witness is
  broken even for a synchronous upload: every DEMOTECHK verdict
  (including M4-5's) is void, and the investigation restarts on
  eyes + in-VRAM sampling evidence only.
- **Readbacks DIFF at all boundaries + photo shows a quad's
  pattern CORRECT** → branch (b) for that arm, as refined by
  §4a: the readback faithfully reports zeros at the *recorded*
  address, so the lie is in the address bookkeeping — the copy
  landed (and the GPU samples) somewhere else. DEMOTECHK-style
  witnesses are retired as address-blind, the demote path
  itself is acquitted, and the hunt moves to which pointer the
  rebuild records vs which the copy targets.
- **Readbacks stably DIFF + photo wrong** → branch (c): the
  queued copy itself is broken. The classification fields say
  how: zero % ≈ 100 → the copy never wrote (or wrote
  elsewhere); `cross` names another texture → destination
  addressing aliasing; `landOff` > 0 → the sentinel's bytes
  landed displaced by exactly that many bytes (destination
  offset arithmetic); `srcOff` > 0 → the source was read
  displaced (staging-address arithmetic); first16 vs expect
  first16 distinguishes shifted content from foreign content.
- **DEMOTE-LINEAR clean while DEMOTE-VRAM is branch (c)** → the
  fault is specific to the VRAM-destination queued copy
  (GX_TextureCopy into VRAM / its address computation), and the
  demote mechanism, staging and source are all acquitted; the
  fix direction is the copy's destination setup.
- **All three arms MATCH at +1 and draw correct** → the demote
  path is acquitted wholesale under sentinel conditions; the
  menu defect then lives in something the sentinel didn't
  replicate (real textures' sizes/formats, the phase-B rebuild
  set, or bind timing against real menu draws) — and M4-5's
  2056/2083 DIFFs stand unexplained by this arm, which is
  itself a finding.

## 6. Files

- `phase2/gl-layer/src/gl_texture.c` — sentinel section
  (pattern, arm, quads, readbacks, classification), staged-byte
  capture in uploadStagedLevel, jkaForceLinearOnce in texBuild,
  JkaTex sentinel fields. (Shared tree updated.)
- `phase2/gl-layer/src/gl_core.c` — present hook call.
  (Shared tree updated.)
- `phase2/gl-layer/src/jka_gl_internal.h`,
  `phase2/gl-layer/include/jka_gl_platform.h` — declarations.
  (Shared tree updated.)
- `phase2/m4/platform3ds/client_boot.cpp` — frame-40 sequencer;
  phase tags retagged M4-6. (Build tree; M4 configuration.)
- `phase2/m4/Makefile`, `phase2/m4/source/main.cpp` — target
  jka3ds_m4boot6, BUILD_TAG M4BOOT6. (Build tree.)
- `phase2/build-m4-6.sh` — build + package script (-ver 6144).
- `phase2/test-card-m4-6.md` / `builds/test-card-m4-6.md`.
- Push staged at `~/workspace/repo-push/jk-m4-6.paths`
  (14 paths). **Not pushed.**
