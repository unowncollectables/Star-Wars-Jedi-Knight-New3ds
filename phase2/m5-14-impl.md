# STAR WARS JEDI KNIGHT — M5B14 implementation record (19.0.0)

**Build:** `builds/jka3ds-M5B14.cia` — 2,565,568 B, md5
`3e938b00dc6f52354c62779cd376eebe`.
**Identity:** TMD parse-back from the shipped CIA (the tree's
`phase2/scratch/tmd_parse.py`): title **0x0004000004A4C200**,
version_raw **19456 = 19.0.0** — the build number rides the
MAJOR field per the standing rule; parse-back run against the
final artifact after the last rebuild.
**Brief:** `phase2/m5b14-brief.md`. This doc accounts for
every §0 spend in the brief's own terms: landed, partial, or
not landed, with the reason named. Gate twins
(`M5B14G` arenachurn, `M5B14W` witneserrtest) are diagnostic
configurations only and never ship.
**Push paths:** staged in `~/workspace/repo-push/jk-m5-rung14.paths`,
**not pushed**.

---

## 1. Spend-by-spend accounting (§0 of the brief)

### 1. Music arena funding — LANDED
`JK_MUSIC_ARENA_BYTES` 0 → 12,582,912 in
`m4/code/qcommon/z_memman_pc.cpp`; the music branch of
`JKArena_Init` takes its backing from the linear heap first
(logged process-heap malloc fallback + a music FAILED line
if both fail). Carve order in `Com_InitZoneMemory` is
MAPGLA → IMAGESLOT → MUSIC, receipts descending the ladder.
**Option B (11 MiB) NOT taken** — its trigger (a new linear
consumer appearing) did not fire; no new linear consumer was
found by any lane. **Option C (IMAGESLOT shrink) NOT taken**
— Nate's-word-gated, per the brief.
Gate: the churn twin's boot prints
`M5B14 MUSIC arena init OK backing=12582912 (linear heap, free before=23946240 after=11363328)`
and the ship binary's own gate boot prints the identical
receipt. (The emulator's absolute free figures differ from
hardware's — the ladder shape and the backing figure are the
receipt; hardware re-prices the margin, card item 7.)

### 2. Sub-band closed at zero cost — LANDED
`JK_FSSLOT_MIN` → 256 KiB. Pin-class refusal unchanged.
Gate: churn leg 5 (below) serves seven sequential 524,333 B
TAG_FILESYS requests from FSSLOT, zero busy fallbacks. The
dedicated 6 MiB small-read arena stays deferred, priced and
triggered per brief §2/§6 — not built.

### 3. Bottom-screen spec UI — LANDED, with two named deviations
New module `m4/platform3ds/jk_btm.{h,cpp}` (~700 lines):
six states (BOOT/MENU/CREATION/LOADING/INGAME/PAUSED) plus
the KEYS surface state; pre-init latch; change-compared
setters; CPU cached-surface composition (512×256 texture,
320×240 panel); JK saber-blue/silver tokens; counts row at
fixed slots; bar + 2 Hz pulse; ≤10 Hz LOADING coalescing.
GL seam in `gl-layer/src/gl_core.c`: the `GFX_BOTTOM`
target is created beside the top target in
`jkaBackend_Init` (failure logs once, init still succeeds)
and drawn inside the already-open frame via a
`C3D_FrameDrawOn` switch, only when the dirty-fn reads 1 —
**zero new FrameBegin/FrameSync/gxCmdQueueWait sites**
(grep-verified); class 80 stays ABSENT-by-structure.
`consoleInit(GFX_BOTTOM, NULL)` deleted from
`m4/source/main.cpp`; HStatus re-sinked to
`JKBtm_SetStatus` with the §7 string normalisation;
`LOADSTAGE %d%% %s` log line byte-identical. A1
(two-channel witness dot via `JKBtm_SetWitnessLive`, polled
once per frame in `client_boot.cpp` — the only caller), A2
(KEYS pill exempt in LOADING), A3 (pill geometry
x240..304, y219..237, outline-only) all built. D1 receipts
(`JKBTM state=<S> pill=<0|1>`) and exit stats
(`JKBTM draws=<n> transfers=<n> …`) print.

**Deviation 1 — the font.** Text renders with an embedded
code-generated 5×7 bitmap font, not the libctru system-font
sheet atlas: the sheets are GPU-side C3D_Tex and the GL
layer exposes no foreign-texture bind into a CPU surface.
The init receipt therefore honestly reads
`JKBTM init ok surface=320x240 atlas=builtin5x7` where gate
§8.4 expected `atlas=systemfont`. Glyph heights are 7/14 px
against the 10/15/17 token targets; text renders uppercase.
This is the amended receipt for this build.

**Deviation 2 — A3 reconciled.** The build order called the
pill slot "inert"; as integrated, the slot's geometry and
fill are exactly A3's, and the pill is the KEYS toggle the
input design (§0.5/G9) assigns it. The two governing docs
are reconciled in favour of the design's joint-landing
clause.

**S1 reconciliation.** The bottom-UI gate static S1
("FrameBegin sites stay at exactly 2") collides with spend
7's async-begin restructure of the renderer's OWN begin
(the NONBLOCK + SYNCDRAW sites in `jkaBeginFrameRaw` plus
the ring-flush site = 3 code sites in the merged tree).
The bottom UI added **zero**; the class-80 property (no
port-added UI frame-open) holds. S1 is reconciled as
amended by the §0.7 async spend, not as a bottom-UI
failure.

**Gate-found defect, fixed in this build.** The first churn
gate soak latched `JKBTM state=CREATION` in the plain menu
and never returned: the CREATION discriminator
(`jkaGLDebugPreviewSeen()`) is a latch on the GL layer's
PREVIEWDRAW census, and the bottom UI's own quad submits
under a 320×240 viewport through the same submit path —
the UI was tripping its own discriminator. Fix, two halves:
(i) `gl_core.c` now excludes the bottom hook's submits from
the PREVIEWDRAW census (`jkaBottomDrawing` guard around the
hook call in `jkaBackend_Present`), restoring the census's
pre-M5B14 engine-only semantics exactly; (ii) the
`client_boot.cpp` poll reads CREATION in recency form — the
preview submit count must have moved within the last 90
frames (the creation turntable redraws continuously), and
re-asserts MENU otherwise. Second churn gate run:
`JKBTM state=CREATION` appears transiently during the
menu-entry census burst, then `JKBTM state=MENU` returns
and holds. Hardware still owes the creation-screen reading
(card H-photos).

### 4. Exit-receipts funnel, changes 1–4 — LANDED
`M4_ClientExitReceipts(why)` in
`m4/platform3ds/client_boot.cpp` is the ONLY caller of
`JKWitnessShutdown()` and `SNDDMA_Shutdown()` (witness
strictly first; the sound call gated on the new
`s_snddmaShutdownRun` flag + `SNDDMA_HasShutdownRun()` in
`sys_3ds_sound.cpp`, flag set as `SNDDMA_Shutdown()`'s
FIRST statement). Call sites: the recovery branch
(`"sys_error"` — so on R5 the SNDSHUTDOWN line lands in the
log TAIL after the `M4 client exit via Sys_Error:` line,
as the brief pre-registers) and the fallthrough
(`"home_park"` / `"start_exit"`). The setjmp pad moved
ABOVE `JKWitnessInit`, closing the init-window slice.
**Change 4** landed inside `JKWitnessShutdown`
(`jk_witness.cpp`): the `threadJoin(…, 3000000000LL)`
result is branched on — timeout logs a `W31JOINTIMEOUT`
line and SKIPS `threadFree` (handle leaks to process exit;
on that path there is **no W31END**, and the JOINTIMEOUT
line is the receipt that says why); success is the old
path byte-identical. Minor, documented in code: no header
declares any SNDDMA entry point tree-wide, so both
functions are declared at the funnel call site (same C++
linkage). Host gate: the funnel's routes are code-verified
per route (R1 gains both receipts via the fallthrough; R3
yields exactly one SNDSHUTDOWN by construction); an
emulator-driven clean exit was NOT exercised (Azahar's
Home does not reach the harness park path, and START is
now ESC by G11) — the receipts are hardware card item 9,
with the zero-SNDSHUTDOWN falsifier stated there.

### 5. Input completion G4–G13 — LANDED
All in `m4/platform3ds/sys_3ds_input.cpp`; G1–G3 behaviour
preserved, menu mappings byte-identical. G4 R → 'f'
(+useforce); in-game D-pad ←/→ → 'q'/'e'; G5 D-pad ↑ ']' /
↓ '['; G6 L tap → 'l' (saberAttackCycle); G7 L hold
≥250 ms → 'c' (crouch), grid WALK cell latches A_SHIFT;
G8 SELECT tap → `save quick` / long ≥600 ms → `load quick`
(in-game only) via `IN_FireCommand`; grid SAVE/LOAD cells →
the engine's own save/load menus; G9 input side —
`IN_QueueCharEvent` (SE_CHAR), `IN_QueueKeyEvent`,
`IN_QueueConsoleToggle` exported. **Correction recorded:**
the design's `A_GRAVE` does not exist in this tree — the
console key is **A_CONSOLE** (keycodes.h; cl_keys.cpp binds
and handles it). G10 touch three-way routing (KEYS/LOADING
not consumed by the seam; INGAME = grid taps at the exact
hit-test geometry the bottom module draws; else menu
pointer with drag). G11 START → A_ESCAPE — **the harness
hard-exit is removed**; G13 cvars `in_padMenuScale`,
`in_stickLookScale`, `in_stickLookDz`, `in_stickLookCurve`
registered in IN_Init. Tap/hold state machines release
cleanly on context exit. One integration addition: a
touch-down inside the pill rect in a pill state is owned
by the pill and emits no menu pointer click (a pill tap
never double-fires). Caveat, named: menu-pointer absolute
positioning is a delta from the seam's tracked cursor
estimate (the engine UI accepts deltas only); a UI cursor
reset outside the seam can put the first touch off-target,
self-correcting on the next touch. First-fire proof lines
are named on the card (item 8).

### 6. Save F2 + F3 — LANDED; asterisk A2 closes on a REAL flush
F2 in `FS_MoveUserGenFile` (`files.cpp`): rename FIRST
(success → done, no remove on the success path); on
failure the errno is captured once and only
EXDEV/EEXIST/EPERM falls back to remove + one retry rename,
logging `M5B14 FSMOVE fallback remove+rename dst=%s errno=%d`;
any other errno returns failure with no remove. The fix
inherits to saves AND the M5B13 F1 config rename. F3: new
`FS_SyncFile(fileHandle_t)` beside `FS_Flush` (no-op for
pak/zip handles; otherwise fflush + fsync(fileno)), called
from `ojk::SavedGame::close()` when writable, immediately
before `FS_FCloseFile` — the rename in
`SG_WriteSavegame` can never become visible ahead of the
data. (`ojk_saved_game.cpp` was an upstream symlink; it is
now vendored — verified byte-identical to upstream before
editing; the build script's symlink loop excludes it.)
**fsync determination (A2):** from the shipped toolchain
binaries (nm/objdump), newlib's fsync dispatches the fd
devoptab's fsync_r slot at +0x54; libctru's archive
devoptab fills that slot with `archive_fsync`, which calls
FSFILE_Flush — the FS service IPC. **F3's fsync is a real
FS-service-layer flush on target, NOT a no-op stub; A2
closes as a real flush, not platform-best-effort.**

### 7. The eight in-game instruments — LANDED (gate = the hardware log)
All eight print only after MAP REACHED, in
`client_boot.cpp`'s existing 10 s report; MAP REACHED calls
`JKA_SkinChkRearmInGame()` + `BundleSnapReset()` and prints
`M5B14 INSTRUMENTS in-game bundle armed …`. FRAMET carries
sections + `gpudraw=`/`gpuproc=` (citro3d's own
`C3D_GetDrawingTime()`/`GetProcessingTime()`, read per
window — the present-path settling kit) + `async=`/
`asyncmiss=`; G2COST in the harness format with per-window
reset and `lodbias=`/`lodscale=` on every line; SKINCHK
gains `ctx=load|ingame` and the re-arm gives the in-game
MATCH set its own 4-surface dual-compute budget; LOGICT's
three legs are real (sv leg brackets SV_Frame; game leg
brackets ge->RunFrame; **collide leg brackets SV_Trace in
`sv_world.cpp`** via an RAII guard — `sv_main.cpp` and
`sv_world.cpp` are now vendored, byte-identical to upstream
before editing, and the build script's symlink loop
excludes both); TEXFRAME counters cover both
C3D_TexLoadImage paths, reset at MAP REACHED and per
window (steady-state expectation exactly 0); RE counters
ride the layer's per-window submit stats; FRAMEHIST buckets
Com_Frame at ≤16.7/≤33.3/≤50/>50 ms, accumulated only
while a map is logged. **Witness in-game waypoints verified
by code:** all 12 have live call sites on in-game paths;
`JKWitnessStamp` is a plain volatile store with no
connection-state gating; wp9/10/11 fire only on ring wraps
(absence in a no-wrap window is correct, not missing).
**Async FrameBegin A/B landed:** `jkaBeginFrameRaw()` tries
`C3D_FRAME_NONBLOCK` when armed (busy = miss counted, falls
back to SYNCDRAW so a frame always opens; ringFlush keeps
SYNCDRAW); default is shipped behaviour; the client
alternates the toggle per FRAMET window (window 0 =
SYNCDRAW control) with `M5B14 PRESEED` lines. **r_lodbias
preseed landed (minimal):** the four arms cycle per in-game
window via Cbuf_AddText; the bias default is unchanged.
The 1 MB cmdbuf / null-texture / half-viewport A/Bs were
NOT built — queued behind the gpudraw/gpuproc readings,
per the brief.

### 8. Texture D2 + D3 — DEVICE SIDE LANDED; D2 host side PARTIAL
D2 device side: `jkaGLDebugCpuCopyFnv` (FNV-1a over the
retained cpuCopy via the shared accessor); TEXSUBCHK now
prints `… cpucopy=%08x superseded=%u`. **D2 host side
PARTIAL:** `phase2/scratch/m5roq/` (Makefile, roqhost.c,
selftest.sh) builds through the layer's hostcheck route and
its self-gate PASSES on synthetic presented frames
(determinism + mutation), **but the RoQ decoder lift was
not completed** — cl_cin.cpp's decode core reads through
the engine FS + cin globals + S_RawSamples +
Sys_Milliseconds + cvars, and lifting it needs a shim TU
for those six surfaces. **The host tool's FNVs must NOT be
trusted as reference until the lift lands and the self-gate
re-runs against a real.roq** (stated verbatim in
roqhost.c's header). D3 STATECHK landed (gl_core.c, log-only):
auto-arms once per run at 10 applied subs, captures 3 frames
(one backdrop + one UI line per frame) with per-unit
tex/en/img/fmt/param/maxlvl/mode + TEV FNVs.

### 9. Texture branch slot — HELD OPEN, as briefed
The etc= A/B marker mechanism rides unchanged. Arm A flew
in M5B13 (control). **Arm B is the card's independent
second-boot item** (§5 of the brief); whichever branch it
selects dispatches per the decision tree. Nothing in this
build pre-empts it.

### 10. Class-81 spend — LANDED
`JKWitnessLoadBegin()` / `JKWitnessLoadEnd()` in
`jk_witness.cpp` (depth-counted; `W31LOAD begin/end
fn=worldload …` lines). Call sites in `cl_main.cpp` only:
Begin inside `CL_MapLoading` right after the
`com_cl_running` guard (the true entry, called by
SV_SpawnServer as the load begins); End inside
`CL_StartHunkUsers` immediately after `CL_InitCGame()`
returns (the synchronous init's true exit). A load that
dies mid-bracket never calls End — the bracket stays open
and the heartbeat keeps filing LOAD, which is the point.
**Heartbeat:** `W31LIVE` is emitted paired with EVERY W31
sample on the sampler's own cadence:
`live=FLOW|LOAD|MOVE|STILL` with Sam's discriminator
precedence (FLOW = engdwell < 1 s > LOAD = bracket open >
MOVE = counters changed > STILL); the raw counters ride
the line so the label is auditable. Gate: W31LIVE pairs
every sample in all three gate boots.

### 11. Witness client fixes — LANDED, errno fix PROVEN in the gate
(i) NETERR: the `iErrno >= 0` sign-sentinel is gone; an
explicit kind parameter (`JK_WNE_ERRNO` / `JK_WNE_RESULT`)
drives the formatter; `JKWitnessErrnoNorm` sign-normalises
at capture and `JKWitnessErrnoName` names via strerror for
0 < err ≤ 255, else the literal `soc-internal`; the line is
`errno=%d (%s) raw=%d`. The first-sendto line normalises
identically. Gate-only synthetic test behind
`-DJK_GATE_WITNESS_ERRNO` (new `witneserrtest` variant;
`JKWITDEF` Makefile knob reaches jk_witness.o only):
**`JK/14 W31ERRTEST result=PASS`** — raw −11 → `errno=11
(No more processes) raw=-11`, raw +13 → `errno=13
(Permission denied) raw=13`, raw −20013 → `errno=20013
(soc-internal) raw=-20013`. And the fix is proven on a
REAL failure in the same gate programme: Azahar's soc
layer refuses the broadcast send, and where M5B13 printed
the dummy `rc=0`, M5B14's first-sendto line reads
`errno=13 (Permission denied) raw=13`. The hardware
attempt-1 NETERR line (card item 1) finally names the
console-side refusal the same way.
(ii) Receive census: `jkWitDiscRx` counts EVERY successful
recvfrom before classification; `discrx=` rides W31,
W31LIVE, and W31END. Silence is now a number.
(iii) Bind-latch: bind extracted to `JKWitnessTryBind()`
with a three-state field; while stream-up and unbound it
retries every 20 wakes (5 s) on the SAME socket (the
working stream is never torn down), re-announcing W31NET
with `(bind recovered, try N)`; W31NET's bind field is now
truthful: `bind=ok` / `bind=not-attempted` /
`bind=failed errno=%d (%s) raw=%d`.

### 12. Class-13 verify-and-fix + MISCMODELS serve line — SETTLED + LANDED
**Class 13 verdict: ALREADY FIXED in the live tree — no
code changed.** `jkaBackend_BeginFrame()` early-returns on
`jkaInFrame` and tests the `C3D_FrameBegin` return (FALSE →
log desync once + re-sync); `jkaBackend_Present`
early-returns on no open frame; WIN_Present issues a SINGLE
begin (the M4-1..M4-3 double-begin was removed in M4-4);
ringFlush's restart begin is return-tested. Reconciliation
of the two registry entries, for the registry: classes 13
and 80 disagree about the date, not the code; class 13's
entry rests on the 2026-12-04 sweep (one site, return
discarded, non-idempotent — correct for its tree); the
specced fix landed in **M4-4**, before class 80's sweep was
written against the M5B12 tree (which correctly reads
"idempotent + return-tested"); **settled status: class 13
JK = FIXED M4-4** (no symptom was ever convicted on
hardware before or after); class 80 stays
ABSENT-by-structure for JK on its own mechanism; the
residual (JK's render path is itself SYNCDRAW-based and
timeout-free) is a consequence shape, not class 13 or 80,
and stays a programme decision; watch item: the M5B14
bottom UI must not open its own frame nor add a begin site
outside `jkaBackend_BeginFrame`'s discipline (it doesn't —
spend 3). **MISCMODELS serve line landed:**
`M5B14 MISCMODELS serve size=%d live=%d peak=%d largest=%d`
(tag-stat semantics — TAG_HUNKMISCMODELS is zone-resident,
deliberately not containered).

---

## 2. Layout as shipped

Linear carves: MAPGLA 11,534,336 + IMAGESLOT 8,388,608 +
MUSIC 12,582,912 = **32,505,856 B**; post-carve free
≈12,936,192 B on the brief's hardware ladder; residual
margin over measured demand **160,256 B** — stated
honestly: it is one map's measurement (yavin1, whose load
never completed), and the card's LINEAR free= readings
re-price it. Process layout is byte-for-byte M5B13's
(60,817,408 B). Hunk region and MAPGLA untouched per the
triage; their growth triggers stand in brief §6.

## 3. Gate evidence (Azahar, plain, this VM)

- **Arenachurn twin (M5B14G), two boots.** Boot 1:
  `ARENACHURN RESULT PASS (fails=0 skips=0)` — leg 0
  baseline PASS; leg 1 music set pattern **RUNNING, not
  SKIPPED**, 300 churn cycles PASS; leg 2 overlap PASS;
  leg 4 turnover PASS (`set1=5207548 set2=6990932
  service=arena` — set 2 is SYNTHETIC, census-built:
  t2_rogue explore shape + permuted yavin1 shapes,
  labelled synthetic in the code); leg 5 sub-band PASS
  (7 × 524,333 B serves from FSSLOT, 0 busy fallbacks);
  leg 3 final audit PASS. Same boot reached MENU REACHED
  with zero `Failed to alloc`; a ~510 s guest-time menu
  soak ran at ~58.8 fps with sound submitting throughout.
  Boot 2 (after the CREATION discriminator fix): RESULT
  PASS again; MENU REACHED; JKBTM MENU → (transient
  CREATION) → MENU, as designed.
- **Witneserrtest twin (M5B14W):** W31ERRTEST PASS (spend
  11), W31HEAD JK/14, MENU REACHED.
- **Ship binary:** installed and booted in its own isolated
  gate dir — W31HEAD `JK/14 … build=JKA3DS-M5B14`, JKBTM
  init receipt, MUSIC arena init receipt, MENU REACHED,
  zero `Failed to alloc`.
- **Witness in the emulator:** Azahar's soc layer refuses
  the broadcast send (errno 13, now correctly reported);
  the stream is dead in the emulator and the file channel
  is authoritative. discrx= rides every line (0 — nothing
  beacons back). The stream verdict is hardware's, as
  always.
- **Not exercised in the emulator, by its known limits:**
  the creation drive (key delivery), the load leg, the
  exit receipts, and every in-game instrument — the
  emulator certifies boot-to-menu and the zone-init gates;
  the rest is the hardware card. The census twin was not
  rebuilt this rung: the churn twin's boot already runs
  the menu census arms (M5B14G CENSUS lines at menu), and
  the twin is supporting evidence, never a ship gate.

## 4. Named partials and deviations (complete list)

1. Bottom-UI font: builtin 5×7, receipt `atlas=builtin5x7`
   (spend 3, deviation 1).
2. A3 pill: geometry as specced, function = the KEYS
   toggle per the input design (spend 3, deviation 2).
3. Gate static S1 reconciled against the async-begin
   restructure (spend 3).
4. D2 host reference tool: self-gate passes on synthetic
   frames; the RoQ decoder lift is NOT done — its FNVs
   are not reference-grade until it lands (spend 8).
5. Exit receipts: code-verified per route; not exercised
   in the emulator (spend 4).
6. Turnover leg's second set is synthetic (spend 1 gate).
7. LOADING counts: ENTITIES feeds −1 (renders "-") — no
   truthful host-visible source exists; BSP DONE and ZONE
   are real.
8. Vendored this rung (upstream symlinks replaced with
   real copies, byte-identical before editing):
   `ojk_saved_game.cpp`, `sv_main.cpp`, `sv_world.cpp`.
