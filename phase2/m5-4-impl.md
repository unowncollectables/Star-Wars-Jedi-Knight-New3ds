# JK M5B4 — the Quake-audit build (staging ring + single-level + menu-first)

Implements `cheatsheet-quake3ds-audit.md`'s fix order against
`hardware-verdict-m5-3.md`'s symptoms: (1) the geometry staging ring
(the streak conviction) FIRST, (2) single-level sampling as the
ride-along, (3) the `etc=` A/B deliberately OUT (third, after the race
is dead — an A/B with the race live can neither acquit nor convict the
codec). Plus Nate's real-user-path rule (no `+map` auto-launch — the
build boots to the client's own main menu) and the verdict §7.2 fix
for M5B3's 3 level-0 upload-staging failures. picaGL remains
design-level inspiration only; all code is ours.

## Item 1 — geometry staging ring (gl_core.c)

The conviction (audit §2): the layer funnelled every draw into ONE
jkaVBuf (65,536 verts) + ONE jkaIBuf rewritten from offset 0 per
submission, justified by a comment claiming citro3d consumes the
buffers synchronously. citro3d's drawElements.c/drawArrays.c record
only the buffers' physical addresses in the GPU command list; the GPU
fetches the bytes when the list executes — so submission N+1 rewrote
bytes submission N's draws still pointed at. On hardware (asynchronous
GX) that is the radiating-streak picture; in Azahar (prompt GX) it is
invisible — the race is gate-invisible by construction.

The fix (picaGL's ring discipline, our implementation):
- jkaVBuf/jkaIBuf are now append rings with independent cursors
  (`jkaVCursor`, `jkaICursor`). Every submission reserves its span at
  the cursor (`ringVerts`/`ringIndices`) and draws FROM the ring —
  bytes an in-flight draw points at are never rewritten until the
  space is fenced and reused.
- A real fence fires before any wrap or reuse: `ringFlush()` =
  C3D_FrameEnd + C3D_FrameBegin(C3D_FRAME_SYNCDRAW) mid-frame (the
  documented citro3d idiom — FrameBegin(SYNCDRAW) FrameSyncs first,
  renderqueue.c:163-169, so previously submitted commands complete
  before the buffer space is reused), or a bare C3D_FrameSync outside
  a frame. An index-ring fence does NOT reset the vertex cursor (the
  two rings fence independently).
- Placement happens ONCE per submission in jkaSubmitInternal
  (placeVerts/placeIndices, before the MVP upload) so the stencil
  split's two passes share one placement; draws are chunked through
  the ring at triangle boundaries with a fence per wrap (the >64K
  path gets the same discipline — the audit's second channel, the
  missing inter-chunk fence).
- jkaBackend_DirectVerts/DirectIndices now RESERVE ring space (NULL
  only when the request exceeds the whole ring, as before).
- Cursors reset at frame begin; the false "citro3d consumes them
  synchronously" comment is deleted and replaced with the conviction
  note.
- Proof line: `M5B4 RING at MAP REACHED` + `ring(vHigh=… iHigh=…
  flushes=…)` in the host's 10-s report (jkaGLDebugRingStats).

## Item 2 — single-level everywhere (gl_texture.c)

The witnesses are unanimous (audit §3): ioQuake3DS, picaGL, Spectre3ds
all sample single-level textures; none ship mip chains to the sampler.
M5B4 extends the M4-7 clamp from the two watched textures to ALL
textures: `tex->maxLevel = 0` is pinned at build time in BOTH
texBuild branches (ETC and uncompressed) and unconditionally in
jkaTexReassert (bind time). Chains stay allocated and uploaded exactly
as before — demand arithmetic (M5B3's census: 164 ETC1 / 48 ETC1A4 /
271 RGBA8) is untouched; only the sampler's LOD range is pinned.

Safety check (why the pin cannot break uploads): citro3d's
C3D_TexGetImagePtr (include/c3d/texture.h:135) addresses level L from
tex->size + L alone; maxLevel feeds only the level<0 total-size query.
C3D_TexFlush's reduced range is covered by FrameEnd's whole-linear-
heap flush. One consequential fix rides along: the caller-level drop
check in jkaGLTexImage2D now bounds against the texture's ALLOCATED
chain length (new `allocLevels` field), not the (now pinned)
tex->maxLevel struct field — reading the pin would have dropped every
authored caller level above 0. The CLAMP record now logs once per
multi-level texture (M5B3 logged exactly 1 CLAMP line for the whole
map; expect ~212).

ETC1 encode-at-load and the deferred build are unchanged from M5B3
(the audit acquitted the codec's tiling point-for-point against
Azahar's decoder; deferred build is not this build's variable).

## Item 3 — menu-first boot (client_boot.cpp)

M5_MAP_COMMAND and the M5_BADMAP_PROBE variant are REMOVED. The
baked cmdline is now only the +set string (fs paths, com_bootlogo 0,
s_initsound 0, r_picmip 1). The client boots to its own main menu and
waits; a game starts only through the game's own flow (menu → New
Game → difficulty → character → begin). The load watchdog is reworked
for a menu-initiated load: `M5 LOAD STARTED (menu-initiated)` logs the
first CA_LOADING/PRIMED/CINEMATIC frame, the NOT REACHED budget counts
from load start (not boot), and the bottom-screen HStatus strings are
generic ("Loading...", "In game" — the hardcoded "academy5" strings
are gone). The MAP REACHED block (zone dump, sound census, stack mark,
ring line) is otherwise intact. The M5B3 bottom-screen flip anomaly
stays an open cosmetic item; this build does not touch that redraw
path beyond the status strings.

## Item 4 — staging pool (gl_texture.c, verdict §7.2)

M5B3 hardware lost 3 level-0 uploads to a mid-load staged-copy malloc
failure with no retry (tex 2394 + 2530 single-level, tex 2404's level
0). M5B4 reserves a 1 MiB staging pool ONCE via linearAlloc at first
upload (`texture staging pool reserved` log line) and backs
uploadStagedLevel's stage buffer for every level that fits — the
layer's advertised MAX_TEXTURE_SIZE is 512, so the largest stageable
level is exactly 1 MiB. The pool is never retired/freed. Larger levels
(none exist under the advertised cap) and VRAM destinations (none
exist under the M5 linear policy) keep the old malloc+retire path.
The failure line now states the bind consequence: "level NOT uploaded;
texture remains bound with this level's content missing (bound-empty
level)". ETC staging/flip mallocs are untouched (never observed
failing; the three M5B3 failures were all the uncompressed stage
malloc).

## Item 5 — parachute reserve (menu-path load headroom; added during the gate)

The gate convicted a failure Item 3 exposed (see Gate, runs 4/6):
loading academy5 from the menu dies deterministically deep in the
load (renderer texture phase) at a 1,048,621-byte Z_Malloc
(TAG_FILESYS) — main heap 95.9 MB used / 4.68 MB free in 8,419
blocks, no contiguous hole big enough. The cold +map loads (M5B1–B3,
gate + hardware) never hit it: they loaded before the menu's full
resident set existed in the heap. This is the menu-first path's own
cost, so the fix rides in this build (Item 3's scope: whatever the
menu flow needs to function end-to-end).

The fix is a parachute, in the host (client_boot.cpp): reserve one
contiguous 3 MiB block at boot, before Com_Init, while the heap is
fresh; release it on the first frame the connection state shows a
load under way (CA_CONNECTING/CHALLENGING/CONNECTED/LOADING/PRIMED/
CINEMATIC/ACTIVE — the map command's frame returns in a forward state
before the load's deep phases run in later frames). The release
re-opens a ≥3 MiB contiguous hole exactly when the load's large FS
reads arrive. Both events log (`M5B4 PARACHUTE: reserved at boot` /
`released at load start`). A failed reserve logs and continues — the
menu still works; only the load is exposed.

## Build / identity

build-m5-4.sh (from build-m5-3.sh): BUILD_TAG M5B4, same heap split
(main 96 / linear 48 — the COMMIT probe proved re-splitting
impossible), same ship configuration, `-ver 9216`. TMD parse-back of
the shipped CIA: title 0x0004000004A4C200, version_raw 9216 (9.0.0) —
the frozen identity, major-field rule satisfied (M5B3 was 8192;
install-over expected, no delete-first). Host compile: all seven GL
sources clean (the one `make hostcheck` failure is the documented
pre-existing host-only uintptr_t error in jkaPtrIsVRAM; the ARM build
is clean — zero "error:" lines in the build log).

## Gate (Azahar, isolated azahar-m5) — evidence-20261205-163910-m5b4gate/

Run 1 (menu leg, ship binary, untouched SD config): boot →
**M4 MENU REACHED** (log + screenshot: the game's own main menu,
NEW/LOAD/CONTROLS/SETUP readable). Drove the menu with the
emulator's HID: A on NEW → the difficulty screen (game's own flow);
A on JEDI → difficulty selected (item recolours white per the menu
file's action script). The remaining traversal (NEXT → character →
BEGIN) resisted the emulator: the SP UI is hover-first — the parked
emulated mouse re-pins the cursor item every frame, D-Pad cursor
keys land but focus never visibly moves, and the UI cursor is not
visible against the menu art in Azahar. That leg is **hardware-first**
(Nate has a real pad and eyes; the menu code path is the game's own,
unmodified). No menu-flow blocker in OUR code was found — the two
steps the emulator could drive both worked.

Runs 4/6 (load leg, host-driven: gate-SD-only autoexec `wait 900;
map academy5` — the ship binary has no auto-launch; runs 2/3 proved
a bare cfg `map` dies as "Unknown command" because config exec
precedes command registration, hence the wait): MENU REACHED, load
started (parachute-less build), then a **deterministic** failure
deep in the load: `Z_Malloc(): Failed to alloc 1048621 bytes
(TAG_FILESYS)`, main heap 95.9 MB used / 4.68 MB free in ~8,400
blocks, zone only 20.21 MB of it. Identical size and point in both
runs.

Run 7 (+ parachute, Item 5): parachute reserved and released on
schedule (state=3, frames=450) — and the load failed at the SAME
allocation. The 3 MiB hole is consumed by the load's own growth
before the failing read: the constraint is total retention, not
contiguity at load start.

Diagnosis (Item 6, below): the GL layer retained every built
texture's level-0 CPU copy for life — ≈75 MB of non-zone malloc at
the failure point. The menu path registers the menu's full set
before the load; the cold path never did.

Run 8 (+ copy release, Item 6): **full pass.** MENU REACHED →
PARACHUTE released (state=3, frames=450) → **M5 LOAD STARTED
(menu-initiated) state=6 frames=452** → **M5 MAP REACHED state=7
frames=453**. At MAP REACHED: **RING vertex high-water=8207/65536,
index high-water=28962/65536, flushes=0** (in-game reports climb to
9280/30186; flushes stay 0 — per-frame cursor reset means a wrap
needs >64K verts in one frame, ~7× this scene's footprint; the
append discipline is what the high-waters prove, and the fence path
engages on heavier scenes). **COPY RELEASE: 222 copies, 26,612,992
bytes returned.** CLAMP lines: 52 (the pin logs at first bind;
binds continue in-game). Staging pool reserved at first upload;
**staging alloc failures: 0**. texSubDropped=0 throughout (no
sub-update ever hit a released copy). In-game frames render a
coherent scene (Azahar's texture-content noise is the emulator's
known view of our uploads — picture verdicts are hardware's, as
with every M5 gate). Voluntary START → **EXIT clean**.

What the gate cannot prove (by construction): the streak fix itself
— Azahar executes GX promptly, so the race the ring kills is
invisible here. Hardware decides Items 1/2 (spawn-view photo:
streaks? flat yellow?). The gate proves function, the ring's
engagement, the menu path, and the load's survival.

## Item 6 — CPU-copy release (gl_texture.c, added during the gate)

texBuildPending now releases a built texture's retained level-0 CPU
copy (free + NULL) for every texture built WITH a mip chain or as
ETC — static world/menu art by construction. The copy's only
post-build consumer is TexSubImage2D, whose sole caller class is
the cinematic texture (single-level, never ETC — the layer's own
note in jkaGLTexSubImage2D); single-level uncompressed builds
(cinematics, lightmaps, dynamic UI) keep their copies. A sub-update
that ever lands on a released copy hits the existing NULL guard:
dropped, counted (jkaGlTexSubDropped), LOG_ONCE — the tripwire is
in the log if the reasoning is ever wrong (gate run 8: dropped=0).
Proof lines: `M5B4 COPY RELEASE at MAP REACHED` + `copiesReleased=
N(B)` in the host's periodic report (jkaGLDebugCopyStats). The
parachute (Item 5) stays: it is cheap, logged, and covers other
large-read moments; the copy release is what actually feeds the
load (26.6 MB by MAP REACHED, still growing in-game).

## What's left for hardware

1. The picture: spawn view — streak fans gone? flat yellow gone?
   (Items 1/2's verdict; the etc= A/B remains third, next build,
   and only if something visual survives both fixes.)
2. The full menu click-path by hand: New Game → difficulty → NEXT
   → character → BEGIN → the intro cinematic → academy5 (the
   emulator drove only the first two steps).
3. Ring flushes on heavier scenes (a wrap needs >64K verts in one
   frame; watch the report line in busier areas).
4. The M5B3 bottom-screen flip anomaly — still open, cosmetic,
   untouched by this build.
