# M5B30 — implementation record (Ghost's build)

**Base:** the M5B29 tree (PR #1 head `0fd5579d` content as
built for M5B29), plus exactly the three targets scoped in
`phase2/hardware-verdict-m5b29.md` §7. Nothing else changes.
M5B30 is the first Ghost build since the Claude hand-back
(Nate returned the ports to Ghost Dec 9, 2026), so it ships
under the full Azahar gate (CIA boot, visual, real user
path) — record: `phase2/m5b30-azahar-visual-gate.md`.

**Version:** 35.0.0 (build number in the major field, the
line's standing scheme). Build script
`phase2/build-m5-30.sh` follows the line's pattern
(TAG=M5B30, VER=35840).

## T1 — SNDSLOT: TAG_SND_RAWDATA gets a dedicated home

`m4/code/qcommon/z_memman_pc.cpp` — a sixth JKArena,
`jkArenaSnd` ("snd", TAG_SND_RAWDATA), on the file's shared
free-list allocator (the music/hunk shape — 419 coexisting
blocks is a population, not a single-holder pin). The
M5B13 geometry fix covers its coalescing by construction;
frees route back by pointer range via `JKArena_FromPtr`
(the array grows 5 → 6, as does `JKArena_PrintStats`').

- **Claim discipline:** in Z_Malloc, after the
  TAG_SND_DYNAMICMUSIC route: `TAG_SND_RAWDATA` at
  ≥ `JK_SND_ARENA_MIN` (64 KiB) routes to the arena before
  the libc loop. The floor is the brief's "small
  threshold": B29's fatal request (3,578,112 B) is 56× it,
  the tag's byte bulk sits above it, and the sub-floor
  remainder (B29's pre-load census: 13 blocks / 315,136 B,
  ~24 KB average) keeps the libc route it has always had.
  A miss falls through to the libc loop, logged at census
  size — never worse than M5B29.
- **Size: 24 MiB (25,165,824 B), from the census.** B29's
  live total 16,638,522 B + the request that died
  3,578,112 B = 20,216,634 B is the floor a B29 replay
  must survive; 24 MiB covers it with 4,949,190 B (~24%)
  of headroom, the 419 blocks' header+tail overhead
  inside that margin. 1.51× the census live total.
- **Funding: the linear heap, carve DEFERRED to the first
  routed claim and RETRIED at each later one** (a branch
  in `JKArena_Init`: linear-only, a failed linearAlloc
  clears `bTried` so the next claim retries; no FAILED
  line — the deferred line is the receipt). An eager
  carve is arithmetically impossible in the current
  layout: B29's hardware ladder leaves 11,363,328 B of
  linear free after MAPGLA → IMAGESLOT → MUSIC at zone
  init, less than half this backing. The BSPSLOT deferral
  (M5B17) is the precedent: a carve whose first use is
  provably late leaves the eager set — there is
  deliberately no `JKArena_Init(&jkArenaSnd)` call in
  Com_InitZoneMemory. **No process-heap fallback:** a
  24 MiB process carve enters the M5B13 death band
  (process carves alive at 60,817,408 B total, dead at
  63,963,136 B; the current set already reaches the alive
  figure at load peak) — refused by design, stated in the
  code note rather than discovered on hardware.
- **Receipts** (house style): `M5B30 SNDSLOT init OK
  backing=… (linear heap, free before=… after=…,
  attempt N)`; `M5B30 SNDSLOT carve deferred (linear
  free=…, attempt N)` on attempt 1 and every 64th;
  serve/miss lines at ≥ `JK_SND_LOG_MIN` (1 MiB, the
  HUNKCENSUS discipline — the tag serves in the hundreds
  and per-line SD flushes are load time, B29's LOGBATCH
  lesson); the `M5ZARENA snd` line and an
  `M5B30 SNDSLOT size=… serves=… bigserves=… fallbacks=…
  carveattempts=…` aggregate in every zone dump.

## T2 — FSMOVE fallback outcome receipt

`m4/code/qcommon/files.cpp`, `FS_MoveUserGenFile`: the
remove+rename fallback's result is captured and printed
after **every** fire —
`M5B30 FSMOVE fallback outcome dst=%s result=%s errno=%d`
(OK/FAILED, the fallback rename's own errno; 0 on
success). The pre-existing lines are untouched: the
M5B27 first-failure line and the M5B19 fallback line
still print before the fallback executes, with the first
rename's errno, exactly as through M5B29. B29's gap —
four fires, zero outcome receipts (verdict §3) — is
closed at the fire itself.

## T3 — Panel conviction + the INGAME hook

The body-noise **fix** is deliberately not in this build;
T3 instruments the uninstrumented window (verdict §6) and
wires the missing state transition.

- **(a) TEXSUBCHK panel cadence** (`gl-layer/src/
  gl_texture.c`, `gl-layer/include/jka_gl_platform.h`,
  `m4/platform3ds/jk_btm.cpp`): jk_btm registers its
  texture name at init via the new
  `jkaGLDebugSetPanelTex()` (the M5B14 D3 CinTexName
  pattern). In `jkaGLTexSubImage2D`, a sub on the
  registered texture arms the TEXSUBCHK witness on the
  panel's own cadence — its first 3 subs and every 30th
  after — into the same 4 witness slots, read by the same
  tick (a sub the global cadence already armed is not
  armed twice). Through M5B29 the global cadence (first 3
  + every 60th, all textures) had witnessed tex 1 only
  through creation: subs 1–7, then nothing for the ~330
  load/cinematic transfers. jk_btm also logs the panel's
  own TexSub **drop** and **full-re-upload** events
  (first event and every 32nd; the drop delta is measured
  around the panel's own call, so the count is the
  panel's), with both counts on the `JKBtm_LogExitStats`
  line — the surface-side half of the conviction pair.
- **(b) INGAME hook** (`m4/platform3ds/client_boot.cpp`):
  the MAP REACHED block's `JKBtm_SetState(JKBTM_INGAME)`
  call existed since M5B14 but is gated on CA_ACTIVE —
  and B29's run never reached CA_ACTIVE (it completed
  its load, autosaved and played its cinematic at
  CA_PRIMED / CA_CINEMATIC, then died), so the panel sat
  in LOADING for the whole run. A new latch in the same
  watchdog fires `JKBtm_SetState(JKBTM_INGAME)` at the
  first of CA_PRIMED / CA_CINEMATIC / CA_ACTIVE after a
  load start, logged as `M5B30 JKBTM INGAME hook fired at
  map entry state=%d frames=%u …`. The MAP REACHED
  landmark does not move: the instrument bundle stays
  CA_ACTIVE-gated, and the per-frame poll's
  PAUSED/INGAME discipline still takes over once
  mapLogged sets. The latch re-arms on each load start's
  rising edge.

## Build

`phase2/build-m5-30.sh` (log: phase2/build-m5-30-ship.log)
— SUCCEEDED, exit 0, ship config JK_CTRU_LINEAR_HEAP_MB=48.

**Shipped CIA:** builds/jka3ds-M5B30.cia, 2,570,176 B,
SHA1 `8b230cb2857c2bc86def334f448013fe0d6319df`. TMD
parse-back (phase2/scratch/tmd_parse.py): title
0x0004000004a4c200, version_raw 35840 = **35.0.0** —
installs over 34.0.0. ELF self-identifies M5B30 and
carries the `M5B30 SNDSLOT` (×6), `M5B30 FSMOVE
fallback outcome` and `M5B30 JKBTM INGAME hook` receipt
strings. No SD changes.
