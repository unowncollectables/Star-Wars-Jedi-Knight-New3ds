/*
 * Jedi Knight 3DS — Build 1 (Phase 1 platform probe, 178 MB profile)
 *
 * This is NOT the game. It is the platform skeleton the port stands on,
 * the JK twin of Serious Sam's Build 0 probe:
 *   - SD logging in house style (build number in the run header, flush
 *     per line so a crash or forced power-off never loses the record)
 *   - the memory-mode measurement set (APPMEMALLOC via RESLIMIT_COMMIT,
 *     heap sizes, linear free, largest-malloc probe) with an explicit
 *     verdict line against the 178 MB profile the port is planned on
 *     (ioQuake3DS's shipped RSF uses the same SystemModeExt — round2
 *     task3; the plan's "176 MB" wording resolves to this same mode)
 *   - the SD data-mount check: lists the .pk3 files in sdmc:/jka/base/
 *     exactly the way the real port will mount the user's own JKA data
 *   - HOME suspend/resume survival markers (READY -> START)
 *
 * SD layout defined by this build (the port's layout from here on):
 *   sdmc:/jka/            port folder (logs live here)
 *   sdmc:/jka/base/       the user's own assets0-3.pk3 go here
 *   sdmc:/jka/build1.log  this build's log
 */
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <dirent.h>
#include <sys/stat.h>

#define BUILD_NUMBER 1
#define BUILD_TAG "JKP1-PROBE-178"
#define LOG_PATH "sdmc:/jka/build1.log"
#define PORT_DIR "sdmc:/jka"
#define DATA_DIR "sdmc:/jka/base"
#define EXPECTED_COMMIT_178 (186646528LL) /* 178.0 MiB */

/* Explicit heap overrides: same modest values as the Sam probe so the
 * free-memory readings are comparable across the two projects. */
u32 __ctru_heap_size = 16 * 1024 * 1024;
u32 __ctru_linear_heap_size = 8 * 1024 * 1024;

static int g_log_ok = 0;
static u64 g_t0 = 0;

static void logline(const char *fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  printf("%s\n", buf);
  if (g_log_ok) {
    /* open/write/close per line: a hang loses nothing already written */
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fprintf(f, "%s\n", buf); fclose(f); }
  }
}

static u64 now_ms(void) { return osGetTime(); }

/* largest single malloc that succeeds, binary probe, capped */
static size_t malloc_probe(size_t cap) {
  size_t lo = 0, hi = cap;
  while (lo + (1 << 20) <= hi) {
    size_t mid = lo + (hi - lo) / 2;
    void *p = malloc(mid);
    if (p) { memset(p, 0xA5, 1); free(p); lo = mid; }
    else hi = mid - 1;
  }
  return lo;
}

static void scan_data_dir(void) {
  DIR *d = opendir(DATA_DIR);
  if (!d) {
    logline("DATA-DIR %s : NOT FOUND (the build creates it; copy your assets*.pk3 there)", DATA_DIR);
    return;
  }
  logline("DATA-DIR %s : open", DATA_DIR);
  int ct = 0;
  long long total = 0;
  struct dirent *e;
  while ((e = readdir(d)) != NULL) {
    const char *n = e->d_name;
    size_t len = strlen(n);
    if (len > 4 && strcasecmp(n + len - 4, ".pk3") == 0) {
      char path[512];
      snprintf(path, sizeof(path), "%s/%s", DATA_DIR, n);
      struct stat st;
      long long sz = (stat(path, &st) == 0) ? (long long)st.st_size : -1;
      logline("DATA-PK3 %s %lld bytes", n, sz);
      if (sz > 0) total += sz;
      ct++;
    }
  }
  closedir(d);
  logline("DATA-PK3-COUNT %d (retail JKA set is 4: assets0-3.pk3)", ct);
  logline("DATA-PK3-TOTAL %lld bytes", total);
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  g_t0 = now_ms();

  gfxInitDefault();
  consoleInit(GFX_TOP, NULL);
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s platform probe\n", BUILD_NUMBER, BUILD_TAG);
  printf("log: %s\n\n", LOG_PATH);

  /* make sure the port folders exist */
  mkdir(PORT_DIR, 0777);
  mkdir(DATA_DIR, 0777);
  {
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fclose(f); g_log_ok = 1; }
  }

  logline("JKA3DS BUILD %d tag=%s rsf-SystemModeExt=178MB", BUILD_NUMBER, BUILD_TAG);

  bool isN3DS = false;
  APT_CheckNew3DS(&isN3DS);
  logline("MODEL new3ds=%d", isN3DS ? 1 : 0);

  /* memory mode verdict numbers */
  Handle resLimit = 0;
  if (R_SUCCEEDED(svcGetResourceLimit(&resLimit, CUR_PROCESS_HANDLE))) {
    ResourceLimitType names[1] = { RESLIMIT_COMMIT };
    s64 lim[1] = {0}, cur[1] = {0};
    if (R_SUCCEEDED(svcGetResourceLimitLimitValues(lim, resLimit, names, 1))) {
      logline("APPMEMALLOC limit (RESLIMIT_COMMIT) = %lld bytes (%.1f MiB)", lim[0], lim[0] / 1048576.0);
      logline("APPMEMALLOC verdict = %s",
              lim[0] == EXPECTED_COMMIT_178 ? "MATCHES 178MB PROFILE (CIA/RSF took effect)"
                                            : "NOT 178MB (running as .3dsx, or the profile did not take)");
    }
    if (R_SUCCEEDED(svcGetResourceLimitCurrentValues(cur, resLimit, names, 1)))
      logline("APPMEMALLOC current at start = %lld bytes (%.1f MiB)", cur[0], cur[0] / 1048576.0);
    svcCloseHandle(resLimit);
  } else {
    logline("APPMEMALLOC read FAILED");
  }
  logline("HEAP app=%u MiB linear=%u MiB (explicit overrides)",
          (unsigned)(__ctru_heap_size >> 20), (unsigned)(__ctru_linear_heap_size >> 20));
  logline("LINEAR-FREE after init = %u bytes (%.1f MiB)",
          (unsigned)linearSpaceFree(), linearSpaceFree() / 1048576.0);

  size_t probe = malloc_probe(220u * 1024 * 1024);
  logline("MALLOC-PROBE largest single malloc = %u bytes (%.1f MiB)", (unsigned)probe, probe / 1048576.0);

  Result ndspRes = ndspInit();
  logline("NDSP init = 0x%08lX (%s)", (unsigned long)ndspRes, R_SUCCEEDED(ndspRes) ? "ok" : "FAILED");

  scan_data_dir();

  logline("ELAPSED main->READY = %llu ms", (unsigned long long)(now_ms() - g_t0));
  logline("READY - press HOME to test suspend, START to exit cleanly");

  while (aptMainLoop()) {
    hidScanInput();
    u32 down = hidKeysDown();
    if (down & KEY_START) break;
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
  }

  logline("START pressed at elapsed %llu ms - process alive after any suspend",
          (unsigned long long)(now_ms() - g_t0));
  logline("CLEAN-EXIT markers: closing ndsp/gfx now");
  if (R_SUCCEEDED(ndspRes)) ndspExit();
  gfxExit();
  /* final line written directly, gfx is gone */
  FILE *f = fopen(LOG_PATH, "a");
  if (f) { fprintf(f, "JKA3DS BUILD %d tag=%s EXIT clean\n", BUILD_NUMBER, BUILD_TAG); fclose(f); }
  return 0;
}
