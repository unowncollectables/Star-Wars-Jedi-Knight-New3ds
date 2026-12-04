/* framet.cpp — storage for the Build 12 FRAMET section timers.
 * Declarations and section semantics: rd-vanilla/jka_framet.h.
 * Mirrors the G2COST pattern (accumulators defined in one TU,
 * externed by the renderer TUs that bracket and by the harness
 * TU that prints/resets). */
#include "jka_framet.h"

#ifdef __3DS__
extern "C" {
volatile unsigned long long jkaFtTicks[JKA_FT_N];
volatile unsigned int jkaFtSurfs[JKA_FT_N];

void jkaFtReset(void) {
  for (int i = 0; i < JKA_FT_N; i++) {
    jkaFtTicks[i] = 0;
    jkaFtSurfs[i] = 0;
  }
}
}
#endif
