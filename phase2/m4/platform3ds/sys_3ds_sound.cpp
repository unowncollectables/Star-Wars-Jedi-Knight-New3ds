/* M5B10 — the NDSP sound backend (replaces the M4-1 null stub).
 *
 * Shape (the ioQuake3DS ctr_snd.c precedent, GPL-2.0, same engine
 * family — reimplemented here against JKA's SNDDMA contract):
 * the engine's own mixer paints interleaved stereo PCM16 into
 * dma.buffer; one NDSP wave buffer loops over that whole buffer
 * on channel 0 and the DSP plays it continuously. There is no
 * second mix stage and no copy: SNDDMA_Submit only flushes the
 * CPU cache so the DSP sees the freshly painted samples.
 *
 * Class 49 (the programme's audio rule): the mix advances on
 * the AUDIO clock, never the frame rate. That holds here by
 * construction — S_GetSoundtime derives the engine's sound
 * clock from SNDDMA_GetDMAPos(), and GetDMAPos reads the DSP's
 * own sample position (ndspChnGetSamplePos). The DSP consumes
 * at 22050 Hz regardless of how fast or slow frames render.
 *
 * Rate: 22050 Hz stereo PCM16 — the engine's own pre-set
 * (S_Init sets dma.speed=22050 before SNDDMA_Init on the
 * non-OpenAL path), the proven 3DS rate, and half the mixer
 * CPU of 44100. The s_khz cvar's request is logged, not taken:
 * dma.speed is what the mixer actually paints for, and it is
 * set to 22050 here.
 *
 * Buffer: 4096 frames (8192 interleaved samples, 16 KiB in
 * linear memory) — ~186 ms of audio in flight.
 *
 * Graceful absence: if ndspInit fails (e.g. no DSP firmware
 * dump on the SD card) or the linear allocation fails,
 * SNDDMA_Init returns qfalse and the engine runs silent,
 * logged — never a fake success. Entry points stay safe to
 * call in the failed/shut-down state (silence, position 0).
 *
 * Witnesses: "M5B16 SNDINIT" once per successful init (rate,
 * samples, chunk, buffer), "M5B16 SNDSTAT" every 300th submit
 * (DMA position in samples, DSP frame position, submit count).
 */
#include "qcommon/q_shared.h"
#include "client/snd_local.h" /* dma_t + extern dma_t dma */
#include "../source/harness_log.h"
#include <3ds.h>
#include <string.h>

#define JKA_SND_RATE      22050
/* M5B66 SNDRING: 16384 frames (~743 ms, 64 KiB) instead of 4096 (~186 ms).
 * The mixer paints up to 200 ms ahead (s_mixahead), which the 186 ms ring
 * cut short, and any frame longer than the ring replayed old sound; the
 * mixer now also silences everything past what it painted
 * (snd_dma.cpp), so a frame longer than 200 ms gives a short gap of
 * silence instead of a stretch of stale sound. */
#define JKA_SND_FRAMES    16384
#define JKA_SND_CHANNELS  2

static bool        s_sndLive = false;
static short      *s_sndBuf = NULL; /* linearAlloc'd, JKA_SND_FRAMES*2 samples */
static ndspWaveBuf s_waveBuf;
static unsigned    s_submits = 0;
/* M5B14 exit funnel (exit-funnel-final.md §3 item 3): set as
 * SNDDMA_Shutdown()'s FIRST statement, set-once for the process
 * lifetime — it means "has run", not "completed cleanly", so the
 * funnel in client_boot.cpp never calls the shutdown twice on a
 * half-torn-down backend. No other function sets or clears it. */
static int         s_snddmaShutdownRun = 0;

qboolean SNDDMA_Init(int sampleFrequencyInKHz) {
	if (s_sndLive) {
		HLog("M5B19 SNDINIT already live (re-init ignored)");
		return qtrue;
	}
	Result rc = ndspInit();
	if (R_FAILED(rc)) {
		HLog("M5B19 SNDINIT FAILED ndspInit rc=0x%08lx (khz requested=%d) - engine runs silent; on hardware this usually means sdmc:/3ds/dspfirm.cdc is missing",
		     (unsigned long)rc, sampleFrequencyInKHz);
		return qfalse;
	}
	s_sndBuf = (short *)linearAlloc(JKA_SND_FRAMES * JKA_SND_CHANNELS * sizeof(short));
	if (!s_sndBuf) {
		HLog("M5B19 SNDINIT FAILED linearAlloc(%d bytes) - engine runs silent",
		     JKA_SND_FRAMES * JKA_SND_CHANNELS * (int)sizeof(short));
		ndspExit();
		return qfalse;
	}
	memset(s_sndBuf, 0, JKA_SND_FRAMES * JKA_SND_CHANNELS * sizeof(short));
	DSP_FlushDataCache(s_sndBuf, JKA_SND_FRAMES * JKA_SND_CHANNELS * sizeof(short));

	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	ndspChnReset(0);
	ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
	ndspChnSetRate(0, (float)JKA_SND_RATE);
	ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);

	memset(&s_waveBuf, 0, sizeof(s_waveBuf));
	s_waveBuf.data_vaddr = s_sndBuf;
	s_waveBuf.nsamples = JKA_SND_FRAMES; /* per-channel frames */
	s_waveBuf.looping = true;
	ndspChnWaveBufAdd(0, &s_waveBuf);

	dma.samplebits = 16;
	dma.speed = JKA_SND_RATE;
	dma.channels = JKA_SND_CHANNELS;
	dma.samples = JKA_SND_FRAMES * JKA_SND_CHANNELS; /* interleaved total */
	dma.submission_chunk = 1;
	dma.buffer = (byte *)s_sndBuf;

	s_submits = 0;
	s_sndLive = true;
	HLog("M5B19 SNDINIT ok rate=%d channels=%d samplebits=%d samples=%d chunk=%d buf=%p (khz requested=%d, declared rate stands)",
	     dma.speed, dma.channels, dma.samplebits, dma.samples,
	     dma.submission_chunk, (void *)dma.buffer, sampleFrequencyInKHz);
	return qtrue;
}

int SNDDMA_GetDMAPos(void) {
	if (!s_sndLive) return 0;
	/* DSP position is in per-channel frames; the engine's
	 * contract is interleaved samples in [0, dma.samples). */
	return (int)(ndspChnGetSamplePos(0) * JKA_SND_CHANNELS) % dma.samples;
}

void SNDDMA_BeginPainting(void) {
	/* The engine paints straight into dma.buffer; nothing to
	 * stage on this backend. */
}

void SNDDMA_Submit(void) {
	if (!s_sndLive) return;
	DSP_FlushDataCache(s_sndBuf, JKA_SND_FRAMES * JKA_SND_CHANNELS * sizeof(short));
	s_submits++;
	if ((s_submits % 300) == 0) {
		HLog("M5B19 SNDSTAT submits=%u dmaPos=%d dspFramePos=%u",
		     s_submits, SNDDMA_GetDMAPos(),
		     (unsigned)ndspChnGetSamplePos(0));
	}
}

/* M5B14: read-only query for the exit-receipts funnel — returns
 * s_snddmaShutdownRun. No side effects. (No shared header in the
 * tree declares the SNDDMA entry points; the funnel declares
 * this and SNDDMA_Shutdown() at its call site in client_boot.cpp.) */
int SNDDMA_HasShutdownRun(void) {
	return s_snddmaShutdownRun;
}

void SNDDMA_Shutdown(void) {
	s_snddmaShutdownRun = 1;	/* M5B14: FIRST statement — see above */
	if (!s_sndLive) {
		HLog("M5B19 SNDSHUTDOWN (was not live)");
		return;
	}
	ndspChnWaveBufClear(0);
	ndspExit();
	if (s_sndBuf) {
		linearFree(s_sndBuf);
		s_sndBuf = NULL;
	}
	if (dma.buffer) dma.buffer = NULL;
	s_sndLive = false;
	HLog("M5B19 SNDSHUTDOWN ok submits=%u", s_submits);
}
