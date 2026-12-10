# M5B31 — LANE 1: VRAM BUDGET AUDIT (from the M5B30 hardware run)

**Sources:** `~/workspace/user/files/m5b30.log` (7,507 lines, the SD log — all
texture/heap evidence lives here) and `~/workspace/user/files/m5b30-witness.log`
(5,298 lines — checked in full: it carries only W31 net/ring telemetry,
`W31LIVE/W31RING/W31HEAD/W31NET`; **zero** texture, VRAM or heap lines, so it
contributes nothing to this audit). Code read to interpret the census
vocabulary: `phase2/gl-layer/src/gl_texture.c`, `gl_core.c`,
`phase2/m4/code/qcommon/z_memman_pc.cpp`. No build code edited.

**Build under audit:** M5B30, `JKA3DS tag=M5B30 rsf-SystemModeExt=178MB`,
log line 1. Run outcome: `M5 MAP REACHED state=7 frames=502` (log line 7269),
zero Z_Malloc failures, and the texture wall this lane prices.

---

## 0. The headline correction: there are two memories, and the wall is not in VRAM

The brief calls this a "VRAM budget" audit. The code and the log agree that
the texture wall does **not** live in the PICA200's dedicated VRAM:

- Dedicated VRAM is the 6 MiB window `0x1F000000..0x1F600000`
  (`gl_texture.c:397`, `jkaPtrIsVRAM`). The VRAM texture route was **removed**
  after hardware-verdict-m4-6 (VRAM-destination uploads landed zeros):
  `gl_texture.c` texBuild, non-mipmap branch — *"M5 combined build: LINEAR
  destination, unconditionally."* Every texture in the M5B30 log — all 335
  successful creations — reads `storage=linear` or `storage=linear-mipmap`
  with data pointers inside `0x14000000..0x17000000`.
- `C3D_TexInit` / `C3D_TexInitMipmap` (citro3d) therefore allocate from the
  **linear heap** (FCRAM), and every `C3D_TexInit … failed` line in the log is
  a **linear-heap exhaustion** event, not a VRAM event.
- Dedicated VRAM's only tenants are the two citro3d render targets created in
  `gl_core.c:348,357` (see §2). They never fail and never compete with
  textures.

So the budget that matters is the **48 MiB linear heap**, and it is shared
with engine arenas that have nothing to do with graphics. That sharing — not
texture demand alone — is what kills the textures.

---

## 1. The real ceiling: the linear heap, as configured

Log lines 4–5:

```
APPMEMALLOC limit = 186646528 bytes (178.0 MiB) verdict = MATCHES 178MB PROFILE
COMMIT current = 185876480 bytes (177.3 MiB) at boot (pre-client); heaps declared main=96 MiB linear=48 MiB
```

- Linear heap total: **50,331,648 B (48 MiB)**. Every `linearSpaceFree()`
  receipt in the log is consistent with this total (boot ladder §3 sums
  exactly).
- Main (process/libc) heap: 96 MiB declared; `M5ZMALLINFO arena=66793472` at
  the load boundary (log line 1417). Main-heap tenants (hunk arena
  13,631,488 B, BIGSLOT 12,582,912 B, FSSLOT 5,242,880 B, workspace/PNG
  arenas 5,242,880 B each, BSPSLOT claim-sized 8,388,608 B, PARACHUTE
  3,145,728 B) are **not** linear consumers and are listed here only to keep
  them out of the linear ledger. (BSPSLOT's carve is `malloc` —
  `z_memman_pc.cpp` `JKBSPSlot_EnsureBacking` — confirmed by arithmetic:
  at its carve moment, log line 1486, linear free was 768 B + a main-heap
  parachute release, nowhere near the 8,388,608 B taken.)

---

## 2. Dedicated VRAM (6 MiB) — small, fixed, not the problem

Code-derived (`gl_core.c:262-263,348,357`); citro3d render targets allocate
in VRAM. The log carries no VRAM receipts, so these are exact format
arithmetic, not log measurements:

| Tenant | Owner | Size |
|---|---|---|
| Top render target, colour 400×240 RGBA8 | `jkaTarget`, GL layer | 384,000 B |
| Top render target, depth24_stencil8 400×240 ×4 B | `jkaTarget` | 384,000 B |
| Bottom render target, colour 320×240 RGBA8 | `jkaBottomTarget` (the JKBTM bottom panel renders here) | 307,200 B |
| Bottom render target, depth24_stencil8 320×240 ×4 B | `jkaBottomTarget` | 307,200 B |
| **Total render targets** | | **1,382,400 B of 6,291,456 B VRAM (22.0%)** |

The bottom-panel texture the brief asks about does not exist as a texture:
JKBTM (`JKBTM init ok surface=320x240 atlas=builtin5x7`, log line 15) draws
into the bottom render target above (`btmDraws=469 btmTransfers=469` in the
final frame census); its atlas is a compiled-in 5×7 font, no allocation.
Display framebuffers (libctru `gfxInitDefault`, `m2/source/main.cpp:698`)
also live in VRAM but are not sized anywhere in the log; even at
RGBA8 double-buffered stereo they are ≈2.15 MB, leaving VRAM with megabytes
of headroom. **No budget move in this lane touches VRAM.**

---

## 3. The linear heap ledger — boot (all figures are log receipts)

Pre-carve residents, measured as one number by the first carve receipt:
50,331,648 − 43,869,184 = **6,462,464 B already used** before zone init.
Itemised from code (the log does not split this):

| Resident | Source | Bytes |
|---|---|---|
| C3D command buffer | `C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)` = 0x40000, `gl_core.c:345` | 262,144 |
| Vertex ring buffer | 65,536 verts × 44 B (`JkaVertex`), `gl_core.c:382` | 2,883,584 |
| Index ring buffer | 65,536 × u16, `gl_core.c:386` | 131,072 |
| Texture staging pool | `JKA_STAGE_POOL_BYTES`, reserved at first upload (log line 30) | 1,048,576 |
| Texture 1 (boot/menu 512×256 RGBA8) | log lines 28–31, data=0x144a9c00 | 524,288 |
| **Unattributed remainder** | (citro3d/libctru internals + per-alloc alignment; no log line itemises it) | **1,612,800** |
| **Subtotal** | | **6,462,464** |

The three eager linear carves, log lines 39–41 (the descending ladder):

```
ENG M5B19 MAPGLA init OK backing=11534336 (linear heap, free before=43869184 after=32334848)
ENG M5B19 IMAGESLOT init OK backing=8388608 (linear heap, free before=32334848 after=23946240)
ENG M5B19 MUSIC arena init OK backing=12582912 (linear heap, free before=23946240 after=11363328)
```

| Carve | Owner / purpose | Bytes | State at the load-boundary census (log lines 1468–1474) |
|---|---|---|---|
| MAPGLA 11,534,336 | per-map humanoid GLA slot (single-holder) | 11,534,336 | `state=free held=0 serves=0` — **never served before the load** |
| IMAGESLOT 8,388,608 | image-file read slot | 8,388,608 | `state=free held=0 serves=19 peakpayload=4194304` — half its backing never used |
| MUSIC arena 12,582,912 | TAG_SND_DYNAMICMUSIC arena | 12,582,912 | `livepayload=0 peakpayload=0` — **zero bytes ever served before the load** |
| **Carves total** | | **32,505,856** | |

**Free after boot carves: 11,363,328 B** — the entire linear budget the menu,
creation screens and every texture of the run's first phase must live in.

---

## 4. The failure window — peak state (menu → early load)

- Menu/creation-phase texture creations: **66 textures, 11.32 MiB**
  (sum of `storage=` allocation sizes, log lines <1490). Together with the
  boot texture they are the *"creation texture set resident"* the SNDSLOT
  design note in `z_memman_pc.cpp` names.
- The wall is hit inside the menu phase: first failure at log line 636,
  `texture 2106: C3D_TexInit 512x512 failed`, followed immediately by the
  first FAILEDCOPY receipt (line 637).
- **Peak / at-boundary state, log line 1478: `M5B19 LINEAR free=768`.**
  Used = 50,330,880 of 50,331,648 B — the linear heap is **99.998% full**
  at the creation→load boundary (09:33:17). It is still exactly 768 at
  09:35:27 (log line 3448, `SNDSLOT carve deferred (linear free=768,
  attempt 1)`) — net linear change across the load's first two minutes is
  zero, because every allocation in the burst failed.
- The failure burst runs log lines 636–4230 and spans both phases: the
  menu/creation tail and the load's image-registration burst (yavin1
  shaders/images registering against a heap still holding the creation
  set). Last failure: log line 4230, `texture 2496: C3D_TexInitMipmap
  256x128 failed`.

### What failed, priced three ways

Counted from the log: **605 failed TexInit lines** (232 ETC first-attempt
notices + 373 final-attempt failures) covering **373 unique texture ids**
whose final build failed and which were never successfully created
(B29's census, quoted in the brief, was 388 failed / 246 with no home;
B30's own count is 373 — same wall, slightly different population).
Split by phase of final attempt: **47 in the menu phase, 326 in the load
burst.**

| Pricing of the 373 failed textures | Bytes | MiB |
|---|---|---|
| As attempted (RGBA8 chains for mipmap class, RGBA8 single-level) | 66,776,364 | 63.68 |
| Mipmap class at ETC1 (1/8) + single-level class at RGBA8 | 22,555,697 | 21.51 |
| Mipmap class alone at ETC1 / at ETC1A4 | 6,316,672 / 12,633,344 | 6.02 / 12.05 |
| Single-level class alone at RGBA8 | 16,243,712 | 15.49 |

**But price is not what killed them — timing is.** The size histogram of
the 373 (RGBA8-priced): 58 needed ≤16 KiB, 154 needed ≤64 KiB, 64 needed
≤256 KiB, 93 needed ≤1 MiB, only 4 needed >1 MiB. Textures as small as
32×32 (4,096 B RGBA8; log lines 1734–1735, tex 2182) failed. The ETC
first attempt failed for the same textures (e.g. tex 2496: ETC fail at
line 4229, RGBA8 fail at 4230) — with 768 B free, *no* encoding fits.
Conversely the moment space returned, a 32-byte ETC1 texture succeeded
(tex 2497, log line 4239). **During the burst the binding constraint was
free bytes = 768, full stop.**

Collateral: FAILEDCOPY (M5B25) freed the retained CPU copies of 353 failed
textures — final receipt log line 4037: `FAILEDCOPY freed=353
bytes=43350528`. That is 43,350,528 B of **main-heap** relief, not linear;
its budget meaning is that failed textures keep no CPU copy, so they
cannot be retried later without a full image reload — they draw white /
noise for the rest of the run (the hardware verdict's white world).

---

## 5. The release nobody itemised — and the at-map-entry state

Between log line 4230 (last failure) and line 6364, linear free recovers
from 768 to **41,967,488 B**:

```
ENG M5B30 SNDSLOT init OK backing=25165824 (linear heap, free before=41967488 after=16801664, attempt 43)   (line 6364)
ENG M5B19 BSPSLOT backing returned to the pool (8388608 bytes)                                          (line 6654, main heap)
ENG M5B19 LINEAR free=11734528                                                                             (line 7354, at MAP REACHED)
```

41,966,720 B returned with **no release line in the log**. Address evidence
for what happened: pre-release textures occupy only 0x16400000–0x17000000
(the top ~12 MiB, above the carves); post-release creations (266 textures,
13,678,880 B) densely reuse the whole span including the boot-carve region
0x14529c00–0x16529c00 (193 of them) and the heap base 0x14000000 (tex 2498,
line 4246). The B29-era design note in `z_memman_pc.cpp` (SNDSLOT block)
independently describes this exact arc: *"squeezed at LOAD STARTED (LINEAR
free=768, the creation texture set resident) and roomy in game … the
creation set released"*. The creation/menu texture set's release accounts
for 11,870,912 B of the recovery (69 measured allocations); the remaining
≈30 MB is not itemised by any B30 receipt — arithmetically it requires
that carve-region space also cycled, and no code path I read
(`JKArena_ReleaseBacking` touches the workspace arena only, and that is
main heap; MAPGLA's backing "is never freed") explains it. **This is an
evidence gap, flagged for M5B31 instrumentation (§7, move 6), not a number
I will invent.**

### At MAP REACHED (log lines 7269, 7338–7357)

- **`LINEAR free=11734528` (11.19 MiB)** — the honest free figure at map
  entry, from the build's own receipt.
- SNDSLOT: carved 25,165,824 B at line 6364, but at map entry
  `live=5842932 peak=5842932 serves=24 fallbacks=42` — **19,322,892 B of
  the carve is idle** while the zone table (line 7305ff) shows
  SND_RAWDATA live at 20,244,282 B, most of it riding the main heap via
  the 42 fallbacks. The 24 MiB carve (sized from B29's census:
  16,638,522 live + 3,578,112 fatal request) is mostly empty in B30
  because B30's load arc routed differently.
- MUSIC arena at map entry: size=12,582,912, livepayload=5,270,751
  (the yavin1 dynamic-music set, serves at lines 7200–7216) plus the
  cinematic request `WSMUSIC workspace request size=7158538 served from
  the music arena (live=12429289 largest=153352)` (line 7264) — the arena
  earns its keep only from this point on; it was dead weight for the
  entire failure window.
- Cinematic graphics at map entry ride the ordinary paths, no separate
  pool: `music/cinematic_1.mp3` 1,050,025 B via FSSLOT (line 7260),
  `menu/video/tc_english.tga` 4,194,349 B via FSSLOT (line 7250) →
  texture 2767 (128×512 RGBA8, 262,144 B linear, line ~7255).
- Post-release texture population: 266 creations, 13,678,880 B gross —
  by format: ETC1 159 textures / 6.61 MiB, ETC1A4 43 / 3.11 MiB,
  RGBA8 76 / 7.73 MiB, RGB565 51 / 3.92 MiB, RGBA4 6 / 3.00 MiB (whole-run
  figures; largest single allocation in the run is 698,880 B, tex 2755
  512×256 RGBA8 mipmap chain, line 7064). Whole-run creations: 335
  textures, 25,549,792 B gross. Only 2 RGBA8 mipmapped creations
  (1,048,320 B) are ETC escapes/exemptions — the ETC policy is working;
  it simply never got space during the burst.
- COPY RELEASE at MAP REACHED (line 7357): `copies released=204 bytes
  returned=52144896` — main-heap CPU copies of *successful* textures,
  again not linear.

---

## 6. Conclusions the brief asked for

**Single largest reclaimable VRAM consumer:** there is none in VRAM
(§2 — 22% used, no failures). In the memory that actually walls, the
single largest reclaimable consumer **during the failure window** is the
**MUSIC arena: 12,582,912 B carved eagerly at boot, `livepayload=0
peakpayload=0` at the boundary census, first serve at log line 7200 —
after every one of the 373 failures.** The single largest reclaimable
consumer **at map entry** is the SNDSLOT carve: 25,165,824 B held,
5,842,932 B live, **19,322,892 B idle**.

**Honest free-VRAM figure at map entry:** VRAM — no receipt exists; by
format arithmetic ≥3.9 MiB of the 6 MiB is untouched by the render
targets. Linear heap (the figure that governs textures): **`LINEAR
free=11734528` B (11.19 MiB), log line 7354** — and at the moment the
textures actually died it was **768 B** (log lines 1478, 3448).

---

## 7. Ranked budget moves (byte values; window matters more than totals)

1. **Defer the MUSIC arena carve to first serve** (the SNDSLOT deferred-
   carve pattern, proven in this very build). Frees **12,582,912 B**
   across the entire menu + failure-burst window; the arena's first
   serve is at map entry (line 7200), when free was ≥16,801,664 B even
   after the SNDSLOT carve. Expected effect: the burst's free floor
   rises from 768 B to ≈12.58 MB — enough for the whole failed
   single-level class (15.49 MiB at RGBA8, less at PACK16 prices) or
   the whole failed mipmap class at ETC prices (6.02–12.05 MiB).
2. **Defer the MAPGLA carve to first serve.** **11,534,336 B**; census
   proof it is idle pre-load (`serves=0` at the boundary). Combined
   with move 1: **24,117,248 B** of extra headroom in the window —
   more than the ETC-priced cost of *all* 373 failed textures
   (21.51 MiB).
3. **Right-size or split the SNDSLOT carve.** B30 live peak was
   5,842,932 B against a 25,165,824 B carve. An 8 MiB carve
   (8,388,608 B) still covers B30's peak with 2,545,676 B headroom and
   returns **16,777,216 B** to the post-release pool; the risk is
   B29's census (16.6 MB live) — B30's own run says the tag's bulk
   rode fallbacks, so price it from both runs, and note this move
   does **not** help the burst (the carve lands after it); it buys
   in-game texture headroom.
4. **Shrink IMAGESLOT 8 MiB → 5 MiB** (Option C in
   `music-arena-funding.md`, previously Nate-gated): measured
   `peakpayload=4194304` across the whole run (162 serves by map
   entry). Frees **3,145,728 B** in the window. (Deferring it instead
   is wrong — it serves 19 times before the boundary.)
5. **Shrink the vertex ring to measured high-water.** Ring receipts at
   MAP REACHED (line 7356): vertex high-water 3508/65536, index
   12822/65536. A 16,384-vert ring frees **2,162,688 B**; a
   16,384-index buffer frees **98,304 B**. Total **2,260,992 B**,
   resident from GL init, i.e. inside the window.
6. **Instrument the release (no bytes, closes the §5 gap):** one
   `LINEAR free=` receipt at the creation-set release point and one
   at the first post-release texture creation. B30's log proves
   41,966,720 B returned between lines 4230–6364 and itemises none of
   it; M5B31 should not have to re-derive its own load arc.
7. **Demand-side, only after 1–2 land:** the failed single-level class
   (15.49 MiB at RGBA8) is the menu/creation art class PACK16 already
   targets; extending 16-bit packing to the remaining RGBA8 singles
   roughly halves that class (≈7.7 MiB). Ranked last deliberately —
   B30's evidence says the burst dies at 768 B free, where a 4 KiB
   texture fails; supply in the window beats demand pricing.

**What not to spend on:** VRAM residency for textures (removed for cause,
verdict-m4-6 — uploads land zeros), ETC policy changes (working: 202 of
335 creations are ETC, escapes are 2), and the staging pool (1,048,576 B,
load-bearing, correctly sized to the 512×512×4 maximum level).
