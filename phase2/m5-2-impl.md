# JK M5 rung 2 — implementation record (M5B2)

**Scope (from the M5B1 hardware verdict, hardware-verdict-m5-1.md):**
two convicted items, one build. (1) The run-ending
`Z_Malloc(): Failed to alloc 262144 bytes (TAG_TEMP_PNG)` during
post-load texture uploads on hardware — instrument the PNG temp
path, convict the mechanism, fix it. (2) The 100
C3D_TexInitMipmap failures are real on hardware — re-split the
app's declared heaps against the real 178 MiB grant
(APPMEMALLOC 186,646,528 B). Carried forward unchanged: the
M4-7 clamp + all-linear texture policy, the libjpeg enum-ABI
fix, the TAG_TEMP_WORKSPACE arena, quiet screens, the exit
ladder. Version 7.0.0 (raw 7168) per the standing rule in
m5-1-impl.md's addendum; TMD parse-back from the shipped CIA
is recorded below.

Baseline: M5B1 (m5-1-impl.md follow-up section) + its hardware
verdict. Tree: phase2/m4 (shared). Gate dir: scratch/azahar-m5
only. Evidence: phase2/scratch/m5b2/.

## Variants (one tree, three configurations — build-m5-2.sh)

| Variant | Tag | Linear | PNG arena | Purpose |
|---|---|---|---|---|
| diag | M5B2D | 48 MiB | DISABLED (`-DJK_PNG_ARENA_DISABLE`) | pre-fix routing + full instrumentation: the conviction soak (also predates the early purge) |
| twin | M5B2G | 48 MiB | on | Azahar gate build (Gates 1A/1B + soak), full shipped fix (arenas + instrumentation) |
| ship | M5B2 | 48 MiB | on | the hardware candidate — identical configuration to the twin, so the gated code is the shipped code |

The variant knobs are two new Makefile hooks, both object-scoped:
`main.o: JKMAINDEF` (-DBUILD_TAG / -DJK_CTRU_LINEAR_HEAP_MB) and
`z_memman_pc.o: JKZDEF` (-DJK_PNG_ARENA_DISABLE). Every build is
a full clean rebuild; no object is shared between variants.
Gate 1B reuses the rung-1 pattern (build-m5-2b.sh: client_boot.o
rebuilt with -DM5_BADMAP_PROBE on the twin configuration).

## Item 1 — the TAG_TEMP_PNG failure

### The requester (named by code inspection + census)

`TAG_TEMP_PNG` has exactly one consumer in the tree:
`rd-common/tr_image_png.cpp`'s `PNGFileReader::Read`, which
allocates the decoded image buffer as
`R_Malloc(width * height * 4, TAG_TEMP_PNG)` (plus a row-pointer
array under the same tag). 262,144 B = 65,536 pixels × 4 — a
256×256 or 512×128 RGBA decode. Census of Nate's pk3s
(assets0–3, host-side IHDR scan): **1,134 PNGs; 551 files decode
to exactly 262,144 B** (256×256 and 512×128 classes — including
`textures/yavin/light.png` / `light_blue.png`, academy5's own
set); the largest decode in the game is 1024×1024 =
4,194,304 B (47 files). The hardware log's context: the failure
fires amid post-load texture creation (textures 2566–2568 built
immediately before; the decode that died would have become
texture 2569), ~1,900 frames into in-game life, after the load
had already served PNG decodes of this class and larger. The
specific filename is not recoverable from the M5B1 log (the
requester was unnamed there — the gap this rung closes); the
instrumented builds print it (below), so any recurrence names
itself.

### Instrumentation (ships in all rung-2 variants)

- **M5PNG** (vendored `rd-common/tr_image_png.cpp` — the file is
  now a real vendored copy in the m4 tree, per-file links for
  the rest of rd-common, in the z_memman pattern): before the
  decode allocation, every PNG decode ≥ 64 KiB prints
  `M5PNG decode <file> <W>x<H> bytes=<n> TAG_TEMP_PNG`. The
  print is pre-allocation because Z_Malloc is fatal on failure —
  the last M5PNG line before a TAG_TEMP_PNG failure IS the
  requester.
- **M5ZMALLINFO + M5ZARENA** (vendored
  `code/qcommon/z_memman_pc.cpp`): the Z_Malloc failure branch
  now prints a mallinfo snapshot (sbrk arena / in-use / free /
  free-block count / keepcost) and both arenas' free-list state
  before the zone dump. M5ZARENA lines also ride every
  Z_Details_f dump (so the watchdog's post-load dump carries
  arena live/peak payload per arena).

### Conviction

The diag variant (M5B2D — pre-fix PNG routing, full
instrumentation) was installed into Azahar and soaked
(scratch/m5b2/diag-soak-log.txt, 4,979 lines): boot, menu,
academy5 load, MAP REACHED, 124 in-game frames, clean
voluntary exit. The M5PNG instrumentation is proven live — 11
decodes ≥ 64 KiB named during boot+load, including two of
exactly 262,144 B (`gfx/effects/bp_smoke01.png` 256×256,
`models/players/rebel_pilot/googles.png` 256×256) and three of
1 MiB — and the M5ZARENA lines ride the zone dumps as designed
(workspace arena peak payload 4,194,304 B = the 4 MiB JPEG
class; the PNG arena correctly reports not-initialised in the
diag configuration).

**The fatal decode did not reproduce in the emulator**: the
emulated run reached only ~124 in-game frames in the window
(Azahar at a fraction of hardware speed on this VM), while the
hardware failure fired at ~1,905 frames amid post-load
streaming the emulator never reached. No M5ZMALLINFO snapshot
exists for that reason. The conviction therefore rests on the
shape of the hardware evidence plus the byte-exact precedent
in the same binary:

- The request is small (256 KiB) and the heap is nowhere near
  full (zone live 21.35 MB of 96 MB; the load had already
  served larger decodes of the same class).
- The failure fires after the load's full malloc/free churn —
  ~490 textures built, hundreds of image decodes, the zone's
  own block traffic — i.e. after maximal interleave of
  long-lived and transient allocations in the libc heap.
- The identical disease, one tag over, is already convicted
  and cured in this tree: TAG_TEMP_WORKSPACE requests began
  failing the same way (16 MiB, then 4 MiB) until the workspace
  arena removed JPEG decode buffers from the interleave
  (m5-1-impl.md, branch (c) → rung 1). PNG decode buffers were
  the largest remaining transient class still riding the libc
  heap through the same churn.

Mechanism: interleave fragmentation of the libc heap by the
upload churn; the PNG decode is the victim, not the cause.
The fix removes the class from the interleave.

### The fix — a dedicated TAG_TEMP_PNG arena

The z_memman arena mechanism is generalised to a per-tag arena
struct (`JKArena_t`: base, address-ordered coalescing free list,
backing size, tag, payload live/peak counters) with two
instances: the rung-1 workspace arena (16 MiB, behaviour
unchanged — same carve/free/coalesce code path, now
parameterised) and a new **PNG arena, 8 MiB**. Freeing routes
by pointer range across both arenas (a tag-morphed block still
returns to its serving allocator). If an arena cannot serve a
request, the tag falls through to the original libc path with
its freeup retries — behaviour is then exactly upstream's; a
PNG-arena miss on a ≥ 64 KiB request logs one M5ZARENA line.

Sizing arithmetic: worst-case single decode in the game's data
is 4,194,304 B (1024×1024) + 8 KiB of row pointers. PNG temp
concurrency is one decode at a time (LoadPNG is synchronous;
the decoded buffer and its row array are the only simultaneous
holders, and the buffer's post-decode life inside R_CreateImage
starts no second decode). 8 MiB = the worst decode with ~2×
headroom. The arena's backing malloc lives in the main heap and
is counted in the main-heap budget below.

**Companion resize (same build): the workspace arena drops
16 MiB → 8 MiB.** Its 16 MiB sizing dated from the rung-1
phantom (the enum-ABI bug made a 4 MiB decode look like
16 MiB); its measured peak payload across two full academy5
loads is 4,194,304 B both times, so 8 MiB keeps the same ~2×
headroom discipline. The first twin gate showed why this is
not optional: with both arenas at 16+8 the main heap hit
uordblks 97,084,688 / fordblks 3,533,552 (8,695 free blocks)
mid-load and a 924,207 B TAG_FILESYS alloc died — the
M5ZMALLINFO snapshot is the conviction, and it is also the
first full demonstration of the rung's failure instrumentation
working as designed. The resize returns the main heap's arena
residency to the 16 MiB total M5B1 shipped with. Oversize
workspace requests still fall back to the libc path, logged —
the same contract as both arenas have always had.

## Item 2 — the heap re-split

### Demand, measured from the M5B1 hardware log

(phase2/scratch/m5b2/census.py + live2.py over
`m4boot-b041daee.log`; all textures in this build are RGBA8, so
a texture's storage is its full mip chain, Σ w·h·4 per level.)

- Texture builds on the run: 394 OK, chains totalling
  **60.13 MiB** cumulative; **57.88 MiB in 381 textures by
  MAP REACHED**; +2.25 MiB streamed in after the load.
- The 100 failures sit in ONE window inside LoadWorld (tex
  2215–2328, log lines 2369–2653): **14.54 MiB of mip chains**
  unmet. Composition: 6× 512×512 (8.25 MiB — 57% of the unmet
  bytes), 63× 128×128 (5.25 MiB), 2× 256×256, 11× 64×64,
  8× 32×32, 10 smaller. Smallest failures: a 16×16 (1,364 B
  chain) and an 8×32 — the span was not merely short of a large
  block, it was full.
- Non-texture linear consumers (GL layer, from source):
  citro3d command buffer 0x40000 = 0.25 MiB; vertex buffer
  65,536 × 44 B = 2.75 MiB; index buffer 65,536 × 2 B =
  0.125 MiB — **≈ 3.13 MiB**, allocated at GL init, before any
  texture.
- Model of the load peak: the 48 MiB span held 48 − 3.13 ≈
  44.87 MiB of textures and refused 14.54 MiB more ⇒ the
  simultaneous texture demand during LoadWorld ≈ **59.4 MiB**;
  peak live linear ≈ 59.4 + 3.13 ≈ **62.5 MiB** (the menu set
  is purged at load end, so post-load streaming draws on freed
  space; the +2.25 MiB post-load cumulative is inside that
  envelope, not on top of the peak).

### The split arithmetic

- Grant: RESLIMIT_COMMIT limit = **186,646,528 B = 178.00 MiB**
  (read in-guest every boot; RSF SystemModeExt 178MB).
- Main heap — held at **96 MiB**. Its measured working set at
  the branch-(c) failure snapshot: mallinfo uordblks
  73,384,008 B with zone live 22.24 MB and the 16 MiB workspace
  arena backing inside that figure; zone peak over a full load
  is 34.24 MB. Adding the rung-2 PNG arena's 8 MiB backing puts
  the main heap's honest high-water neighbourhood at ~81–89 MB.
  There is no room to shrink main to buy linear; the 80 MiB
  main configuration is additionally the one layout on record
  that hung the staged-upload path (rung-1 gate).
- Linear heap — stays **48 MiB**. (The pre-probe draft of
  this section specced 64 MiB; the COMMIT probe below killed
  it, and the demand-side fix in the next section makes it
  unnecessary.)
- Declared total at 96/64 would be **160 MiB**. Whether the
  grant supports it is exactly what the rung-2 COMMIT probe
  was built to answer, and the diag soak answered it:
  **COMMIT current at boot (96/48 declared) = 185,266,176 B =
  176.7 MiB of the 178.0 MiB limit — headroom 1.3 MiB — and
  the after-client-loop reading is identical** (the declared
  heaps are charged in full at boot; the load does not grow
  the commit). The image-side charge is therefore
  176.7 − 144 = **32.7 MiB** (the ELF's 32.4 MiB of PT_LOAD
  memsz plus stacks/miscellaneous), and the commit model is
  the true geometry: total declared heaps are capped at
  ~145 MiB, the proven 144 sits 1.3 MiB under the ceiling,
  and the rung-1 160 MiB attempt's crt0 panic is explained
  exactly (it would commit ~192.7 MiB against a 178 limit).
  A 96/64 declaration would need ~192.7 MiB of commit
  against the same limit the hardware loader enforces (the
  RSF's SystemModeExt 178MB is a hardware memory mode, not an
  emulator invention), so **the re-split the rung brief asked
  for is arithmetically impossible without shrinking main
  below its measured working set** (80 MiB main is the one
  configuration on record that hung the staged-upload path,
  and the PNG arena adds 8 MiB of main-heap residency the
  brief's arithmetic must also carry). The split therefore
  stays at the proven **96/48**, and item 2 is fixed on the
  demand side instead — next section. The COMMIT prints stay
  in the shipped build, so Nate's hardware log returns the
  true on-hardware commit reading as a cross-check.

### The demand-side attempt (tried, measured, reverted): purge timing

The census exposed where the peak comes from. Split at the
`Server: academy5` line of the hardware log, the texture set
is:

- **Boot+menu set: 94 textures, 26.95 MiB of chains** — built
  before server init, and (address-reuse count across the
  whole run: 1) effectively never freed during the session.
- World set from server-init on: 300 textures, 33.13 MiB,
  plus the 14.54 MiB that failed.

The renderer already owns a purge for exactly this:
`RE_RegisterImages_LevelLoadEnd` deletes every non-system
image not stamped as used on the current level — but it runs
at CL_FirstSnapshot, i.e. **after** LoadWorld has fought the
resident menu set for the span. The obvious fix — run the
same sweep at level-load begin (`JK_RegisterImages_EarlyPurge`
from `RE_RegisterMedia_LevelLoadBegin`, after the level
counter bumps) — was implemented and gated. It fired exactly
as designed (M5PURGE: dropped 72 images, 21,137,408 level-0
bytes ≈ the full menu set) and it did **not** close the gap:

- Gate twin with purge: MAP REACHED, but **127 TexInit
  failures** (16.69 MiB refused) vs M5B1's 100 (14.54 MiB) —
  a later failure window (tex 2343–2478 vs 2215–2328) and
  more of the world's large textures built, but a worse
  total count. Cumulative OK chains rose to 77.39 MiB
  (431 builds) vs M5B1's 60.13: most purged images are
  re-registered *during* the load (shared menu/world art —
  fonts, effects, item and saber images), so the purge moves
  ~18 MiB of texture creation from the loose menu phase into
  the load's tightest phase. The net simultaneous saving is
  only the pure-menu residue, and the re-registration churn
  costs more than it saves.
- The same gate also convicted a main-heap interaction (the
  TAG_FILESYS death, cured by the workspace resize above).

**Verdict: reverted.** The shipped tree's tr_image.cpp /
tr_model.cpp are byte-identical to upstream again (the
vendored copies remain in the tree, content-equal). The
purge experiment's numbers stay here as the record: the
menu set is not the load's problem — the load's own
simultaneous appetite is. What remains true from the
arithmetic: with the menu set resident (shipped
configuration), the load's simultaneous linear demand is
~62.5 MiB against a 44.87 MiB usable span, and neither a
bigger declaration (commit-capped) nor purge timing closes
it. The levers that can are the renderer projects below.

### Demand-side options NOT taken (scoped for the record)

- **ETC1 compression for RGBA8 world textures** (the GL layer
  has no ETC1 path today): chain storage ÷ ~8. Applied to the
  failing set alone it would cut 14.54 MiB of demand to
  ~1.9 MiB. Costs: an encoder on the upload path (CPU time
  per texture during loads), no alpha in ETC1, and a visible
  quality change. A renderer project; unnecessary once the
  purge lands, and still the largest lever if a future map's
  world set alone outgrows the span.
- **Mip-chain trimming**: saves only the tail fraction (~27%
  of 14.54 ≈ 3.9 MiB) and visibly degrades minification.
  Poor trade.
- **r_picmip 2**: demand ÷ ~4 on the large classes, but a
  global authored-look change — a product decision, not an
  engineering fix; rung 1 deliberately kept picmip at 1.

## Gates

All gates in the isolated azahar-m5 user dir. Infrastructure
notes (they cost this rung more time than the code did):
Azahar 2127 does not honour AZAHAR_USER_DIR — it resolves its
user dir portably (<cwd>/user, else the shared XDG default) —
and a CIA passed as argv only raises a modal "CIA must be
installed before usage" dialog. The working routes, now in
scratch/m5b2/run-gate.sh + install.sh: launch with
cwd=azahar-m5, install with `azahar --install <cia>`, boot the
installed .app. The .3dsx route panics in Azahar's homebrew
loader for both M5B1 and M5B2 binaries (an emulator property,
not a build property — the CIA route is unaffected).

- **Diag soak (M5B2D)**: boot ✓, COMMIT probe (above) ✓,
  MAP REACHED ✓, M5PNG/M5ZARENA instrumentation live ✓,
  clean voluntary exit ✓. The PNG failure did not reproduce
  (emulator reached 124 in-game frames; hardware died at
  ~1,905) — recorded in the conviction section.
- **Twin gate, first attempt (arena 16+8, purge on)**: died
  mid-load on the TAG_FILESYS alloc (main-heap snapshot
  above) — the failure that forced the workspace resize.
- **Twin gate, second attempt (resize in, purge on)**: MAP
  REACHED ✓; 127 TexInit failures — the purge verdict
  (reverted, above).
- **Gate 1A, final configuration (M5B2G: arenas 8+8, purge
  reverted)**: MAP REACHED ✓ (state=7); TexInit failures
  exactly **100** — the M5B1 profile reproduced 1:1, as
  designed for the shipped configuration; zero Z_Malloc
  failures of any tag; zone peak 34,239,151 B (byte-identical
  to M5B1's gate); PNG arena peak payload 1,050,624 B in the
  post-load dump; clean exit. In-game soak in Azahar keeps
  being cut short by a phantom START input at ~76 s of guest
  time (both this rung's long runs; the input log records a
  real START press pair — an emulator-environment artefact,
  most likely the shared UDP input port; the exit is clean
  either way). The deep in-game stretch is therefore
  hardware-first, which the card states.
- **Gate 1B (M5B2GBAD, bad-map probe on the final
  configuration)**: `Can't find map maps/no_such_map_xyz.bsp`
  → MENU REACHED ✓ → EXIT clean ✓.
- **Ship verification (M5B2 itself, installed + booted)**:
  COMMIT 176.7 MiB at boot ✓, MAP REACHED ✓, 100 TexInit
  failures (the expected profile), PNG arena peak
  1,050,624 B ✓, zero Z_Malloc failures — and the rung's
  best soak: the guest was still in-game at **frames=27,290
  (fps 50.3)** when the gate timer killed the emulator (the
  runner's Start key missed its window that once, so this
  log has no EXIT line; the exit ladder on this exact
  configuration is Gate 1A's). 27k frames is 14× the frame
  count at which M5B1 died on hardware — under emulator
  idle-spawn conditions, so the post-load PNG-decode mix is
  thinner than Nate's play will be; the arena's per-decode
  service is what the load-phase dumps establish.

What Azahar proved: the code (arenas, instrumentation,
failure paths, exit ladder, bad-map recovery) and the exact
texture-failure profile to expect. What it cannot prove: the
deep in-game stretch past the M5B1 death point (frames
~1,905+) at hardware speed — that is Nate's run, and the
card asks for the log that settles it.

## Package

- **builds/jka3ds-M5B2.cia** — 2,522,048 B, title
  0x0004000004A4C200, **TMD version parse-back from the
  shipped file: raw 7168 (7.0.0)** ✓ (parser calibrated
  against M5B1 = 5120 and M4-6 = 6144 before use).
- **builds/test-card-m5-2.md** — the payload: install (7.0.0
  installs over 5.0.0/6.0.0; delete-first fallback noted,
  data/saves on SD unaffected), MAP REACHED + a couple of
  minutes in-game past the M5B1 death point, the photo ask
  (eyes verdict still open; this build does not claim the
  texture fix), START exit, send sdmc:/jka/m4boot.log.
- Push paths staged at ~/workspace/repo-push/jk-m5-rung2.paths
  — NOT pushed.
