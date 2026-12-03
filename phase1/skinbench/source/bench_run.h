/*
 * bench_run.h — the measurement loop, shared verbatim by the host
 * pre-measure (tools/host_bench.c) and the New 3DS build (source/main.c)
 * so the two runs differ only in the clock and the CPU underneath.
 *
 * For each model x NPC count {1,4,6,8} it times, per rendered frame:
 *   SKEL    skeleton palette compose, once per NPC
 *   RENDER  render skin (pos+normal), once per NPC
 *   COLLIDE collision re-transform (pos only, 5-float stride), per NPC
 *   TOTAL   SKEL+RENDER+COLLIDE — the Ghoul2 skinning bill for the crowd
 * plus a derived line scaling TOTAL to the census planning number of
 * 3,000 verts/NPC (skinning cost is linear in vertices; task6 §3).
 *
 * Reps are adaptive: enough repetitions for ~2.4M vertex-passes per
 * timed section, clamped to [50, 4000].
 */
#ifndef BENCH_RUN_H
#define BENCH_RUN_H

#include <stdio.h>
#include "skin_core.h"

typedef double (*br_now_ms_fn)(void);
typedef void (*br_log_fn)(const char *line);

static int br_reps(int verts, int npcs) {
  int r = 2400000 / (verts * npcs);
  if (r < 50) r = 50;
  if (r > 4000) r = 4000;
  return r;
}

static void br_run(const sk_model_t *models, int nmodels,
                   br_now_ms_fn now_ms, br_log_fn logf,
                   void (*progress)(const char *what)) {
  static const int counts[4] = {1, 4, 6, 8};
  char line[512];
  float *bones = (float *)malloc(sizeof(float) * SK_MAX_BONES * 12);
  float *out_render = NULL, *out_collide = NULL;
  int cap_render = 0, cap_collide = 0;
  double sink_total = 0.0;

  for (int d = 0; d < nmodels; d++) {
    const sk_model_t *mdl = &models[d];
    int nbones = mdl->max_bone + 1;
    if (nbones > SK_MAX_BONES) nbones = SK_MAX_BONES;
    if (mdl->num_verts > cap_render) {
      free(out_render); free(out_collide);
      cap_render = cap_collide = mdl->num_verts;
      out_render = (float *)malloc(sizeof(float) * cap_render * 6);
      out_collide = (float *)malloc(sizeof(float) * cap_collide * 5);
    }
    snprintf(line, sizeof(line),
             "MODEL %s verts=%d surfaces=%d headerBones=%d paletteBones=%d meanWeights=%.3f",
             mdl->name, mdl->num_verts, mdl->num_surfaces, mdl->header_bones,
             nbones, mdl->mean_weights);
    logf(line);
    for (int c = 0; c < 4; c++) {
      int npcs = counts[c];
      int reps = br_reps(mdl->num_verts, npcs);
      double t0, t1;
      float sink = 0.0f;

      if (progress) {
        snprintf(line, sizeof(line), "%s x%d", mdl->name, npcs);
        progress(line);
      }

      /* warm-up + palette for the skin passes */
      sink += sk_compose_palette(nbones, 0.37f, bones);

      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        for (int n = 0; n < npcs; n++)
          sink += sk_compose_palette(nbones, 0.37f + (r % 13) * 0.01f, bones);
      t1 = now_ms();
      double skel_ms = (t1 - t0) / reps;

      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        for (int n = 0; n < npcs; n++)
          sink += sk_skin_render(mdl, bones, out_render);
      t1 = now_ms();
      double render_ms = (t1 - t0) / reps;

      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        for (int n = 0; n < npcs; n++)
          sink += sk_skin_collide(mdl, bones, out_collide);
      t1 = now_ms();
      double collide_ms = (t1 - t0) / reps;

      sink_total += sink;
      double total_ms = skel_ms + render_ms + collide_ms;
      double scaled_ms = total_ms * (3000.0 / mdl->num_verts);
      snprintf(line, sizeof(line),
               "NPCS=%d reps=%d SKEL=%.3f RENDER=%.3f COLLIDE=%.3f TOTAL=%.3f ms/frame",
               npcs, reps, skel_ms, render_ms, collide_ms, total_ms);
      logf(line);
      snprintf(line, sizeof(line),
               "NPCS=%d SCALED-TO-3000V TOTAL=%.3f ms/frame (per-NPC %.3f)",
               npcs, scaled_ms, total_ms / npcs);
      logf(line);
    }
  }
  snprintf(line, sizeof(line), "CHECKSUM sink=%.4f (anti-optimisation sink, cross-run comparable)",
           sink_total);
  logf(line);
  free(bones); free(out_render); free(out_collide);
}

#endif /* BENCH_RUN_H */
