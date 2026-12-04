#include "harness_log.h"

#include <stdio.h>
#include <stdarg.h>
#include <mutex>

static FILE *g_logFile = NULL;

/* M4-2: HLog is the single choke point for every writer (worker
 * thread running the engine + main loop + GL layer hook). The
 * bottom-screen libctru console garbled lines when the worker and
 * main threads printf'd concurrently — unlocked multi-thread printf
 * interleaves mid-line. Serialise the whole line (format happens
 * outside the lock; console print + SD write + flush happen inside
 * one lock hold) so each line lands atomically on both sinks and
 * the SD log stays byte-identical to the console stream. */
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
  printf("%s\n", buf);
  if (g_logFile) {
    fprintf(g_logFile, "%s\n", buf);
    fflush(g_logFile);
  }
}

void HLogLayer(const char *line) { HLog("GL %s", line); }
