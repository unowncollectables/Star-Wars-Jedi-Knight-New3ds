# M4-4 implementation record (tag M4BOOT4, Dec 4, 2026)

The fix build for everything the M4-3 hardware verdict convicted
(`hardware-verdict-m4-3.md`), plus three registry-sweep fold-ins
that landed while the build was in flight (classes 13, 44, 62).

**Frozen identity (unchanged):** UniqueId 0x4A4C2 / CTR-P-JKM4,
title `0x0004000004A4C200`. Version rides in the CIA version MAJOR
field: M4-4 ships `-ver 4096`. **Parsed back from the shipped
CIA's TMD: title_id 0x0004000004A4C200, title_version 4096 →
4.0.0.** Artifact: `builds/jka3ds-M4BOOT4.cia` (1,390,528 B).
ELF content check (`arm-none-eabi-strings dist/M4BOOT4.elf`):
all new log strings present (clean frame, CENSUS2, freeze arm,
demote, class-44 SKIPPED lines, shutdown bracket) — the shipped
binary is the build this doc describes.

## 1. Yellow bar — clean frame at menu entry

Conviction (`m4-3-yellowbar.md`): the bar was the host loadscreen's
88% progress fill (colour (242,191,51) exact), surviving into the
menu because the menu frame never clears and the loadscreen's
100% stage is log-only. Fix (host, `m4/platform3ds/client_boot.cpp`):
at MENU REACHED, before the census arms, the host issues
`jkaGLClearColor(0,0,0,1)` + `jkaGLClearDepth(1)` +
`jkaGLClear(COLOR|DEPTH)`, presents one frame, and logs
`M4 MENU CLEAN FRAME`. The splash goes with the residue — the menu
sits on black by design (noted on the test card).

## 2. Font slab — NoMip demote, deferred to first bind

Design: `m4-3-textslab.md` §7.1. The font (tex 2083) was built as
a 5-level mip chain because texBuild's wantMips is decided at
TexImage time from the slot's DEFAULT min filter
(GL_NEAREST_MIPMAP_LINEAR); the renderer's later GL_LINEAR set had
no demotion path, and `jkaTexReassert` re-pinned
maxLevel = allocLevels−1 = 4 at every bind (on PICA200 level
selection is governed by lodParam.maxLevel, not the filter bits).

Shipped form (`gl-layer/src/gl_texture.c`): a demote branch in
`texParamCommon`'s GL_TEXTURE_MIN_FILTER arm mirrors the promote
branch — a mipmapped texture whose min filter is set non-mipmap is
marked for a non-mipmap rebuild from the retained CPU copy
(texBuild(t,0) → levels=1, maxLevel=0 by construction). Two
refinements over the doc's literal sketch, both forced by the
first Azahar gate (below):

- **Single-level allocations never rebuild** (allocLevels ≤ 1 just
  drops the mipmapped flag — nothing to rebuild).
- **Real chains defer to first bind.** The synchronous version
  rebuilt inside the load-time TexParameteri storm, doubling GX
  upload traffic; the first gate panicked in `gxCmdQueueAdd`
  (svcBreak, libctru gxqueue.c:66) at texture 2086, 92 s in. The
  rebuild now lands in `jkaTexReassert` (`demotePending`), before
  the first draw that samples the texture, where submits drain
  the queue every present. A later mipmap filter set cancels a
  pending demote. NOT built from §7.2: the LOD level-paint witness
  and CMDDUMP-lite (diagnostic-only / conditional in that doc);
  the census-extension part folded into CENSUS2 instead.

## 3. Art absence + corner block — the arms (artabsence §7)

All in `gl-layer/src/gl_core.c` + the host sequencer in
`client_boot.cpp`; frame-sequenced automatically at menu entry —
no config files, no toggles for Nate to swap:

- **CENSUS2 (P1)** — 40 submits logged with the full emitted-state
  field set (census fields plus depthFunc/gpuDepthFunc, depthMask,
  depthKill state, colorMask, scissor+rect, viewport, cull/front,
  fog, stencil, unit-1 texture/env, levels0/minFilter0 for unit 0,
  texcoord ranges, v0 clip coords; plus a full-MVP dump line for
  submits binding tex 2056).
- **Arm B (P2)** — depth kill-switch for one menu frame
  (menuFrames==1): depth test forced off in emitState.
- **Arm C (P3)** — emit-everything for one frame (menuFrames==2):
  stateChanged forced, full state re-emitted per submit.
- **Arm D (P5)** — isolation for one frame (menuFrames==3): only
  per-frame submit ordinal 6 (the fullscreen background) draws.
- **Arm E (§9b)** — cinematic TexSub freeze (menuFrames 6→1206):
  `jkaGLTexSubImage2D` counts and drops uploads while armed
  (`gl_texture.c`), freezing tex 2056 — the ja01 RoQ texture the
  verdict convicted as the top-left corner block. First frozen
  call logs the texture name; the OFF transition logs the frozen
  count.

Menu frames never clear, so art landed under any arm persists
into Nate's photo; the log's ARM markers name which arm governed
which frame. Kept from M4-3: periodic census (80), TexSubImage,
clean START exit, `-fno-short-enums` flag-day.

## 4. Fold-in: class 13 — FrameBegin discipline

From the registry sweep (`programme-support/audit-greps-jk.md`):
the single `C3D_FrameBegin` site discarded its return and begin
was not idempotent, while LoadScreen and WIN_Present deliberately
re-entered begin on open frames. Fix (`gl_core.c`
`jkaBackend_BeginFrame`): early-return while `jkaInFrame` is set;
the `C3D_FrameBegin` return is tested — on FALSE with no frame
open it logs once and re-syncs via `C3D_FrameDrawOn`.
`WIN_Present`'s deliberate double-begin is removed
(`m4/platform3ds/sys_3ds_window.cpp`); present now begins exactly
one next frame.

## 5. Fold-in: class 44 — exit teardown waits are skip-on-park

From `programme-support/audit-class44.md` §2.3 (B2W2's form).
M4's teardown ladder waits on the GX queue with no deadline
(`C3D_RenderTargetDelete`/`C3D_Fini` → gxCmdQueueWait(−1);
gfxExit's VBlank wait) — safe on a voluntary START exit (GSP
alive; three-for-three clean on record), unbounded on a parked
HOME/APT exit, with main's `threadJoin(U64_MAX)` joining the very
thread that performs the teardown. Fix (`m4/source/main.cpp`,
`m4/platform3ds/m4_platform.h`, `sys_3ds.cpp`): new
`g_m4ExitParked`, set by the main thread ONLY when
`aptMainLoop()` returns false. Parked: the worker skips the frame
close and the GL teardown whole, one flushed SKIPPED line each
(HLog flushes per line), still sets g_workerDone; main skips
gfxExit with its own SKIPPED line. Unparked: the ladder is kept,
bracketed by `M4 host: GL layer shutdown begin` (the `done` line
already existed). The U64_MAX join is unchanged by design — once
teardown is skippable it only waits on CPU work.

## 6. Fold-in: class 62 — libjkagl.a is an ELF prerequisite

From `programme-support/audit-class62.md` §1.4: every GL-layer
consumer declared its ELF with only `$(OFILES)` as prerequisites
while linking `libjkagl.a` via `-L`/`-l` only — an incremental
make after a GL-layer-only change would test a stale binary
(SoulSilver's exact failure). One-line fix in all six consumer
Makefiles (`smoke`, `smoke5`, `smoke6`, `smoke9`, `m2`, `m4`):
`$(OUTPUT).elf: $(OFILES) $(GLDIR)/build/libjkagl.a`. (M4-4's own
builds were clean-first per the audit's §1.3, so no shipped JK
build was ever convicted by this — it is latent-risk removal.)

## Azahar gate — PASS (with one standing caveat)

Route note: this Azahar build shows a modal "CIA must be
installed before usage" dialog for CIA arguments and does not
auto-boot after install; the gate therefore installed the CIA
(dialog answered via xctl) and booted the installed NCCH
(`7300438c.app`) directly. Evidence:
`phase2/scratch/azahar-m4/evidence-20261204-184646/` (guest
`m4boot.log` copied in). Results from that log (1,346 lines):

- Boot → `M4 MENU REACHED` (frames=300); `M4 MENU CLEAN FRAME`
  presented at menu entry.
- Font tex 2083 `demoted to non-mipmap at first bind`; tex 2056
  demoted likewise; 70 DEFERRED markings during load, zero
  synchronous rebuilds.
- `CENSUS DONE submits=80` and `CENSUS2 DONE submits=40`; CENSUS2
  rows carry the full emitted-state fields (row #1: tex0=2056,
  depthKill=1 under arm B).
- Arm sequence in order: B ON → B OFF/C ON → C OFF/D ON → D OFF →
  E ON → E OFF with `texSubFrozen=1025`; freeze arm's first frozen
  call names texture 2056.
- Counters at kill: frames=3972, texSubApplied=2727,
  texSubDropped=0. No EB-ERROR, no M4 FATAL, no svcBreak.
- **First-gate failure (kept on record):** the pre-deferral build
  panicked at 92 s in `gxCmdQueueAdd` during the load storm
  (texture 2086) — the reason §2 ships the deferred form. The
  "Invalid GPU buffer address" errors in Azahar's log are
  pre-existing emulator noise (5,772 of them in M4-3's passing
  gate log).
- **Caveat:** the script's end-of-run START injection again did
  not produce a guest exit under Azahar (the known window-focus
  quirk, same as M4-3's gate) — the run was killed at 300 s. Exit
  behaviour (START ladder + class-44 brackets; parked path) is
  hardware-verdict territory, as it was for M4-3.

## Deliverables

- `builds/jka3ds-M4BOOT4.cia` + `builds/test-card-m4-4.md`
  (repo copy: `phase2/test-card-m4-4.md`).
- Push staged, NOT pushed: `~/workspace/repo-push/jk-m4-4.paths`.
