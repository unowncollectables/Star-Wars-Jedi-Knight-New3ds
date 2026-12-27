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
static std::mutex g_logMutex;	/* the front buffer below, and HStatus */
static std::mutex g_fileMutex;	/* the FILE and the back buffer; taken before g_logMutex */

/* JK M5B37 LOGQUIET kept the log in a 64 KiB stdio buffer and wrote it
 * to the card at most every 2 s, but the write ran on whichever thread
 * logged: in play that was the game thread, and on the console a write
 * costs ~51 ms (M5B58: 4415 ms in 87 flushes), so play paused every
 * couple of seconds whenever a line (a button change is one) had been
 * logged.
 *
 * JK M5B60 LOGWRITER: lines now go into a 64 KiB front buffer in memory;
 * a writer thread on the same core, one priority step below the game,
 * swaps it out and writes it to the card at most every 2 s. The card
 * write is a wait on the file system, so the game runs during it.
 * Urgent lines (errors, exits, the load profile) still write at once
 * on the thread that logged them, as before, and a full front buffer
 * is written by its logger too, so nothing is ever dropped. */
static char g_logFront[64 * 1024];
static char g_logBack[64 * 1024];
static size_t g_logFrontLen = 0;
static u64 g_lastFlushTick = 0;
u64 g_jkLogFlushTicks = 0;	/* M5B37 LOADPROF: ticks spent in card writes (any thread) */
unsigned g_jkLogFlushes = 0;
u64 g_jkLogSyncTicks = 0;	/* M5B60: of those, ticks a logging thread waited itself */
unsigned g_jkLogSyncFlushes = 0;
static volatile unsigned g_jkLogLines = 0;	/* M5B61 HANGWATCH: lines logged, any thread */
static Thread g_logThread = NULL;
static LightEvent g_logWake;
static volatile bool g_logThreadQuit = false;

/* Write out whatever is in the front buffer. Caller holds g_fileMutex
 * and not g_logMutex. */
static void HLogDrainFileLocked(bool sync) {
  size_t n;
  {
    std::lock_guard<std::mutex> lock(g_logMutex);
    n = g_logFrontLen;
    if (n) memcpy(g_logBack, g_logFront, n);
    g_logFrontLen = 0;
    g_lastFlushTick = svcGetSystemTick();
  }
  if (!n || !g_logFile) return;
  u64 t0 = svcGetSystemTick();
  fwrite(g_logBack, 1, n, g_logFile);
  fflush(g_logFile);
  u64 t1 = svcGetSystemTick();
  g_jkLogFlushTicks += t1 - t0;
  g_jkLogFlushes++;
  if (sync) { g_jkLogSyncTicks += t1 - t0; g_jkLogSyncFlushes++; }
}

static void HLogDrainSync(void) {
  std::lock_guard<std::mutex> lock(g_fileMutex);
  HLogDrainFileLocked(true);
}

static void HLogWriterMain(void *) {
  while (!g_logThreadQuit) {
    LightEvent_WaitTimeout(&g_logWake, 2000000000LL);
    if (g_logThreadQuit) break;
    bool due;
    {
      std::lock_guard<std::mutex> lock(g_logMutex);
      due = g_logFrontLen && (svcGetSystemTick() - g_lastFlushTick >= (u64)SYSCLOCK_ARM11 * 2);
    }
    if (due) {
      std::lock_guard<std::mutex> lock(g_fileMutex);
      HLogDrainFileLocked(false);
    }
  }
}

void HLogOpen(const char *path) {
  g_logFile = fopen(path, "w");
  if (g_logFile) setvbuf(g_logFile, NULL, _IONBF, 0);	/* the front buffer is the batching now */
  g_lastFlushTick = svcGetSystemTick();
  if (g_logFile && !g_logThread) {
    LightEvent_Init(&g_logWake, RESET_ONESHOT);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (prio > 0x3e) prio = 0x3e;
    g_logThread = threadCreate(HLogWriterMain, NULL, 16 * 1024, (int)prio + 1, -2, false);
  }
}

/* M5B37: lines that must reach the card at once, because they may
 * be the last thing a dying build writes. */
static int HLogIsUrgent(const char *b) {
  return strstr(b, "Failed") || strstr(b, "rror") || strstr(b, "ERROR") ||
         strstr(b, "EXIT") || strstr(b, "FATAL") || strstr(b, "SYS-") ||
         strstr(b, "^1") || strstr(b, "abort") || strstr(b, "LOADPROF") || strstr(b, "LOADSTEP") ||
         strstr(b, "MAP REACHED") || strstr(b, "crash");
}

void HLogFlush(void) {
  if (g_logFile) HLogDrainSync();
}

void HLog(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  int len = vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
  va_end(ap);
  if (len < 0) return;
  if (len > (int)sizeof(buf) - 2) len = (int)sizeof(buf) - 2;
  buf[len] = 0;
  if (!g_logFile) return;
  const bool urgent = HLogIsUrgent(buf) != 0;
  buf[len++] = '\n';
  buf[len] = 0;
  for (int tries = 0; tries < 2; tries++) {
    bool wake = false, appended = false;
    {
      std::lock_guard<std::mutex> lock(g_logMutex);
      if (g_logFrontLen + (size_t)len <= sizeof(g_logFront)) {
        g_jkLogLines = g_jkLogLines + 1;
        memcpy(g_logFront + g_logFrontLen, buf, (size_t)len);
        g_logFrontLen += (size_t)len;
        appended = true;
        wake = !urgent && (svcGetSystemTick() - g_lastFlushTick >= (u64)SYSCLOCK_ARM11 * 2);
      }
    }
    if (appended) {
      if (urgent || !g_logThread) {
        if (urgent || wake) HLogDrainSync();
      } else if (wake) {
        LightEvent_Signal(&g_logWake);
      }
      return;
    }
    HLogDrainSync();	/* front buffer full: write it here, then add the line */
  }
}

/* JK M5B49 LASTWORDS: a final line written from an abort, terminate or
 * exit path. It must never wait forever: if the dying thread itself holds
 * a log lock (it died inside HLog), the line is dropped rather than
 * freezing the console. */
void HLogLastWords(const char *line) {
  /* M5B61: up to 300 ms (was 100), since the writer thread may be in the
   * middle of an SD write (~50 ms on the console) when the last words come */
  for (int i = 0; i < 150; i++) {
    if (g_fileMutex.try_lock()) {
      if (g_logMutex.try_lock()) {
        size_t n = strlen(line);
        if (n > sizeof(g_logFront) - 1) n = sizeof(g_logFront) - 1;
        const bool fits = g_logFrontLen + n + 1 <= sizeof(g_logFront);
        g_logMutex.unlock();
        if (!fits) HLogDrainFileLocked(true);	/* write what is waiting first */
        {
          std::lock_guard<std::mutex> lock(g_logMutex);
          if (g_logFrontLen + n + 1 <= sizeof(g_logFront)) {
            memcpy(g_logFront + g_logFrontLen, line, n);
            g_logFrontLen += n;
            g_logFront[g_logFrontLen++] = '\n';
          }
        }
        HLogDrainFileLocked(true);
        g_fileMutex.unlock();
        return;
      }
      g_fileMutex.unlock();
    }
    svcSleepThread(2000000LL); /* 2 ms */
  }
}

void HLogLayer(const char *line) { HLog("GL %s", line); }

/* JK M5B61 HANGWATCH: what the game thread is doing, for the watchdog in
 * main.cpp. Each mark is two stores; the sequence number moves on every
 * mark, so a watchdog that sees the same number for seconds knows the
 * game thread has not passed a mark since. */
static const char *volatile g_jkStage = "boot";
static volatile unsigned g_jkStageSeq = 0;
static volatile u64 g_jkStageTick = 0;
extern "C" void JK_Stage(const char *what) {
  g_jkStage = what;
  g_jkStageTick = svcGetSystemTick();
  g_jkStageSeq = g_jkStageSeq + 1;
}
extern "C" const char *JK_StageGet(unsigned *seq, unsigned long long *tick) {
  if (seq) *seq = g_jkStageSeq;
  if (tick) *tick = g_jkStageTick;
  return g_jkStage;
}
/* Writes one line and everything waiting, now, from a thread other than
 * the logging ones; gives up (returns 0) if a log lock stays held, as the
 * line may be about a thread stuck holding it. */
extern "C" int HLogTryWriteNow(const char *line) {
  for (int i = 0; i < 25; i++) {
    if (g_fileMutex.try_lock()) {
      if (g_logMutex.try_lock()) {
        size_t n = strlen(line);
        if (n > 900) n = 900;
        const bool fits = g_logFrontLen + n + 1 <= sizeof(g_logFront);
        g_logMutex.unlock();
        if (!fits) HLogDrainFileLocked(true);
        {
          std::lock_guard<std::mutex> lock(g_logMutex);
          if (g_logFrontLen + n + 1 <= sizeof(g_logFront)) {
            memcpy(g_logFront + g_logFrontLen, line, n);
            g_logFrontLen += n;
            g_logFront[g_logFrontLen++] = '\n';
          }
        }
        HLogDrainFileLocked(true);
        g_fileMutex.unlock();
        return 1;
      }
      g_fileMutex.unlock();
    }
    svcSleepThread(2000000LL);
  }
  return 0;
}
extern "C" unsigned HLogPendingBytes(void) { return (unsigned)g_logFrontLen; }
extern "C" unsigned HLogLineCount(void) { return g_jkLogLines; }
static volatile int g_jkInLoad = 0, g_jkPlayedOnce = 0;
static volatile unsigned g_jkFramesDone = 0;
extern "C" void JK_SetInLoad(int on) { g_jkInLoad = on; if (!on) g_jkPlayedOnce = 1; }
extern "C" int JK_InLoad(void) { return g_jkInLoad; }
extern "C" int JK_PlayedOnce(void) { return g_jkPlayedOnce; }
extern "C" void JK_FrameDone(void) { g_jkFramesDone = g_jkFramesDone + 1; }
extern "C" unsigned JK_FramesDone(void) { return g_jkFramesDone; }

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
  HLog("M5B37 LOADPROF %s load=%u ms logflush=%u ms in %u flushes (M5B60 LOGWRITER: %u ms in %u of them waited on by the logging thread)", why,
       jkProfLoadStart ? JKProfMs(now - jkProfLoadStart) : 0, JKProfMs(g_jkLogFlushTicks), g_jkLogFlushes,
       JKProfMs(g_jkLogSyncTicks), g_jkLogSyncFlushes);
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
