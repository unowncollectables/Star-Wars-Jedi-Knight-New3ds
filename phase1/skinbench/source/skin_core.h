/*
 * skin_core.h — Ghoul2 skinning micro-benchmark core (shared host/device).
 *
 * This is a measurement harness, not engine code. It reproduces the
 * per-vertex math of OpenJK's Ghoul2 transform path, as characterised in
 * research task6 (round2/task6-ghoul2-cost.md §3):
 *
 *   Render skin  (RB_SurfaceGhoul):      per weight, position = 3 dot3
 *                                        against the bone's 3x4 rows,
 *                                        normal = 3 more dot3 (rotation
 *                                        only). 6 dot3 per weight.
 *   Collision    (R_TransformEachSurface): position only, 3 dot3 per
 *     re-transform                       weight, written into a
 *                                        5-floats-per-vertex buffer
 *                                        (the CMiniHeap stride). This is
 *                                        the "hidden second skinning
 *                                        pass" saber traces pay for.
 *   Skeleton compose (G2_TransformBone): per bone, blend two quaternions,
 *                                        compose a 3x4, multiply against
 *                                        the parent's 3x4.
 *
 * Bone matrices are 3x4 row-major: out[i] = m[i*4+0]*x + m[i*4+1]*y
 *                                        + m[i*4+2]*z + m[i*4+3].
 *
 * Vertex data comes from benchdata.bin, extracted from the user's own
 * retail .glm files by tools/extract_benchdata.py — real positions,
 * normals, bone indices and weights, LOD 0.
 */
#ifndef SKIN_CORE_H
#define SKIN_CORE_H

#include <math.h>
#include <string.h>

#define SK_MAX_BONES 64   /* palette capacity; JKA humanoid refs top at 51 */
#define SK_SLOTS 4        /* iMAX_G2_BONEWEIGHTS_PER_VERT */

typedef struct {
  float pos[3];
  float nrm[3];
  float weight[SK_SLOTS];
  unsigned char bone[SK_SLOTS];
} sk_vert_t;

typedef struct {
  char name[64];
  int header_bones;
  int max_bone;
  int num_verts;
  int num_surfaces;
  float mean_weights;
  sk_vert_t *verts;
} sk_model_t;

/* ---- skeleton compose ------------------------------------------------- */

/* deterministic per-bone local pose quaternions (two frames to blend) */
static inline void sk_local_quats(int bone, float q0[4], float q1[4]) {
  /* cheap LCG hash -> pseudo-random unit-ish quats; values are irrelevant
   * to cost, determinism is what matters (host/device must agree). */
  unsigned s = 2166136261u ^ (unsigned)(bone * 16777619);
  float v[8];
  for (int i = 0; i < 8; i++) {
    s = s * 1664525u + 1013904223u;
    v[i] = ((s >> 9) & 0x3FF) / 512.0f - 1.0f;
  }
  float n0 = sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2] + v[3]*v[3]);
  float n1 = sqrtf(v[4]*v[4] + v[5]*v[5] + v[6]*v[6] + v[7]*v[7]);
  for (int i = 0; i < 4; i++) { q0[i] = v[i] / n0; q1[i] = v[4 + i] / n1; }
}

/* parent table: a fixed shallow tree (roots at 0). Compose cost is one
 * parent multiply per bone regardless of tree shape. */
static inline int sk_parent(int bone) {
  if (bone <= 0) return -1;
  return (bone - 1) / 2;
}

/* Compose a full bone palette: blend (slerp-lite, nlerp as the engine's
 * decompress+lerp approximates), quat->3x4, hierarchy multiply.
 * bones_out: num_bones * 12 floats. Returns a checksum sink. */
static float sk_compose_palette(int num_bones, float blend, float *bones_out) {
  float sink = 0.0f;
  for (int b = 0; b < num_bones; b++) {
    float q0[4], q1[4], q[4];
    sk_local_quats(b, q0, q1);
    float dot = q0[0]*q1[0] + q0[1]*q1[1] + q0[2]*q1[2] + q0[3]*q1[3];
    float s = dot < 0.0f ? -1.0f : 1.0f;
    float n = 0.0f;
    for (int i = 0; i < 4; i++) { q[i] = q0[i] + (q1[i] * s - q0[i]) * blend; n += q[i] * q[i]; }
    n = sqrtf(n);
    for (int i = 0; i < 4; i++) q[i] /= n;
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float m[12];
    m[0] = 1 - 2*(y*y + z*z); m[1] = 2*(x*y - z*w);     m[2]  = 2*(x*z + y*w);     m[3]  = b * 0.5f;
    m[4] = 2*(x*y + z*w);     m[5] = 1 - 2*(x*x + z*z); m[6]  = 2*(y*z - x*w);     m[7]  = (b % 7) * 0.25f;
    m[8] = 2*(x*z - y*w);     m[9] = 2*(y*z + x*w);     m[10] = 1 - 2*(x*x + y*y); m[11] = (b % 5) * 0.2f;
    float *out = bones_out + b * 12;
    int p = sk_parent(b);
    if (p < 0) {
      memcpy(out, m, sizeof(m));
    } else {
      const float *pm = bones_out + p * 12;
      /* 3x4 * 3x4 (Multiply_3x4Matrix shape: 36 mult + 27 add) */
      for (int r = 0; r < 3; r++) {
        out[r*4+0] = pm[r*4+0]*m[0] + pm[r*4+1]*m[4] + pm[r*4+2]*m[8];
        out[r*4+1] = pm[r*4+0]*m[1] + pm[r*4+1]*m[5] + pm[r*4+2]*m[9];
        out[r*4+2] = pm[r*4+0]*m[2] + pm[r*4+1]*m[6] + pm[r*4+2]*m[10];
        out[r*4+3] = pm[r*4+0]*m[3] + pm[r*4+1]*m[7] + pm[r*4+2]*m[11] + pm[r*4+3];
      }
    }
    sink += out[0] + out[5] + out[10];
  }
  return sink;
}

/* ---- render skin ------------------------------------------------------ */
/* out: num_verts * 6 floats (pos xyz, nrm xyz). Returns checksum sink. */
static float sk_skin_render(const sk_model_t *mdl, const float *bones, float *out) {
  float sink = 0.0f;
  const sk_vert_t *v = mdl->verts;
  for (int i = 0; i < mdl->num_verts; i++, v++) {
    float px = 0, py = 0, pz = 0, nx = 0, ny = 0, nz = 0;
    for (int s = 0; s < SK_SLOTS; s++) {
      float w = v->weight[s];
      if (w == 0.0f) continue;
      const float *m = bones + v->bone[s] * 12;
      px += w * (m[0]*v->pos[0] + m[1]*v->pos[1] + m[2]*v->pos[2] + m[3]);
      py += w * (m[4]*v->pos[0] + m[5]*v->pos[1] + m[6]*v->pos[2] + m[7]);
      pz += w * (m[8]*v->pos[0] + m[9]*v->pos[1] + m[10]*v->pos[2] + m[11]);
      nx += w * (m[0]*v->nrm[0] + m[1]*v->nrm[1] + m[2]*v->nrm[2]);
      ny += w * (m[4]*v->nrm[0] + m[5]*v->nrm[1] + m[6]*v->nrm[2]);
      nz += w * (m[8]*v->nrm[0] + m[9]*v->nrm[1] + m[10]*v->nrm[2]);
    }
    float *o = out + i * 6;
    o[0] = px; o[1] = py; o[2] = pz; o[3] = nx; o[4] = ny; o[5] = nz;
    sink += px + nz;
  }
  return sink;
}

/* ---- collision re-transform ------------------------------------------- */
/* out: num_verts * 5 floats (pos xyz + 2 pad, the CMiniHeap stride).
 * Position only: 3 dot3 per weight. Returns checksum sink. */
static float sk_skin_collide(const sk_model_t *mdl, const float *bones, float *out) {
  float sink = 0.0f;
  const sk_vert_t *v = mdl->verts;
  for (int i = 0; i < mdl->num_verts; i++, v++) {
    float px = 0, py = 0, pz = 0;
    for (int s = 0; s < SK_SLOTS; s++) {
      float w = v->weight[s];
      if (w == 0.0f) continue;
      const float *m = bones + v->bone[s] * 12;
      px += w * (m[0]*v->pos[0] + m[1]*v->pos[1] + m[2]*v->pos[2] + m[3]);
      py += w * (m[4]*v->pos[0] + m[5]*v->pos[1] + m[6]*v->pos[2] + m[7]);
      pz += w * (m[8]*v->pos[0] + m[9]*v->pos[1] + m[10]*v->pos[2] + m[11]);
    }
    float *o = out + i * 5;
    o[0] = px; o[1] = py; o[2] = pz; o[3] = 0.0f; o[4] = 0.0f;
    sink += px + pz;
  }
  return sink;
}

#endif /* SKIN_CORE_H */
