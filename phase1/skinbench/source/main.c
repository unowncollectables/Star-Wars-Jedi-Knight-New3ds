/*
 * Jedi Knight 3DS — Build 2 (Ghoul2 skinning benchmark, CPU-only)
 *
 * Prices the port's #1 risk — the Ghoul2 crowd cliff (plan §2.3 Spike B,
 * research round2 task6) — on real hardware, without needing the
 * renderer. It loads REAL character-model vertex data (positions,
 * normals, bone indices, weights; LOD 0) extracted at build time from
 * Nate's own retail .pk3s by tools/extract_benchdata.py, and times the
 * three Ghoul2 transform stages per rendered frame for crowds of
 * 1 / 4 / 6 / 8 NPCs:
 *
 *   SKEL    skeleton palette compose (per NPC)
 *   RENDER  render skin, pos+normal (per NPC)
 *   COLLIDE collision re-transform, pos-only into a 5-float stride —
 *           the hidden second skinning pass saber traces pay for
 *   TOTAL   the sum: the Ghoul2 skinning bill for that crowd size
 *
 * plus a derived line scaling TOTAL to the census planning number of
 * 3,000 verts/NPC (cost is linear in vertices).
 *
 * Data file: sdmc:/jka/benchdata.bin (supplied with the build; it is
 * extracted from Nate's own game data and is never committed to the
 * repo — the extractor tool is what ships).
 * Log: sdmc:/jka/build2.log, house style, flush per line.
 *
 * Conditions: single core, main thread, -O2, VFP scalar float (the
 * ARM11 has no NEON — the same conditions the engine will run under).
 * Runs automatically at boot; no input needed until it says DONE.
 */
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "benchdata.h"
#include "bench_run.h"

#define BUILD_NUMBER 2
#define BUILD_TAG "JKP1-SKINBENCH-178"
#define LOG_PATH "sdmc:/jka/build2.log"
#define DATA_PATH "sdmc:/jka/benchdata.bin"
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
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s Ghoul2 skinning benchmark\n", BUILD_NUMBER, BUILD_TAG);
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

  /* load the extracted model data */
  FILE *f = fopen(DATA_PATH, "rb");
  if (!f) {
    logline("DATA %s : NOT FOUND - copy benchdata.bin into sdmc:/jka/ and relaunch", DATA_PATH);
    logline("BENCH ABORTED (no data)");
  } else {
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = (unsigned char *)malloc(len);
    size_t rd = fread(buf, 1, len, f);
    fclose(f);
    logline("DATA %s : %ld bytes read (%u expected)", DATA_PATH, (long)rd, (unsigned)len);
    static sk_model_t models[8];
    int n = (rd == (size_t)len) ? bd_parse(buf, len, models, 8) : -1;
    if (n < 0) {
      logline("DATA parse FAILED - file is corrupt or wrong version");
      logline("BENCH ABORTED (bad data)");
    } else {
      logline("DATA parsed: %d model(s)", n);
      printf("\nBenchmark running - no input needed.\nThis takes a minute or two.\n\n");
      gfxFlushBuffers();
      gfxSwapBuffers();
      br_run(models, n, now_ms_d, br_log, br_progress);
      logline("BENCH DONE");
      bd_free(models, n);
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
