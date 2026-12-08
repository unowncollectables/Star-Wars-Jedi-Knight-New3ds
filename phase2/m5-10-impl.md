# M5B10 — The Sound Backend (impl)

Night shift 2026-12-06. M5B10 = M5B9 whole (character-preview
fold + in-queue sub-rect depth clear, printf funnel,
core-2-first skinning worker, proven memory layout) plus the
NDSP sound backend. Stamp **15.0.0** (TMD parse-back required
before delivery). Log `m5b10.log`, bottom screen
"Jedi Knight M5B10".

## The defect

Through M5B9 the port's audio was a logged null stub
(`platform3ds/sys_3ds_sound.cpp`, M4-1): `SNDDMA_Init` returned
qfalse, the baked cmdline set `s_initsound 0`, and `S_Init`
early-returned after cvar registration. The DSP had never made
a noise in this port — a standing defect under the
max-utilization directive.

## The backend

`sys_3ds_sound.cpp` rewritten. The shape is the ioQuake3DS
`ctr_snd.c` precedent (GPL-2.0, same engine family, shipping —
teardown in the JK research notes), reimplemented against
JKA's SNDDMA contract:

- `ndspInit()`; on failure → log + return qfalse (graceful
  absence: the engine runs silent; on hardware the usual cause
  is a missing `sdmc:/3ds/dspfirm.cdc`).
- One looping wave buffer on NDSP channel 0 over a 4096-frame
  stereo PCM16 buffer in linear memory (8192 interleaved
  samples, 16 KiB, ~186 ms in flight). Interp LINEAR, output
  STEREO, rate 22050.
- `dma` filled per the contract: samplebits=16, speed=22050,
  channels=2, samples=8192, submission_chunk=1,
  buffer=the linear buffer. The engine's own mixer paints
  directly into `dma.buffer` — no second mix stage, no copy.
- `SNDDMA_Submit` = `DSP_FlushDataCache` over the buffer (the
  DSP reads what the CPU painted) + a submit counter.
- `SNDDMA_GetDMAPos` = `ndspChnGetSamplePos(0) × 2`, wrapped
  into [0, dma.samples).
- `SNDDMA_Shutdown`: wave-buffer clear, `ndspExit`, free.
- All entry points are safe in the not-live state (silence,
  position 0) — the failed/shutdown paths stay honest.

### Class 49 — the audio clock

The programme's rule: mix advances on the AUDIO clock, never
tied to frame rate. Here it holds by construction:
`S_GetSoundtime` derives the engine's sound clock from
`SNDDMA_GetDMAPos()`, which reads the DSP's own consumption
position. The DSP consumes at 22050 Hz whether frames render
at 60 or 6 fps; the mixer paints to catch up to the DSP, not
to the renderer.

### Rate choice

22050 Hz, not the s_khz cvar's 44: it's the engine's own
pre-set on the non-OpenAL path (`S_Init` sets dma.speed=22050
before calling `SNDDMA_Init`), the proven 3DS rate from the
precedent, and half the mixer CPU of 44100 — mixer CPU is
main-core budget this port counts carefully. The requested khz
is logged in SNDINIT; the declared rate stands.

### Enabling

`client_boot.cpp`: the baked cmdline flips to
`+set s_initsound 1` (ship configuration; the gate twins
inherit it). The M5 SOUND CENSUS string and the loadscreen's
sound stage label updated to match — no stale "stubbed" text.

## Witnesses

- `M5B10 SNDINIT ok rate=22050 channels=2 samplebits=16
  samples=8192 chunk=1 buf=... (khz requested=44, ...)` — once
  at engine sound init (during boot, before the menu).
- `M5B10 SNDINIT FAILED ...` — the graceful-absence path.
- `M5B10 SNDSTAT submits=N dmaPos=... dspFramePos=...` — every
  300th submit; dmaPos must advance and wrap in [0,8192),
  dspFramePos in [0,4096).
- `M5B10 SNDSHUTDOWN ok submits=N` on exit.

## Gate (Azahar, 2026-12-06) — PASS, both paths

- **Graceful absence, proven first:** the first gate boot had
  no dspfirm.cdc in the gate SD → `M5B10 SNDINIT FAILED
  ndspInit rc=0xd880a7fa (khz requested=44)` — and the client
  booted on to the menu silent and healthy, exactly as
  designed. No crash, no fake success.
- **Live backend, proven second:** with Nate's own
  dspfirm.cdc placed at `sdmc:/3ds/dspfirm.cdc` (a copy now
  also sits at ~/user/sdmc/3ds/ so future gate runs pick it up
  automatically): `M5B10 SNDINIT ok rate=22050 channels=2
  samplebits=16 samples=8192 chunk=1 buf=0x1483a380`, and
  SNDSTAT advancing for the whole session — submits 2400 →
  5100+, dmaPos wrapping inside [0,8192), and in every sample
  **dmaPos = 2 × dspFramePos exactly** (4810=2×2405,
  7580=2×3790): Azahar's DSP emulation advances
  `ndspChnGetSamplePos`, the contract math is exact, the audio
  clock moves at the menu while menu sounds paint.
- The creation drive under the ship binary was attempted with
  the caption method and not landed within the bounded window
  (the difficulty-screen focus ring + lossy key delivery ate
  the attempts; the sound gate did not need it — SNDINIT fires
  at boot, SNDSTAT at the menu). **Audibility remains
  hardware-owed, stated so on the card**: the gate proves the
  backend lives and the clock moves; only Nate's console can
  prove it makes noise (menu blips first, then in-game).
