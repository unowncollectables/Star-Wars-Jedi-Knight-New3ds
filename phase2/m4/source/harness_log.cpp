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

void HLogOpen(const char *path) {
  g_logFile = fopen(path, "w");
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

void HLogLayer(const char *line) { HLog("GL %s", line); }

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
