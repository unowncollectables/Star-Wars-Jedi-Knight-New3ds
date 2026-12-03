/*
 * host_bench.c — x86-64 pre-measure of the Ghoul2 skinning benchmark.
 *
 * Runs the exact bench_run.h loop that the New 3DS build runs, on this
 * machine's desktop CPU. Its numbers are NOT hardware evidence — they
 * exist to (a) prove the harness code works end to end, (b) verify the
 * extracted data loads and skins without blowing up, and (c) give a
 * checksum the on-device run can be compared against (same input, same
 * math; float sums may differ in the last digits across FPUs).
 *
 * Build: gcc -O2 -fno-fast-math -o host_bench host_bench.c -lm
 * Run:   ./host_bench <benchdata.bin>
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../skinbench/source/benchdata.h"
#include "../skinbench/source/bench_run.h"

static double now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}
static void log_line(const char *line) { puts(line); fflush(stdout); }

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: host_bench <benchdata.bin>\n"); return 1; }
  FILE *f = fopen(argv[1], "rb");
  if (!f) { perror("open"); return 1; }
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  fseek(f, 0, SEEK_SET);
  unsigned char *buf = malloc(len);
  if (fread(buf, 1, len, f) != (size_t)len) { fprintf(stderr, "short read\n"); return 1; }
  fclose(f);

  static sk_model_t models[8];
  int n = bd_parse(buf, len, models, 8);
  if (n < 0) { fprintf(stderr, "benchdata parse failed\n"); return 1; }
  printf("HOST-PREMEASURE (x86-64 desktop CPU - NOT 3DS hardware evidence)\n");
  br_run(models, n, now_ms, log_line, NULL);
  bd_free(models, n);
  free(buf);
  return 0;
}
