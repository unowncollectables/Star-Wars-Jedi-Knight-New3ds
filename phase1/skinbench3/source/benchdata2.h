/*
 * benchdata2.h — loader for benchdata2.bin (see
 * tools/extract_benchdata2.py for the format). Datasets are per model
 * per LOD, ON-surfaces only, verts sorted by weight class.
 */
#ifndef BENCHDATA2_H
#define BENCHDATA2_H

#include <stdlib.h>
#include <string.h>
#include "skin_core3.h"

static unsigned bd2_u32(const unsigned char *p) {
  return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}
static float bd2_f32(const unsigned char *p) {
  float f; unsigned u = bd2_u32(p); memcpy(&f, &u, 4); return f;
}

static int bd2_parse(const unsigned char *buf, long len, sk3_model_t *models, int max_models) {
  if (len < 12 || memcmp(buf, "G2B2", 4) != 0) return -1;
  if (bd2_u32(buf + 4) != 2) return -1;
  int n = (int)bd2_u32(buf + 8);
  if (n > max_models) n = max_models;
  const unsigned char *p = buf + 12;
  for (int d = 0; d < n; d++) {
    sk3_model_t *m = &models[d];
    memset(m, 0, sizeof(*m));
    memcpy(m->name, p, 64); m->name[63] = 0; p += 64;
    m->header_bones  = (int)bd2_u32(p); p += 4;
    m->max_bone      = (int)bd2_u32(p); p += 4;
    m->num_verts     = (int)bd2_u32(p); p += 4;
    m->num_surfaces  = (int)bd2_u32(p); p += 4;
    m->mean_weights  = bd2_f32(p); p += 4;
    m->n1            = (int)bd2_u32(p); p += 4;
    m->n2            = (int)bd2_u32(p); p += 4;
    m->n34           = (int)bd2_u32(p); p += 4;
    m->verts = (sk3_vert_t *)malloc(sizeof(sk3_vert_t) * m->num_verts);
    if (!m->verts) return -1;
    for (int i = 0; i < m->num_verts; i++) {
      sk3_vert_t *v = &m->verts[i];
      for (int k = 0; k < 3; k++) { v->pos[k] = bd2_f32(p); p += 4; }
      for (int k = 0; k < 3; k++) { v->nrm[k] = bd2_f32(p); p += 4; }
      for (int s = 0; s < SK3_SLOTS; s++) {
        v->bone[s] = *p; p += 1;
        v->weight[s] = bd2_f32(p); p += 4;
      }
    }
  }
  return n;
}

static void bd2_free(sk3_model_t *models, int n) {
  for (int d = 0; d < n; d++) { free(models[d].verts); models[d].verts = NULL; }
}

#endif /* BENCHDATA2_H */
