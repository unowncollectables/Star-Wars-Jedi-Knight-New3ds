# Lane A — Bench forensics: how much of the 540 cycles/weight is the bench?

**Question.** Build 2 on Nate's New 3DS measured, for Kyle (2,920 verts,
4,747 non-zero weight-applications, mean 1.626 w/v): RENDER 3.189 ms,
COLLIDE 3.038 ms, SKEL 0.276 ms per NPC. At 804 MHz that is
**540 cycles per weight-application (RENDER)** and **514 (COLLIDE)**,
vs Round 2's code model of ~50. Host experiments + disassembly of both
the x86 and the actual shipped ARM object, below.

**Headline verdict.** The 10.8× gap is *not* one thing, and the largest
single slice is neither "the bench is badly written" nor "the math is
expensive": it is that this loop shape — ~20 scalar loads and short
dependent `vmla` chains per weight, with a `vcmp`+`vmrs` per slot — is
close to a worst case for the in-order ARM11 VFP11, and the bench
faithfully reproduces the engine's math in exactly that shape.
Restructuring the loop at source level buys only ~1.3× on host and,
judging from the ARM codegen of every variant tried, would buy less
than that on device. Details and the honest residual in §5.

---

## 1. What the device numbers actually decompose into

Per weight-application (wapp = one non-zero vertex×slot), Kyle, NPC=1:

| pass | ms/NPC | cycles/wapp @804 MHz | FP ops/wapp (ARM code) | loads/wapp (ARM code) | cycles per FP op |
|---|---|---|---|---|---|
| RENDER | 3.189 | **540** | ~27 | ~20 | ~20 |
| COLLIDE | 3.038 | **514** | ~15 | ~17 | ~34 |
| SKEL | 0.276 | 4,270 /bone (52 bones) | — | — | — |

**The COLLIDE ratio is the single most diagnostic number in the log.**
COLLIDE does exactly half the floating-point work of RENDER (3 dot3 vs
6 dot3 per weight, `skin_core.h:146-165` vs `:118-141`) yet costs 95%
as much on device. A flop-bound loop cannot do that; a load/latency/
overhead-bound loop does it naturally, because COLLIDE pays almost the
same per-slot fixed costs as RENDER (see §3). On host (OoO x86) the
ratio is 0.62× — much closer to the flop ratio — because the host core
hides the loads and latencies that the in-order ARM11 cannot.

Device-log hygiene is excellent, incidentally: per-NPC totals are
identical to 3 decimals across NPCS=1/4/6/8 (6.503/6.493/6.528/6.513),
and the device CHECKSUM (`-342476344.0000`) matches the host pre-measure
exactly — the device ran the same math on the same data, unthrottled
and un-noised. Whatever is slow, it is slow *deterministically*.

## 2. Catalogue: per-vertex/per-weight costs that are harness artefacts

Citations are to `phase1/skinbench/source/`.

### 2.1 The skin loops (`skin_core.h:118-165`)

1. **pos/nrm reloaded from memory for every slot.** The inner loop
   indexes `v->pos[0..2]` / `v->nrm[0..2]` inside the slot loop
   (`skin_core.h:128-133`, `:154-156`). The source gives the compiler no
   reason to keep them in registers across slots, and on ARM it doesn't
   (§3): 6 `vldr` per active slot that a hoisted version pays once per
   vertex. Real cost is modest (they are L1-hot, same 44-byte record)
   but on an in-order core every load is a load-use stall opportunity.
2. **The bone matrix is gathered as 12 individual scalar loads.**
   `bones + v->bone[s] * 12` (`skin_core.h:127`, `:153`) — the index
   arithmetic itself is cheap on ARM (compiler emits `bone + bone<<1`,
   then `<<4`, i.e. ×48 bytes in 2 adds), but the 12 matrix floats are
   loaded one `vldr` at a time in every variant I compiled (§3). No
   `vldmia` block load is ever emitted by this toolchain for this code
   shape — I verified a `memcpy(m, …, 48)` local-array variant too; it
   still lowers to 22 scalar `vldr`. Getting block loads requires
   intrinsics/asm or a palette layout change, not source tidying.
3. **`w == 0.0f` branch per slot, implemented as `vcmp` + `vmrs`.**
   `skin_core.h:126` / `:152`. All 4 slots are visited for every vertex;
   with mean 1.626 weights, **2.374 of every 4 slot visits are pure
   overhead** (weight load, compare, FPSCR→APSR transfer, loop
   bookkeeping ≈ 7 instructions). On VFP11 the `vmrs` after `vcmp` is
   the nasty part: reading FPSCR forces the VFP pipeline to drain its
   scoreboard, serialising whatever FP work is in flight — paid 4× per
   vertex, including for slots that do no work. (Data property that
   makes this fixable: in the extracted data, non-zero weights are
   *always* the leading slots and zeros trail — verified over both
   models, 0 violations — and zero-weight slots carry bone index 0 in
   6,933/6,933 Kyle cases. So `break` instead of `continue`, or a
   per-vertex count dispatch, is legitimate for this data.)
4. **44-byte AoS stride** (`skin_core.h:38-43`: pos 12 B + nrm 12 B +
   weight 16 B + bone 4 B = 44 B, no padding). Consequences: every
   vertex record straddles cache lines irregularly; weights and bone
   indices sit 24–44 bytes into the record, so a slot visit touches
   bytes spread across the whole record; the vertex stream is 128 KB
   for Kyle — far beyond the 32 KB L1D, so vertices stream from L2
   (the palette, 52×48 B = 2.5 KB, *does* stay L1-resident). This is a
   layout the real engine shares (Ghoul2's own vertex layout is also
   AoS), so it is only partly a "bench artefact" — but the bench pays
   it with zero mitigation (no prefetch, no reordering).
5. **Serial accumulator dependency chains.** `px += w*(…)`, etc.
   (`skin_core.h:128-133`) — six accumulators, each a dependent `vmla`
   chain across slots, and within a slot each dot3 is a dependent
   mul→mla→mla chain. This *is* the engine's math, but its cost on
   VFP11 is latency, not throughput: published VFP11 figures put
   single-precision multiply latency ≈5 cycles and FMAC ≈6–7, with no
   forwarding shortcut for a dependent accumulate. The compiler
   partially rescues this (it factors the `w` multiply out of the dots
   and finishes with one `vmla` per accumulator — the ARM body has
   6 `vmul` + 18 `vmla` + ~3 `vadd` ≈ 27 FP ops per active slot, close
   to the information-theoretic minimum for scalar code), but the
   serial depth per slot is still ~4 chained FP ops per output.
6. **Sink chain.** `sink += px + nz` per vertex (`skin_core.h:137`,
   `:160`) creates a loop-carried FP dependency across *vertices* —
   one `vadd` deep, cheap, but it does prevent any cross-vertex
   overlap on an in-order core. Minor.
7. **Whole-model, whole-frame work definition (representativeness, not
   codegen).** The bench skins every vertex of every surface, LOD 0,
   every pass, and runs COLLIDE over the whole model per NPC per frame.
   The real engine culls surfaces and only re-transforms what traces
   touch. That inflates the *frame* numbers, not the per-wapp numbers
   this lane was asked to explain — flagged so nobody quotes 6.5 ms as
   "the engine's bill" without the culling caveat.

### 2.2 SKEL is mostly harness fiction (`skin_core.h:49-104`)

`sk_compose_palette` is timed as SKEL (0.276 ms/NPC = ~4,270
cycles/bone), and most of that is the *pose generator*, not palette
composition:

- `sk_local_quats` (`skin_core.h:56-72`) runs an 8-step LCG per bone
  and normalises two quaternions with **2 `sqrtf` calls and 8 float
  divides per bone**; the compose then adds a third `sqrtf`
  (`skin_core.h:91`) and 4 more divides for the nlerp normalise. In the
  shipped object these are literal `bl sqrtf` libm calls (3 per bone,
  156 per palette) plus 12 `vdiv` per bone. VFP `vdiv`/`vsqrt` are
  the slowest instructions on VFP11 (mid-teens of cycles, unpipelined),
  and a libm `sqrtf` call costs far more.
- The engine's real per-bone work — decompress a packed quaternion,
  lerp, quat→3×4, parent multiply (the multiply part *is* faithfully
  here, `skin_core.h:98-104`, 36 mul + 27 add) — has no LCG, at most
  one normalisation, and no per-bone libm calls. **SKEL overstates the
  engine's palette compose by an estimated 3–10×.** It is only
  0.28 ms of the 6.5 ms total, so this does not move the headline, but
  SKEL should not be quoted as an engine cost.
- The fixed shallow parent tree (`sk_parent`, `skin_core.h:76-79`) is
  cost-neutral (one parent multiply per bone regardless of shape) —
  that part is representative.

### 2.3 Timing methodology (`bench_run.h`, `main.c`)

Mostly sound; the artefacts are small:

- **Clock source:** `main.c:66` — `now_ms_d` returns
  `(double)osGetTime()`, i.e. whole-millisecond resolution. Sections
  run `reps × npcs` passes (`bench_run.h:26-31` targets ~2.4 M
  vertex-passes, clamped [50, 4000]); the Kyle NPC=1 RENDER section is
  821 reps ≈ 2.6 s of wall time, so 1 ms quantisation is ~0.04%.
  Negligible.
- **Is 804 MHz actually in force?** `main.c` never calls
  `osSetSpeedupEnable`. The 804 MHz + L2 come from the CIA exheader:
  `jka-178.rsf:87-88` (`CpuSpeed: 804MHz`, `EnableL2Cache: true`). The
  test card designates the CIA as the verdict build, and Build 1's log
  proved the same exheader's 178 MB memory mode *was* in force
  (APPMEMALLOC matched), which is strong circumstantial evidence the
  whole profile — clock included — applied to Build 2. Two caveats:
  (a) the log line `rsf-SystemModeExt=178MB` is a hardcoded string
  (`main.c:105`-area log call), not a runtime verification; (b) had the
  `.3dsx` been run instead, nothing in the code guarantees 804 MHz.
  This matters because it is the one alternative explanation that
  reconciles *everything*: at 268 MHz the same log would be
  180 cycles/wapp, right in the latency-model range of §5. A Build-3
  line that calibrates `osGetTime` against `svcGetSystemTick`
  (268,111,856 ticks/s is fixed; ticks-per-ms reveals the *timer*, not
  the core clock — better: time a fixed-count dependent-`vmla` loop
  whose cycle cost is known) would close this permanently. I rate
  "clock was 804" likely-but-unproven.
- **Per-rep overhead inside timed sections:** essentially zero. The
  timed loops (`bench_run.h:70-92`) contain only the skin calls and a
  float `sink +=`; all logging does `fopen`/`fprintf`/`fclose` plus
  `gfxFlushBuffers`/`gfxSwapBuffers` per line (`main.c:46-60`) but
  strictly *outside* the timed sections. The `__aeabi_ul2d` + double
  divide visible in the disassembly happen after `t1` is taken.
- **malloc behaviour:** palette and output buffers are allocated once,
  outside timing (`bench_run.h:38, 50-51`), grown only when a bigger
  model arrives; vertex arrays are allocated at parse time
  (`benchdata.h`). No allocation inside any timed loop. The 32 MiB app
  heap (`main.c`, `__ctru_heap_size`) is ample; no paging/GC effects
  exist on this platform anyway.
- **Warm-up:** one untimed palette compose precedes the SKEL section
  (`bench_run.h:67`); RENDER/COLLIDE sections have no dedicated
  warm-up, but at 821+ reps the first cold pass is amortised to
  nothing. The caches are in steady state for ~100% of every section —
  which also means the bench measures the *cache-friendliest* version
  of this work (same NPC skinned `reps` times back-to-back; a real
  frame interleaves AI, render state, other models).

## 3. Disassembly: what the compilers actually emitted

### 3.1 ARM (the shipped code)

I disassembled the shipped object
`phase1/skinbench/build/main.o` (GCC devkitARM 16.1.0, the exact
Makefile flags: `-O2 -march=armv6k -mtune=mpcore -mfloat-abi=hard`,
no `-mfpu`, no `-ffast-math`) and confirmed a standalone compile of
`skin_core.h` with the same flags produces the same loop. Readelf on
my object: `Tag_FP_arch: VFPv2`, `Tag_ABI_FP_denormal: Needed` — i.e.
`-mfpu=auto` resolves to plain VFPv2 (the only FPU an ARM11 MPCore
has) and full IEEE denormal support is compiled in.

RENDER inner loop (per slot iteration, from `main.o`):

- **~54 instructions per slot iteration**, of which **~27 are FP**
  (6 `vmul`, 18 `vmla`, ~3 `vadd`) and **~20 are loads** (1 weight via
  `vldmia {s9}`, 1 `ldrb` bone index, 6 pos/nrm `vldr`, **12 matrix
  `vldr`**), plus `vcmp`+`vmrs`+`beq`, pointer bumps and the loop
  compare. The slot loop is pointer-chasing: it walks the weight array
  with a post-incrementing `vldmia` and the bone array with a byte
  pointer, terminating on pointer equality — elegant, but it makes the
  4 iterations strictly serial in addressing.
- Accumulators *are* kept in VFP registers across the whole vertex
  (s0–s7 region), and there are **no spills inside the vertex loop** —
  the stack traffic in `br_run` is all in the outer NPC/rep loops.
  This is not a spill story.
- The compiler *did* factor the weight multiply out of the six dots
  (one final `vmla` per accumulator). Source-level flop count and
  emitted flop count agree; nobody is doing 2× the math.
- COLLIDE inner loop: **~37 instructions per slot**, 15 FP
  (3 `vmul`, 9 `vmla`, 3 `vadd`), **17 loads** (3 pos reloads, 12
  matrix, weight, bone). Load:FP ratio is *worse* than RENDER's —
  exactly why COLLIDE ≈ RENDER on device.

Dynamic instruction budget per wapp, RENDER: 1.626 active slots × 54
+ 2.374 skipped slots × ~7 + ~20 per-vertex fixed (init, 6 stores,
sink, loop) ≈ **125 instructions/vertex ≈ 77/wapp**. Even at a perfect
1 IPC with zero stalls, the emitted code cannot run below ~77
cycles/wapp; the Round-2 model's ~50 implicitly assumed a much leaner
instruction stream (and/or vectorisation the ARM11 doesn't have).

### 3.2 x86-64 host (-O2, the pre-measure configuration)

GCC 13 auto-vectorises the dots with SSE packed ops (`mulps`/`addps`
with a shuffle tree to broadcast pos/nrm) even without `-ffast-math`.
The per-slot gather (12 scalar loads + shuffles to build vectors) is
the visible cost centre. Host codegen is therefore *not* a scalar
proxy for the ARM code — one more reason host absolute numbers must
not be extrapolated to device (see §4 method note).

### 3.3 Variant codegen on ARM

Compiling the restructured variants (§4d) for ARM with device flags:
`render_opt` (hoisted, `__restrict`, unrolled) emits the *same* FP core
per slot (72 `vmla` + 24 `vmul` statically = 4 unrolled copies of
18+6), the same 12 scalar matrix loads per slot, and still 4×
`vcmp`+`vmrs`. Its only structural savings: pos/nrm loaded once per
vertex instead of per active slot (≈4 fewer loads/vertex ≈
2.4/wapp) and no slot-loop pointer chase. The `memcpy`-local variant
(§2.1.2) likewise keeps scalar loads. **Conclusion: with this
toolchain, source restructuring does not change the ARM instruction
mix that matters.** The levers that would — `vldmia` palette loads,
removing the per-slot `vmrs`, processing the 47.6% single-weight
vertices (1,390/2,920 Kyle verts) on a dedicated fast path — need
intrinsics/asm or a data-layout change, not tidier C.

## 4. Host experiments

**Method.** Same `benchdata.bin` (from `builds/`, Kyle + Reborn) for
every run. Two instruments: (i) the stock `host_bench.c`/`br_run.h`
end-to-end, timed with `clock_gettime(CLOCK_MONOTONIC)` exactly as
shipped; (ii) a variant driver timing each skin function in isolation
with `__rdtscp`, min of 3 trials × 1,000 reps, TSC calibrated against
`CLOCK_MONOTONIC` at 1.397 GHz. **Caveat:** this VM is a shared,
throttled vCPU (Xeon Platinum 8321HC @ 1.40 GHz); rdtsc/wall time
includes steal, so absolute host cycles are inflated and run-to-run
spread is ±30%. Ratios within a run and the *pattern* across variants
are the evidence; absolutes are order-of-magnitude. All variant
outputs were verified element-for-element against the original
implementations (0 mismatches on every variant, both models).

### 4.1 Stock bench, br_run level (Kyle, NPC=1, ms/frame)

| build | SKEL | RENDER | COLLIDE | TOTAL | RENDER cyc/wapp* |
|---|---|---|---|---|---|
| (a) `-O2 -fno-fast-math` (as shipped) | 0.089 | 0.499 | 0.346 | 0.933 | ~147 |
| (c) `-O3 -ffast-math` | 0.010 | 0.254 | 0.234 | 0.497 | ~75 |

\* at calibrated 1.397 GHz; single-shot wall timing, steal-inflated —
compare with the rdtsc-min figures below. (b) `-O3` without fast-math
was run at the variant-driver level (§4.2); at br_run level it sits
between these, fast-math is the bigger of the two steps on host,
mostly via SKEL's `sqrtf` inlining and reassociation in the skin
loops.) The original `host-premeasure.log` numbers (RENDER 0.487 ms)
match my (a) run (0.499 ms) — and its wild per-NPC-count noise
(e.g. Kyle COLLIDE 5.314 ms at NPCS=6 vs 4.207 at NPCS=8; Reborn
COLLIDE 8.955 ms at NPCS=8 vs 1.068 at NPCS=6) confirms that log is
single-shot wall time on a noisy machine: order-of-magnitude only.

### 4.2 Variant driver (cycles per weight-application, Kyle; rdtsc min-of-3)

| variant | -O2 | -O3 | -O3 -ffast-math | -O3 -ffast-math -march=native |
|---|---|---|---|---|
| RENDER orig | 87.3 | 86.7 | 81.8 | 58.4 |
| RENDER opt (d) | **68.0** | 88.8 | 89.0 | 61.3 |
| RENDER branchless (e1) | 197.8 | 176.5 | 174.3 | 179.1 |
| RENDER count-dispatch (e2) | 93.1 | 85.4 | 88.4 | 109.3 |
| RENDER SoA (e3) | 116.4 | 91.9 | 110.3 | 63.6 |
| COLLIDE orig | 53.8 | 58.2 | 56.4 | 55.6 |
| COLLIDE opt (d) | 61.1 | 61.2 | **37.9** | **37.3** |
| COLLIDE branchless (e1) | 127.5 | 117.1 | 122.6 | 116.5 |
| COLLIDE SoA (e3) | 62.4 | 90.1 | 65.9 | 55.3 |

Reading, with the noise caveat applied:

- **(d) restructured** (hoist pos/nrm, `__restrict`, unrolled slots):
  the only variant that ever wins, and only sometimes — 87→68 at -O2
  for RENDER (1.28×), 56→38 for COLLIDE under fast-math (1.5×).
  Elsewhere it's inside noise of orig. Call it **~1.0–1.3× on host**.
- **(e1) branchless** is a clear *loss* everywhere: per *processed*
  slot it costs the same as the branched version (~80 cyc), but it
  processes 4 slots/vertex instead of 1.626 — the `w==0` branch was
  never the host's problem (it's perfectly predicted: actives lead,
  zeros trail). On ARM the calculus differs only via the `vmrs`
  drain; it cannot repay 2.46× the loads and flops.
- **(e2) count-dispatch** and **(e3) SoA**: no host win (noise or
  worse). SoA's host loss is an x86 artefact (it defeats GCC's SSE
  packing); it says little about ARM, where SoA's benefit would be
  streaming pos/nrm without the 44 B stride — but §3.3 says the ARM
  bottleneck is per-slot loads/latency, which SoA does not reduce
  (weights/bones still gather per slot).
- Nothing on host gets RENDER below ~58 cyc/wapp. Even a wide OoO
  core with SSE pays ~60–90 for this gather-heavy shape; the ~50-cycle
  Round-2 model was, if anything, *optimistic for the math itself*,
  not pessimistic.

## 5. Verdict: decomposing the 540

Per weight-application, RENDER, Kyle (device 540 cycles vs model ~50):

| component | est. cycles/wapp | basis |
|---|---|---|
| (0) The math, ideally scheduled | ~50 | Round-2 model; corroborated by host floor (~58 native) |
| (i) Harness codegen / loop structure | **+30 to +90** | 77 insns/wapp emitted vs ~30 ideal (§3.1); host restructure gain only 1.0–1.3× (§4.2); ARM variant codegen barely changes (§3.3). Fixable slice is real but small. |
| (ii) Genuine scalar-VFP latency/issue cost of *this exact loop shape* on in-order VFP11 | **+150 to +250** | ~27 FP ops/wapp in ~4-deep dependent chains at 5–7-cycle latency; 20 load-use pairs/wapp at ~4-cycle VFP load latency; 4× `vmrs` scoreboard drains per vertex; single VFP issue port shared by arithmetic *and* loads/stores. The real engine, running this same scalar form, pays this too. |
| (iii) Memory streaming | **+20 to +60** | 128 KB vertex stream from L2 (32 KB L1D), ~2 lines/vertex at 44 B stride, output write-allocate; palette is L1-resident and *not* a factor. In-order core hides little of the L2 latency. |
| **Residual I cannot account for** | **~+100 to +200** | See below. |

**The residual is the honest part of this report.** Static analysis
plus host experiments explain 540 down to roughly 250–390, not all the
way. The candidates for the remainder, in order of my suspicion:

1. **VFP11-on-MPCore throughput is worse than the nominal latencies**
   for this mix — every one of the ~47 VFP instructions per wapp
   (FP + loads + stores) issues through one unpipelined-feeling port,
   and the 3DS's scalar VFP is notorious in homebrew lore for exactly
   this. If the effective average is ~8–10 cycles per VFP instruction
   under this dependency pattern, the whole gap closes. Host
   experiments *cannot* see this component at all.
2. **`vmrs` drain cost** at the high end of its range, ×4/vertex.
3. **The clock caveat of §2.3** — if the core were at 268 MHz despite
   the RSF, the measured figure is 180 cycles/wapp and components
   (0)+(i)+(ii)+(iii) explain it completely with nothing left over.
   Evidence says CIA+RSF applied (Build 1's memory-mode proof), so I
   do *not* believe this is the explanation — but it is the only one
   that would make the residual vanish, and it is cheap to eliminate
   definitively in Build 3.

**Bugs found: none that change the numbers.** No wrong work is
counted (checksums match host↔device exactly; reps arithmetic checks
against the log; SKEL/RENDER/COLLIDE all divide reps correctly for
per-frame values); no non-skin work sits inside a timed section; no
malloc, logging, or SD I/O inside the loops. The two genuine
*misrepresentations* (not bugs) are SKEL's LCG+`sqrtf` pose generator
(§2.2, overstates engine palette compose ~3–10×, but only 4% of the
total) and the whole-model/no-culling work definition (§2.1.7, inflates
frame totals, not per-wapp costs).

**Bottom line for the audit:** of the 10.8× gap between the device
measurement and the ~50-cycle model, roughly **1.3× is bench codegen
you could restructure away** (and even that needs intrinsics/asm on
ARM to actually land), roughly **3–5× is the genuine price of doing
this math as scalar VFP on an in-order ARM11** — dependent chains,
scalar gathers, per-slot FPSCR reads — which the real engine pays in
full if it skins in this form, roughly **1.1–1.2× is memory
streaming**, and a **~1.5–2× residual** sits in VFP11 real-world
throughput (with a small, explicitly-flagged chance it is a clock
that was never actually 804). The model's error was assuming the
ARM11 VFP behaves like a small modern core; the bench's error is
mostly that it *agrees to* — it measures the naive scalar form
honestly, and the naive scalar form is what is slow. The follow-up
that would settle the residual is a Build-3 on-device microbench:
(a) a dependent-`vmla`-chain loop and an independent-`vmla` loop
(pure VFP latency/throughput calibration), (b) the same skin loop
with the palette matrix block-loaded and pos/nrm hoisted via
intrinsics, (c) a tick-based clock calibration line in the log.

---

### Appendix: data facts used above (measured from `builds/benchdata.bin`)

- Kyle: 2,920 verts, 4,747 non-zero wapps (mean 1.6257); weight-count
  histogram {1: 1,390, 2: 1,278, 3: 207, 4: 45} — 47.6% single-weight.
- Reborn: 2,318 verts, 4,182 wapps (mean 1.8041); {1: 882, 2: 1,054,
  3: 336, 4: 46}.
- Non-zero weights always occupy the leading slots (zeros trail):
  0 violations, both models. Zero-weight slots carry bone 0 in
  6,933/6,933 (Kyle) and 5,084/5,090 (Reborn) cases.
- Host variant outputs verified identical (within 1% rel. tolerance,
  0 mismatches) to the original implementations for every variant,
  both models, both passes.
- Host environment: Xeon Platinum 8321HC @ 1.40 GHz (shared vCPU,
  TSC calibrated 1.397 GHz), GCC 13.3; ARM objects: devkitARM GCC
  16.1.0, exact device Makefile flags. No bench source was modified;
  all experiments ran from copies in `/tmp`.
