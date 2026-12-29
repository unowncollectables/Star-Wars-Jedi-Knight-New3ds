/* JK M5B37 LOADPROF: per-phase load timers (see harness_log.cpp). */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
enum { JKP_FSREAD = 0, JKP_LOOSEMISS = 1, JKP_IMGDECODE = 2, JKP_IMGUPLOAD = 3,
       JKP_ETC1 = 4, JKP_BTMPUMP = 5, JKP_SNDREG = 6, JKP_MODELREG = 7,
       JKP_REFINIT = 8, JKP_SNDINIT = 9, JKP_UIINIT = 10, JKP_CGAMEINIT = 11,
       JKP_SHADERPARSE = 12, JKP_PNGDECODE = 13, JKP_JPGDECODE = 14, /* M5B43: 13 = texcache hit, 14 = texcache write */
       JKP_UISTEP = 15 };
extern unsigned long long jkProfTicks[16];
extern unsigned jkProfCount[16];
extern unsigned long long jkProfLoadStart;
unsigned long long jkProfNow(void);
void jkProfReport(const char *why);
/* adds now-t0 to slot and logs "M5B38 LOADSTEP <what> ms=<n>" */
void jkProfStep(int slot, unsigned long long t0, const char *what);
#ifdef __cplusplus
}
#endif
