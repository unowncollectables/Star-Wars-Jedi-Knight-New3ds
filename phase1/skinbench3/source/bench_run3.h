/*
 * bench_run3.h — skinbench v2 measurement sections (Build 3).
 *
 *   CALIB        dependent vs independent vmla chains, timed with the
 *                fixed-rate system tick (268,111,856 Hz): reports
 *                ns/iter and the implied cycles at 804 and 268 MHz.
 *                Settles Lane A's residual + the clock question.
 *   SKEL-REAL    engine-shaped palette compose (precomputed tables).
 *   RENDER-REAL  engine math shape, ON-surface data, per LOD; plus
 *                LOD-0 at NPCS 4/8 (Build 2 comparability) and a
 *                CROWD mix (2x LOD0 + 3x LOD1 + 3x LOD2 = 8 NPCs).
 *   RENDER-OPT   asm 1-weight path + optimised C for the rest, LOD 0,
 *                self-checked against RENDER-REAL output first.
 *   COLLIDE-REAL engine shape at LOD 3, priced per trace event, and
 *                as a 3-events-in-one-frame line (no upstream dedupe).
 *   STEADY       SKEL-REAL + RENDER-REAL LOD0 per NPC (the reconciled
 *                steady-state prediction, measured).
 *
 * Datasets arrive as consecutive LOD groups of 4 per model
 * (extractor order). Timed with osGetTime ms like Build 2; sections
 * target ~2.4M vertex-passes, reps clamped [50, 4000].
 */
#ifndef BENCH_RUN3_H
#define BENCH_RUN3_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "skin_core3.h"

typedef double (*br3_now_ms_fn)(void);
typedef unsigned long long (*br3_tick_fn)(void);
typedef void (*br3_log_fn)(const char *line);

#define BR3_TICK_HZ 268111856.0
#define BR3_CALIB_ITERS 20000000

static int br3_reps(int verts, int npcs) {
  int r = 2400000 / (verts * npcs);
  if (r < 50) r = 50;
  if (r > 4000) r = 4000;
  return r;
}

static volatile float br3_sink_guard;

static void br3_calib(br3_tick_fn tick, br3_log_fn logf) {
  char line[256];
  /* dependent chain: x = x*A + B, latency-bound */
  float x = 1.0f;
  const float A = 1.0000001f, B = 0.0000001f;
  unsigned long long t0 = tick();
  for (int i = 0; i < BR3_CALIB_ITERS; i++) x = x * A + B;
  unsigned long long t1 = tick();
  br3_sink_guard = x;
  double dep_ns = (double)(t1 - t0) * 1.0e9 / BR3_TICK_HZ / BR3_CALIB_ITERS;
  /* independent chains: 8 interleaved, throughput-bound */
  float y0=1.0f,y1=1.1f,y2=1.2f,y3=1.3f,y4=1.4f,y5=1.5f,y6=1.6f,y7=1.7f;
  t0 = tick();
  for (int i = 0; i < BR3_CALIB_ITERS; i++) {
    y0 = y0 * A + B; y1 = y1 * A + B; y2 = y2 * A + B; y3 = y3 * A + B;
    y4 = y4 * A + B; y5 = y5 * A + B; y6 = y6 * A + B; y7 = y7 * A + B;
  }
  t1 = tick();
  br3_sink_guard = y0+y1+y2+y3+y4+y5+y6+y7;
  double ind_ns = (double)(t1 - t0) * 1.0e9 / BR3_TICK_HZ / (8.0 * BR3_CALIB_ITERS);
  snprintf(line, sizeof(line),
           "CALIB-DEP vmla-chain ns/iter=%.2f cyc@804=%.2f cyc@268=%.2f (dependent latency)",
           dep_ns, dep_ns * 0.804, dep_ns * 0.268);
  logf(line);
  snprintf(line, sizeof(line),
           "CALIB-INDEP vmla ns/op=%.2f cyc@804=%.2f cyc@268=%.2f (independent throughput)",
           ind_ns, ind_ns * 0.804, ind_ns * 0.268);
  logf(line);
}

static void br3_run(const sk3_model_t *ds, int nds,
                    br3_now_ms_fn now_ms, br3_tick_fn tick, br3_log_fn logf,
                    void (*progress)(const char *what)) {
  char line[512];
  float *bones = (float *)malloc(sizeof(float) * SK3_MAX_BONES * 12);
  float *out = NULL, *out_ref = NULL, *out_col = NULL;
  int cap = 0;
  double sink_total = 0.0;
  sk3_init_tables();

  br3_calib(tick, logf);

  /* datasets: groups of 4 LODs per model */
  for (int g = 0; g + 3 < nds; g += 4) {
    const sk3_model_t *lod[4] = { &ds[g], &ds[g+1], &ds[g+2], &ds[g+3] };
    const sk3_model_t *m0 = lod[0];
    int nbones = m0->max_bone + 1;
    if (nbones > SK3_MAX_BONES) nbones = SK3_MAX_BONES;
    if (m0->num_verts > cap) {
      free(out); free(out_ref); free(out_col);
      cap = m0->num_verts;
      out = (float *)malloc(sizeof(float) * cap * 6);
      out_ref = (float *)malloc(sizeof(float) * cap * 6);
      out_col = (float *)malloc(sizeof(float) * cap * 5);
    }
    char mname[64];
    snprintf(mname, sizeof(mname), "%s", m0->name);
    char *sp = strstr(mname, " lod");
    if (sp) *sp = 0;
    snprintf(line, sizeof(line),
             "MODEL %s ON-surfaces=%d paletteBones=%d lodVerts=%d/%d/%d/%d meanW=%.3f n1=%d n2=%d n34=%d",
             mname, m0->num_surfaces, nbones,
             lod[0]->num_verts, lod[1]->num_verts, lod[2]->num_verts, lod[3]->num_verts,
             m0->mean_weights, m0->n1, m0->n2, m0->n34);
    logf(line);
    if (progress) progress(mname);

    float sink = 0.0f;
    sink += sk3_compose_palette(nbones, 0.37f, bones);
    double t0, t1;

    /* SKEL-REAL at NPCS 1/4/6/8 */
    static const int counts[4] = {1, 4, 6, 8};
    double skel1 = 0.0;
    for (int c = 0; c < 4; c++) {
      int npcs = counts[c];
      int reps = br3_reps(m0->num_verts, npcs);
      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        for (int n = 0; n < npcs; n++)
          sink += sk3_compose_palette(nbones, 0.37f + (r % 13) * 0.01f, bones);
      t1 = now_ms();
      double ms = (t1 - t0) / reps;
      if (npcs == 1) skel1 = ms;
      snprintf(line, sizeof(line), "SKEL-REAL NPCS=%d reps=%d TOTAL=%.3f ms/frame (per-NPC %.3f)",
               npcs, reps, ms, ms / npcs);
      logf(line);
    }

    /* RENDER-REAL per LOD at NPC=1, plus LOD0 at 4/8 */
    double render0_1 = 0.0;
    for (int L = 0; L < 4; L++) {
      const sk3_model_t *m = lod[L];
      int reps = br3_reps(m->num_verts, 1);
      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        sink += sk3_skin_render_engine(m, bones, out);
      t1 = now_ms();
      double ms = (t1 - t0) / reps;
      if (L == 0) render0_1 = ms;
      snprintf(line, sizeof(line), "RENDER-REAL LOD=%d verts=%d reps=%d TOTAL=%.3f ms/frame",
               L, m->num_verts, reps, ms);
      logf(line);
    }
    for (int c = 1; c < 4; c += 2) { /* NPCS 4 and 8 */
      int npcs = counts[c];
      int reps = br3_reps(m0->num_verts, npcs);
      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        for (int n = 0; n < npcs; n++)
          sink += sk3_skin_render_engine(m0, bones, out);
      t1 = now_ms();
      double ms = (t1 - t0) / reps;
      snprintf(line, sizeof(line), "RENDER-REAL LOD=0 NPCS=%d reps=%d TOTAL=%.3f ms/frame (per-NPC %.3f)",
               npcs, reps, ms, ms / npcs);
      logf(line);
    }

    /* CROWD-REAL: 2x LOD0 + 3x LOD1 + 3x LOD2 render, + 8x SKEL */
    {
      int reps = br3_reps(2*lod[0]->num_verts + 3*lod[1]->num_verts + 3*lod[2]->num_verts, 1);
      t0 = now_ms();
      for (int r = 0; r < reps; r++) {
        sink += sk3_skin_render_engine(lod[0], bones, out);
        sink += sk3_skin_render_engine(lod[0], bones, out);
        for (int k = 0; k < 3; k++) sink += sk3_skin_render_engine(lod[1], bones, out);
        for (int k = 0; k < 3; k++) sink += sk3_skin_render_engine(lod[2], bones, out);
      }
      t1 = now_ms();
      double ms = (t1 - t0) / reps;
      snprintf(line, sizeof(line),
               "CROWD-REAL 8NPC (2xLOD0+3xLOD1+3xLOD2) reps=%d RENDER=%.3f ms/frame SKELx8=%.3f TOTAL=%.3f",
               reps, ms, skel1 * 8, ms + skel1 * 8);
      logf(line);
    }

    /* RENDER-OPT: self-check, then timing at NPCS 1/8 (LOD 0) */
    {
      /* check: asm over the 1-weight block vs engine C over same block */
      float s_asm = sk3_asm_1w(m0->verts, m0->n1, bones, out);
      /* reference: engine C restricted to the same verts — emulate by a
       * shallow model view over the first n1 verts */
      sk3_model_t view = *m0;
      view.num_verts = m0->n1;
      float s_ref = sk3_skin_render_engine(&view, bones, out_ref);
      double maxdiff = 0.0;
      for (int i = 0; i < m0->n1 * 6; i++) {
        double d = fabs((double)out[i] - (double)out_ref[i]);
        if (d > maxdiff) maxdiff = d;
      }
      snprintf(line, sizeof(line),
               "OPT-CHECK asm-vs-C 1w-block maxdiff=%.6f sinkdiff=%.4f (%s)",
               maxdiff, (double)(s_asm - s_ref), maxdiff < 1.0e-3 ? "MATCH" : "MISMATCH");
      logf(line);
      sink += s_asm + s_ref;

      for (int c = 0; c < 4; c += 3) { /* NPCS 1 and 8 */
        int npcs = counts[c];
        int reps = br3_reps(m0->num_verts, npcs);
        t0 = now_ms();
        for (int r = 0; r < reps; r++)
          for (int n = 0; n < npcs; n++) {
            sink += sk3_asm_1w(m0->verts, m0->n1, bones, out);
            sink += sk3_skin_render_opt_c(m0->verts + m0->n1, m0->n2 + m0->n34,
                                          bones, out + m0->n1 * 6);
          }
        t1 = now_ms();
        double ms = (t1 - t0) / reps;
        snprintf(line, sizeof(line),
                 "RENDER-OPT LOD=0 NPCS=%d reps=%d TOTAL=%.3f ms/frame (per-NPC %.3f)",
                 npcs, reps, ms, ms / npcs);
        logf(line);
      }
    }

    /* COLLIDE-REAL at LOD 3: per event, and 3 events in one frame */
    {
      const sk3_model_t *m3 = lod[3];
      int reps = br3_reps(m3->num_verts, 1);
      t0 = now_ms();
      for (int r = 0; r < reps; r++)
        sink += sk3_skin_collide_engine(m3, bones, out_col);
      t1 = now_ms();
      double ev = (t1 - t0) / reps;
      t0 = now_ms();
      for (int r = 0; r < reps; r++) {
        sink += sk3_skin_collide_engine(m3, bones, out_col);
        sink += sk3_skin_collide_engine(m3, bones, out_col);
        sink += sk3_skin_collide_engine(m3, bones, out_col);
      }
      t1 = now_ms();
      double ev3 = (t1 - t0) / reps;
      snprintf(line, sizeof(line),
               "COLLIDE-REAL LOD=3 verts=%d reps=%d PER-EVENT=%.3f ms EVENTSx3=%.3f ms/frame",
               m3->num_verts, reps, ev, ev3);
      logf(line);
    }

    /* STEADY: the reconciled steady-state per NPC, measured */
    snprintf(line, sizeof(line),
             "STEADY-PER-NPC %s = SKEL %.3f + RENDER-REAL LOD0 %.3f = %.3f ms/frame (collide event-driven, excluded)",
             mname, skel1, render0_1, skel1 + render0_1);
    logf(line);

    sink_total += sink;
  }
  snprintf(line, sizeof(line), "CHECKSUM sink=%.4f (anti-optimisation sink)", sink_total);
  logf(line);
  free(bones); free(out); free(out_ref); free(out_col);
}

#endif /* BENCH_RUN3_H */
