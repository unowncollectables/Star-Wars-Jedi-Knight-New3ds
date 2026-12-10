# JEDI KNIGHT — M5B31 LANE 8 (PANEL-NOISE SEAT): VERDICT — **CONVICTED**

**Seat convicted:** (b) VRAM/linear aliasing — with (a) convicted as its
accomplice. The panel texture's GPU storage is overwritten, byte for byte,
by a contiguous run of map-load texture allocations; and the panel's
re-upload path was frozen for the entire load/cinematic window by the
M4-4 ARM E diagnostic, so the stomp was never repaired.
**Candidate (c), CPU-surface stomp: ACQUITTED** (see §4).
**Fix:** `phase2/m5b31-lane8-panel-fix.diff` (apply with `patch -p1`
from `phase2/`; build tree NOT edited by this lane).
**Evidence:** `~/workspace/user/files/m5b30.log` (hardware, 7,507 lines),
`~/workspace/user/files/m5b30-witness.log`, Nate's M5B30 hardware frames
(`phase2/m5b30-hw-frames/frame-2/7/12.png` — bottom screen is full-spectrum
noise in-game), the M5B30 Azahar gate log
(`phase2/scratch/azahar-m5b30-visual/evidence-20261210-020858/m5b30-run1.log`),
and the M5B29 hardware log for cross-run confirmation.
(Note: the live tree is `phase2/` itself; `m45-build-tree/` is a stale
Dec 4 snapshot and contains none of the M5B30 panel code.)

## §1 What the M5B30 hardware TEXSUBCHK receipts actually show

Exactly **7** TEXSUBCHK lines — subs 1–7, all **MATCH**, all through
creation, byte-identical in shape to M5B29. Then silence for the whole
load and cinematic, exactly the blind window M5B30 T3 was built to close.
There are **no** DIFF, GONE, NOREAD or SKIPPED receipts for tex 1 on
hardware, and **zero** `JKBTM panel texsub dropped` / `panel full
re-upload` lines. The panel cadence did not fail to *report* corruption —
it never fired, because no panel TexSub was ever *applied* after
creation. The counters prove why (§3), and the address map proves what
happened to the texture meanwhile (§2).

Contrast, Azahar gate (same build): 353 tex-1 checks, subs 1–8 MATCH,
then the load-window **DIFF one-sub-lag chain** (each readback = the next
sub's staged checksum — uploads landing one sub late at emulator frame
rates). In Azahar the panel's subs land; on hardware they never happen.

## §2 The stomp — address-level proof (candidate b)

Tex 1 (panel, 512×256 RGBA8) is created at boot:
`texture 1: 512x256 fmt=RGBA8 storage=linear data=0x144a9c00 levels=1`
(log line 28) — its GPU storage is the 524,288 B block
`[0x144a9c00, 0x14529c00)`. It is the **only** boot texture in that
region: every other boot/menu texture sits at `0x16529c00` and above
(tex 2048 begins exactly at `0x16529c00`).

During the yavin1 load, the texture allocator sweeps a contiguous span
of linear memory straight through that block. In the M5B30 log,
textures **2560–2569** (lines 5219–5388, all yavin1 map textures, ETC1
mipmap chains) are allocated at ascending addresses whose union covers
tex 1's block **completely — storage rows 0–256, no gap**:

| tex | data | covers tex-1 storage rows |
|---|---|---|
| 2560 | 0x14484b00 | 0–11 (head) |
| 2561 | 0x144af600 | 11–32 |
| 2562 | 0x144ba100 | 32–53 |
| 2563 | 0x144c4c00 | 54–139 |
| 2564 | 0x144ef700 | 139–160 |
| 2565 | 0x144fa200 | 160–171 |
| 2566 | 0x144ff780 | 171–176 |
| 2567 | 0x14502280 | 176–198 |
| 2568 | 0x1450cd80 | 198–219 |
| 2569 | 0x14517880 | 219–256 (tail, ends past tex 1) |

Each of those textures then uploads its encoded level chain into that
memory (`C3D_TexLoadImage`). The panel quad keeps sampling tex 1, so
what the panel displays after the sweep is **foreign ETC1 texture data
read as RGBA8** — which is precisely what "colorful noise" is. A
pairwise overlap scan of all 335 texture allocations in the log finds
14 overlapping pairs; 10 of them are this run through tex 1 (the rest
are the known delete/recreate reuse of cinematic tex 2056 and one
late pair, neither involving the panel).

**It is deterministic, not a one-run accident:** the M5B29 hardware log
shows the identical sweep through the identical addresses (there the
overlapping textures are numbered 2573–2582), with the identical
full-block row coverage. Tex 1's block — allocated at JKBTM init, before
any engine texture exists — sits in a span the load-time linear
allocator treats as free; allocations made *during* the load never
overlap each other, only the boot-time panel block is invisible to it.
(That is also why B29's photo could still show a correct header: the
photo caught the bottom framebuffer as last presented before the
sweep's tail and a re-present overtook it — no panel upload landed
after ARM E in B29 either, so nothing in either run ever restored
tex 1. In B30's in-game frames the whole panel, header included,
is noise, matching the full-block coverage.)

## §3 The accomplice — ARM E froze the panel's only repair path (candidate a)

The M4-4 arm sequencer in `client_boot.cpp` turns the cinematic TexSub
freeze ON at menu frame 6 (`M4-4 ARM E ON`, log line 1310) and OFF at
menu frame 1206. The freeze is global in `jkaGLTexSubImage2D`: any
well-formed TexSub returns early, counted **frozen** — not applied, and
crucially **not dropped**. The log names its first victim:
line 1496, `TexSub FREEZE ARM active — first frozen call on texture 1
(512x256)` — the arm aimed at the cinematic texture caught the panel
(the menu's cinematic texture is not the first TexSub caller; the
panel is).

The OFF trigger is menu-frame-counted, so leaving the menu strands it:
ARM E stayed on for the **entire load and the start of the cinematic/
in-game**, firing `ARM E OFF` only at line 7381, engine frames=1584,
already in-game. The window's arithmetic is exact:

- `texSubApplied` is pinned at **7** from creation to the end of the
  log (subs 1–7, all pre-arm, all MATCH).
- `texSubFrozen` climbs 0 → 131 (first load report) → 459 (map entry)
  → 461 (ARM E OFF), while `btmTransfers` climbs 6 → 139 → 467 → 469:
  **every panel transfer after ARM E ON was frozen** (Δfrozen 459 over
  the load vs Δtransfers 461, the difference being the initial TexImage
  upload and the boundary call).
- jk_btm detects TexSub failure **only** via the layer's *dropped*
  counter delta around its call. Frozen calls don't move that counter,
  so `s_texUploaded` stayed 1, the full-re-upload fallback never
  triggered, and the M5B30 drop/full-up receipts never printed —
  the panel believed every transfer succeeded while its texture was
  first frozen, then stomped (§2), then frozen again over the stomp.
- The M5B30 panel TEXSUBCHK cadence arms only after a sub *applies*,
  so it could not fire in this window either — §1's silence is a
  symptom of the freeze, not a witness failure.

In Azahar the sequencer's menu frames run out quickly and the arm is
off before the load, which is why the gate saw live (lagging) panel
subs and a clean panel, and hardware did not. The gate/hardware split
on this seat is explained, not contradictory.

## §4 Candidate (c) — CPU surface: acquitted

`s_surface` (512 KB malloc'd panel composition buffer) shows no
corruption signature anywhere: subs 1–7 read back MATCH against staged
checksums whose `cpucopy` values track the surface's own composition
changes through creation; the Azahar gate renders the full panel —
header, LOADING block, progress bar, status strip — correctly from
the same surface code and the same compositions. The noise on hardware
is in the texture's GPU storage (§2), not in the surface that would
fill it. If the surface were stomped, the gate panel and the pre-arm
MATCH receipts could not look the way they do.

## §5 The fix (in `m5b31-lane8-panel-fix.diff`)

Three parts, one per link of the chain; all three are in the diff:

1. **Rebuild the panel texture at LOADING entry** (`jk_btm.cpp`):
   `JKBtm_SetState(JKBTM_LOADING)` sets a rebuild flag; the next
   `JKBtm_DrawIntoFrame` deletes `s_tex` and re-creates it (fresh
   `GenTextures`, params re-applied, re-registered with
   `jkaGLDebugSetPanelTex`) before the transfer, so the existing
   full-upload branch re-uploads the surface into the new texture.
   Delete-first makes it self-funding (frees 512 KB, re-takes 512 KB).
   This moves tex 1's storage out of the boot-time allocator epoch —
   the span the load sweep treats as free — into an allocation the
   load-time allocator itself issued and therefore honours, exactly
   as it honours every other load-epoch allocation (none of which
   overlap each other in either hardware log). A `JKBTM panel tex
   rebuilt at LOADING` receipt logs the old/new texture names and the
   new storage address (via the layer's existing creation line).
   Note for the build lane: the panel's GL name will change at load
   entry (the layer's name counter is monotonic); receipts after the
   load will carry the new name, and the TEXSUBCHK registration
   follows it.
2. **Exempt the panel texture from the TexSub freeze arm**
   (`gl_texture.c`): the freeze check skips the registered panel
   texture. ARM E keeps its diagnostic value for the cinematic
   texture; it can no longer silence the panel, in this window or
   any future stranded-arm window. With the freeze lifted, every
   panel transfer is a full-surface TexSub, so any residual stomp
   is repaired by the next transfer (≤10 Hz during loads) instead
   of persisting.
3. **Treat a frozen panel TexSub as a drop** (`jk_btm.cpp`): the
   transfer branch now also diffs `jkaGLDebugTexSubFrozen()` around
   the panel's call; a frozen panel sub takes the same
   full-re-upload-next-transfer path as a dropped one, and is
   counted/logged with the existing panel drop receipt. Defence in
   depth: no future layer early-return can again fail silently
   under a counter jk_btm doesn't watch.

**Falsifier for M5B31's hardware run:** the log shows the
`JKBTM panel tex rebuilt at LOADING` receipt; tex-1 (new name)
TEXSUBCHK receipts continue through the load window (MATCH, or the
gate's one-sub-lag DIFF chain at worst — never silence);
`texSubApplied` advances past 7 during the load in step with
`btmTransfers`; no later texture allocation's `data=` address falls
inside the rebuilt panel texture's block; and the bottom panel in
Nate's photo shows the LOADING/INGAME panel, not noise. If a load
texture still lands inside the rebuilt block, the allocator-epoch
theory is wrong and the next seat is the linear allocator's free-list
itself — the rebuild receipt's address plus the overlap scan above
is the exact test to rerun.
