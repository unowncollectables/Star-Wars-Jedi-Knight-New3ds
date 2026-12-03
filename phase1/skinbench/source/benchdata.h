/*
 * benchdata.h — loader for benchdata.bin (see tools/extract_benchdata.py
 * for the format). Parses from a memory buffer; caller owns file I/O.
 * File vertex record: pos[3] f32, nrm[3] f32, then 4 x { u8 bone, f32
 * weight } packed with no alignment padding (20 bytes) = 44 bytes/vert.
 */
#ifndef BENCHDATA_H
#define BENCHDATA_H

#include <stdlib.h>
#include <string.h>
#include "skin_core.h"

static unsigned bd_u32(const unsigned char *p) {
  return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}
static float bd_f32(const unsigned char *p) {
  float f; unsigned u = bd_u32(p); memcpy(&f, &u, 4); return f;
}

/* Returns model count (>=0) or -1 on a bad file. Models' verts are
 * malloc'd; free with bd_free(). */
static int bd_parse(const unsigned char *buf, long len, sk_model_t *models, int max_models) {
  if (len < 12 || memcmp(buf, "G2BD", 4) != 0) return -1;
  if (bd_u32(buf + 4) != 1) return -1;
  int n = (int)bd_u32(buf + 8);
  if (n > max_models) n = max_models;
  const unsigned char *p = buf + 12;
  for (int d = 0; d < n; d++) {
    sk_model_t *m = &models[d];
    memset(m, 0, sizeof(*m));
    memcpy(m->name, p, 64); m->name[63] = 0; p += 64;
    m->header_bones = (int)bd_u32(p); p += 4;
    m->max_bone     = (int)bd_u32(p); p += 4;
    m->num_verts    = (int)bd_u32(p); p += 4;
    m->num_surfaces = (int)bd_u32(p); p += 4;
    m->mean_weights = bd_f32(p); p += 4;
    m->verts = (sk_vert_t *)malloc(sizeof(sk_vert_t) * m->num_verts);
    if (!m->verts) return -1;
    for (int i = 0; i < m->num_verts; i++) {
      sk_vert_t *v = &m->verts[i];
      for (int k = 0; k < 3; k++) { v->pos[k] = bd_f32(p); p += 4; }
      for (int k = 0; k < 3; k++) { v->nrm[k] = bd_f32(p); p += 4; }
      for (int s = 0; s < SK_SLOTS; s++) {
        v->bone[s] = *p; p += 1;
        v->weight[s] = bd_f32(p); p += 4;
      }
    }
  }
  return n;
}

static void bd_free(sk_model_t *models, int n) {
  for (int d = 0; d < n; d++) { free(models[d].verts); models[d].verts = NULL; }
}

#endif /* BENCHDATA_H */
