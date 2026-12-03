/*
 * Jedi Knight 3DS — Build 3 (Ghoul2 skinning benchmark v2)
 *
 * The audit-driven re-measurement of the crowd-cliff number. Build 2
 * measured ~6.5 ms/NPC with a work definition the Phase 1 audit showed
 * is not the game's (all surfaces, uniform math, collide-always, SKEL
 * fiction). Build 3 measures the realistic case and the open questions:
 *
 *   CALIB        VFP latency/throughput calibration + clock check
 *   SKEL-REAL    engine-shaped skeleton compose
 *   RENDER-REAL  engine math shape on ON-surface data, all LODs,
 *                plus an 8-NPC crowd mix
 *   RENDER-OPT   asm/C optimised loop (the port's A1 mitigation),
 *                self-checked against RENDER-REAL
 *   COLLIDE-REAL LOD-3 trace transform, priced per event
 *
 * Data: sdmc:/jka/benchdata2.bin (extracted from Nate's own retail
 * .pk3s by tools/extract_benchdata2.py; never committed).
 * Log: sdmc:/jka/build3.log, house style.
 * Conditions: single core, main thread, -O2, VFP scalar, 178MB profile.
 * Runs automatically at boot; no input needed until it says DONE.
 */
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "benchdata2.h"
#include "bench_run3.h"

#define BUILD_NUMBER 3
#define BUILD_TAG "JKP1-SKINBENCH3-178"
#define LOG_PATH "sdmc:/jka/build3.log"
#define DATA_PATH "sdmc:/jka/benchdata2.bin"
#define PORT_DIR "sdmc:/jka"

u32 __ctru_heap_size = 32 * 1024 * 1024;
u32 __ctru_linear_heap_size = 8 * 1024 * 1024;

static int g_log_ok = 0;

static void logline(const char *fmt, ...) {
  char buf[640];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  printf("%s\n", buf);
  gfxFlushBuffers();
  gfxSwapBuffers();
  if (g_log_ok) {
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fprintf(f, "%s\n", buf); fclose(f); }
  }
}

static double now_ms_d(void) { return (double)osGetTime(); }
static unsigned long long tick_d(void) { return svcGetSystemTick(); }
static void br_log(const char *line) { logline("%s", line); }
static void br_progress(const char *what) {
  printf("... %s\n", what);
  gfxFlushBuffers();
  gfxSwapBuffers();
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  gfxInitDefault();
  consoleInit(GFX_TOP, NULL);
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s Ghoul2 skinning benchmark v2\n", BUILD_NUMBER, BUILD_TAG);
  printf("log: %s\n\n", LOG_PATH);

  mkdir(PORT_DIR, 0777);
  {
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fclose(f); g_log_ok = 1; }
  }

  logline("JKA3DS BUILD %d tag=%s rsf-SystemModeExt=178MB", BUILD_NUMBER, BUILD_TAG);
  bool isN3DS = false;
  APT_CheckNew3DS(&isN3DS);
  logline("MODEL new3ds=%d", isN3DS ? 1 : 0);
  logline("CONDITIONS single-core main thread, -O2, VFP scalar, no NEON (ARM11 has none)");
  logline("HEAP app=%u MiB linear=%u MiB (explicit overrides)",
          (unsigned)(__ctru_heap_size >> 20), (unsigned)(__ctru_linear_heap_size >> 20));

  FILE *f = fopen(DATA_PATH, "rb");
  if (!f) {
    logline("DATA %s : NOT FOUND - copy benchdata2.bin into sdmc:/jka/ and relaunch", DATA_PATH);
    logline("BENCH ABORTED (no data)");
  } else {
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = (unsigned char *)malloc(len);
    size_t rd = fread(buf, 1, len, f);
    fclose(f);
    logline("DATA %s : %ld bytes read (%ld expected)", DATA_PATH, (long)rd, len);
    static sk3_model_t models[16];
    int n = (rd == (size_t)len) ? bd2_parse(buf, len, models, 16) : -1;
    if (n < 0) {
      logline("DATA parse FAILED - file is corrupt or wrong version");
      logline("BENCH ABORTED (bad data)");
    } else {
      logline("DATA parsed: %d dataset(s)", n);
      printf("\nBenchmark running - no input needed.\nThis takes a minute or two.\n\n");
      gfxFlushBuffers();
      gfxSwapBuffers();
      br3_run(models, n, now_ms_d, tick_d, br_log, br_progress);
      logline("BENCH DONE");
      bd2_free(models, n);
    }
    free(buf);
  }

  logline("READY - press HOME to test suspend, START to exit cleanly");
  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START) break;
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
  }
  logline("START pressed - process alive after any suspend");
  logline("CLEAN-EXIT markers: closing gfx now");
  gfxExit();
  FILE *lf = fopen(LOG_PATH, "a");
  if (lf) { fprintf(lf, "JKA3DS BUILD %d tag=%s EXIT clean\n", BUILD_NUMBER, BUILD_TAG); fclose(lf); }
  return 0;
}
