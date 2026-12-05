#include "harness_log.h"

#include <3ds.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <mutex>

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
    fflush(g_logFile);
  }
}

void HLogLayer(const char *line) { HLog("GL %s", line); }

/* The bottom screen's one live status line. Change-only: a repeat
 * of the current text costs nothing and touches no hardware. The
 * clear+print happens under the log mutex so a status change can
 * never interleave with an in-flight SD write from the other
 * thread. HStatus never writes the SD log — the log keeps the
 * full stream; the screen keeps the one line Nate can read. */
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
  consoleClear();
  printf("%s", g_statusLine);
  fflush(stdout);
}
