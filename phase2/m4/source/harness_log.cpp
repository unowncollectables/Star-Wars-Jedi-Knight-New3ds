#include "harness_log.h"

#include <stdio.h>
#include <stdarg.h>

static FILE *g_logFile = NULL;

void HLogOpen(const char *path) {
  g_logFile = fopen(path, "w");
}

void HLog(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  printf("%s\n", buf);
  if (g_logFile) {
    fprintf(g_logFile, "%s\n", buf);
    fflush(g_logFile);
  }
}

void HLogLayer(const char *line) { HLog("GL %s", line); }
