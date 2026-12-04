/* M4 platform3ds — sound backend seam (scope M5), M4-1 depth:
 * null SNDDMA_* + the baked `+set s_initsound 0`, which makes S_Init
 * return early after cvar registration (snd_dma.cpp). The mixer
 * above this contract is in-engine and portable; OpenAL/EAX is
 * compiled out by never defining USE_OPENAL (it is MSVC-only in
 * snd_local.h). The real NDSP backend is M4-4 scope.
 *
 * Honesty: SNDDMA_Init returns qfalse (no DMA device) rather than
 * faking a working one, and every entry point logs once. If any code
 * path ignores s_initsound and drives the DMA contract anyway, it
 * gets silence + a GetDMAPos that never advances — visible in logs,
 * never a lie about audio playing. */
#include "qcommon/q_shared.h"
#include "../source/harness_log.h"

static bool s_loggedInit = false;
static bool s_loggedSubmit = false;

qboolean SNDDMA_Init(int sampleFrequencyInKHz) {
	(void)sampleFrequencyInKHz;
	if (!s_loggedInit) { s_loggedInit = true; HLog("STUB SNDDMA_Init: null backend (M4-1; NDSP is M4-4) — returning qfalse"); }
	return qfalse;
}
int SNDDMA_GetDMAPos(void) { return 0; }
void SNDDMA_Shutdown(void) { HLog("STUB SNDDMA_Shutdown: null backend"); }
void SNDDMA_BeginPainting(void) {}
void SNDDMA_Submit(void) {
	if (!s_loggedSubmit) { s_loggedSubmit = true; HLog("STUB SNDDMA_Submit: null backend discards mixed audio (M4-1 silence)"); }
}
