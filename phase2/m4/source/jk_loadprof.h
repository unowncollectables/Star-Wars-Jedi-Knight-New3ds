/* JK M5B37 LOADPROF: per-phase load timers (see harness_log.cpp). */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
enum { JKP_FSREAD = 0, JKP_LOOSEMISS = 1, JKP_IMGDECODE = 2, JKP_IMGUPLOAD = 3,
       JKP_ETC1 = 4, JKP_BTMPUMP = 5, JKP_SNDREG = 6, JKP_MODELREG = 7 };
extern unsigned long long jkProfTicks[16];
extern unsigned jkProfCount[16];
extern unsigned long long jkProfLoadStart;
unsigned long long jkProfNow(void);
void jkProfReport(const char *why);
#ifdef __cplusplus
}
#endif
