#include "harness_log.h"

#include <3ds.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <mutex>

#include "../platform3ds/jk_btm.h" /* M5B14 Lane D: the HStatus sink */

static FILE *g_logFile = NULL;

/* M4-2: HLog is the single choke point for every writer (worker
 * thread running the engine + main loop + GL layer hook).
 * Serialise the whole line (format happens outside the lock; the
 * SD write + flush happen inside one lock hold) so each line lands
 * atomically in the file even with concurrent writers.
 *
 * M5 rung 1 — QUIET SCREENS (Nate, Dec 4, 2026): the printf half
 * of the M4-2 pair is GONE. The bottom-screen libctru console
 * mirrored every line — thousands per load, each one a console
 * render and, once the console filled, a full-screen scroll blit
 * (320x240 CPU copy per line) on the worker thread's critical
 * path, plus the console's own framebuffer/texture RAM. Nate
 * never intervenes from live text; the crews read the SD file.
 * The SD write below is byte-identical to what it always was —
 * only the screen mirror went quiet. The bottom screen now
 * belongs to HStatus (one line) and the loadscreen's LOAD line. */
static std::mutex g_logMutex;

/* JK M5B37 LOGQUIET: a 64 KiB stdio buffer behind the log, so a
 * flush is one big SD write rather than many small ones. */
static char g_logBuf[64 * 1024];
static u64 g_lastFlushTick = 0;
u64 g_jkLogFlushTicks = 0; /* M5B37 LOADPROF: ticks spent in log flushes */
unsigned g_jkLogFlushes = 0;

void HLogOpen(const char *path) {
  g_logFile = fopen(path, "w");
  if (g_logFile) setvbuf(g_logFile, g_logBuf, _IOFBF, sizeof(g_logBuf));
  g_lastFlushTick = svcGetSystemTick();
}

/* M5B37: lines that must reach the card at once, because they may
 * be the last thing a dying build writes. */
static int HLogIsUrgent(const char *b) {
  return strstr(b, "Failed") || strstr(b, "rror") || strstr(b, "ERROR") ||
         strstr(b, "EXIT") || strstr(b, "FATAL") || strstr(b, "SYS-") ||
         strstr(b, "^1") || strstr(b, "abort") || strstr(b, "LOADPROF") || strstr(b, "LOADSTEP") ||
         strstr(b, "MAP REACHED") || strstr(b, "crash");
}

static void HLogFlushLocked(void) {
  u64 t0 = svcGetSystemTick();
  fflush(g_logFile);
  u64 t1 = svcGetSystemTick();
  g_jkLogFlushTicks += t1 - t0;
  g_jkLogFlushes++;
  g_lastFlushTick = t1;
}

void HLogFlush(void) {
  std::lock_guard<std::mutex> lock(g_logMutex);
  if (g_logFile) HLogFlushLocked();
}

void HLog(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  std::lock_guard<std::mutex> lock(g_logMutex);
  if (g_logFile) {
    fprintf(g_logFile, "%s\n", buf);
    /* JK M5B37 LOGQUIET: M5B35's load still flushed ~690 non-GL
     * lines one by one (each Com_Printf is two lines: stamp +
     * text), at ~50-100 ms per SD flush. Now every line waits in
     * the 64 KiB buffer and the card is written at most every
     * 2 s, except urgent lines (errors, exits, the load profile),
     * which flush at once and take the buffer with them. A hard
     * crash can lose up to the last 2 s of ordinary lines. */
    if (HLogIsUrgent(buf) ||
        svcGetSystemTick() - g_lastFlushTick >= (u64)SYSCLOCK_ARM11 * 2) {
      HLogFlushLocked();
    }
    return;
    /* JK M5B29 LOGBATCH: every line used to fflush to the SD card
     * (~50-100 ms each on hardware). The M5B27 load emitted ~7000
     * lines, mostly per-texture "GL jkaGL:" chatter, i.e. several
     * minutes of the load were SD writes. GL-layer lines are now
     * flushed every 128th line; any non-GL line (engine, receipts,
     * deaths) still flushes immediately and takes the buffered GL
     * lines with it, so crash diagnosis keeps its tail. */
    static unsigned s_glPending = 0;
    if (buf[0] == 'G' && buf[1] == 'L' && buf[2] == ' ') {
      if (++s_glPending < 128) return;
    }
    s_glPending = 0;
    fflush(g_logFile);
  }
}

/* JK M5B49 LASTWORDS: a final line written from an abort, terminate or
 * exit path. It must never wait forever: if the dying thread itself holds
 * the log lock (it died inside HLog), the line is dropped rather than
 * freezing the console. */
void HLogLastWords(const char *line) {
  for (int i = 0; i < 50; i++) {
    if (g_logMutex.try_lock()) {
      if (g_logFile) { fprintf(g_logFile, "%s\n", line); HLogFlushLocked(); }
      g_logMutex.unlock();
      return;
    }
    svcSleepThread(2000000LL); /* 2 ms */
  }
}

void HLogLayer(const char *line) { HLog("GL %s", line); }

/* JK M5B37 LOADPROF: where a level load's time goes. Each slot is
 * ticks (268 MHz system ticks) and a call count, added by the code
 * that owns the work. Slots overlap where calls nest (a file read
 * sits inside an image decode), so read each slot on its own, not
 * as a share of a sum. Printed at MAP REACHED and in a death dump. */
extern "C" {
unsigned long long jkProfTicks[16];
unsigned jkProfCount[16];
unsigned long long jkProfLoadStart = 0;
unsigned long long jkProfNow(void) { return svcGetSystemTick(); }
}
static unsigned JKProfMs(unsigned long long t) { return (unsigned)(t / (SYSCLOCK_ARM11 / 1000)); }
extern "C" void jkProfReport(const char *why) {
  static const char *names[] = { "fsread", "loosemiss", "imgdecode", "imgupload", "etc1", "btmpump", "sndreg", "modelreg", "refinit", "sndinit", "uiinit", "cgameinit", "shaderparse", "texcachehit", "texcachewrite", "" };
  unsigned long long now = svcGetSystemTick();
  HLog("M5B37 LOADPROF %s load=%u ms logflush=%u ms in %u flushes", why,
       jkProfLoadStart ? JKProfMs(now - jkProfLoadStart) : 0, JKProfMs(g_jkLogFlushTicks), g_jkLogFlushes);
  for (int i = 0; i < 16; i++) {
    if (!names[i][0]) continue;
    HLog("M5B37 LOADPROF %s %s=%u ms calls=%u", why, names[i], JKProfMs(jkProfTicks[i]), jkProfCount[i]);
  }
}

extern "C" void jkProfStep(int slot, unsigned long long t0, const char *what) {
  unsigned long long now = svcGetSystemTick();
  if (slot >= 0 && slot < 16) { jkProfTicks[slot] += now - t0; jkProfCount[slot]++; }
  HLog("M5B38 LOADSTEP %s ms=%u sinceload=%u", what, JKProfMs(now - t0),
       jkProfLoadStart ? JKProfMs(now - jkProfLoadStart) : 0);
}

/* The bottom screen's one live status line. Change-only: a repeat
 * of the current text costs nothing and touches no hardware.
 *
 * M5B14 Lane D (bottom-ui-impl-spec §2/§7): the libctru console is
 * REPLACED, not coexisted with — its init is deleted from main.cpp
 * and this function's sink is no longer the console.
 * HStatus keeps its signature, its change-only compare and its
 * mutex discipline; the line now feeds the spec UI's status strip
 * via JKBtm_SetStatus (which normalises the legacy boot/menu
 * strings per the impl spec §7 disposition table). HStatus never
 * writes the SD log — the log keeps the full stream; the screen
 * keeps the one line Nate can read. No caller was rewritten. */
static char g_statusLine[128] = "";

void HStatus(const char *fmt, ...) {
  char buf[sizeof(g_statusLine)];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  std::lock_guard<std::mutex> lock(g_logMutex);
  if (strcmp(buf, g_statusLine) == 0) {
    return;
  }
  strncpy(g_statusLine, buf, sizeof(g_statusLine) - 1);
  g_statusLine[sizeof(g_statusLine) - 1] = 0;
  JKBtm_SetStatus(g_statusLine);
}
