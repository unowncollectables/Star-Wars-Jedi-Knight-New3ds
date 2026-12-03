/*
 * skin_core3.h — Ghoul2 skinning benchmark v2 core (Build 3).
 *
 * Fixes the three representativeness problems the Phase 1 audit found
 * in Build 2 (see phase1/skinbench-reconciliation.md):
 *
 *   1. Data is ON-surfaces only, per LOD (benchdata2.bin) — the verts
 *      the engine actually transforms (audit Lane B §1).
 *   2. The render loop uses the ENGINE's math shape: normal = 3 dot3
 *      from the first weight's bone only (tr_ghoul2.cpp:2971-2973),
 *      position per weight (tr_ghoul2.cpp:2977-3068) — not a uniform
 *      6 dot3 per weight. Collision uses the engine's full shape too
 *      (G2_misc.cpp:460-468: position AND normal per weight, normal
 *      discarded, 5 floats/vert stored).
 *   3. SKEL composes from PRECOMPUTED quat tables (filled once at
 *      init) with one normalisation per bone — the engine's
 *      decompress+lerp shape — instead of Build 2's per-call LCG +
 *      3x sqrtf pose generator (audit Lane A §2.2).
 *
 * Plus RENDER-OPT: an optimised implementation of the same engine
 * shape — an asm fast path for 1-weight verts (vldmia palette loads,
 * no per-slot compares) and a restructured C path for the rest —
 * which prices the port's optimized-CPU-loop mitigation (Lane A §3,
 * skinning-architecture.md step A1). Verts in benchdata2 are sorted
 * by weight class (1, 2, >=3) so each path gets a tight loop.
 *
 * Bone matrices are 3x4 row-major, as in skin_core.h.
 */
#ifndef SKIN_CORE3_H
#define SKIN_CORE3_H

#include <math.h>
#include <string.h>

#define SK3_SLOTS 4
#define SK3_MAX_BONES 64

typedef struct {
  float pos[3];
  float nrm[3];
  float weight[SK3_SLOTS];
  unsigned char bone[SK3_SLOTS];
} sk3_vert_t; /* 44 bytes, layout identical to benchdata file records */

typedef struct {
  char name[64];
  int header_bones;
  int max_bone;
  int num_verts;
  int num_surfaces; /* ON surfaces */
  float mean_weights;
  int n1, n2, n34;  /* verts by weight class, in stored order */
  sk3_vert_t *verts;
} sk3_model_t;

/* ---- skeleton compose (engine-shaped) --------------------------------- */

static float sk3_q0[SK3_MAX_BONES][4];
static float sk3_q1[SK3_MAX_BONES][4];
static int sk3_tables_ready = 0;

/* Fill the pose tables ONCE (same LCG distribution as Build 2's
 * per-call generator; the per-call cost is what was fiction). */
static void sk3_init_tables(void) {
  if (sk3_tables_ready) return;
  for (int b = 0; b < SK3_MAX_BONES; b++) {
    unsigned s = 2166136261u ^ (unsigned)(b * 16777619);
    float v[8];
    for (int i = 0; i < 8; i++) {
      s = s * 1664525u + 1013904223u;
      v[i] = ((s >> 9) & 0x3FF) / 512.0f - 1.0f;
    }
    float n0 = sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2] + v[3]*v[3]);
    float n1 = sqrtf(v[4]*v[4] + v[5]*v[5] + v[6]*v[6] + v[7]*v[7]);
    for (int i = 0; i < 4; i++) { sk3_q0[b][i] = v[i] / n0; sk3_q1[b][i] = v[4 + i] / n1; }
  }
  sk3_tables_ready = 1;
}

static inline int sk3_parent(int bone) {
  if (bone <= 0) return -1;
  return (bone - 1) / 2;
}

/* nlerp (sign-corrected, one normalisation), quat->3x4, parent multiply.
 * The engine's per-bone shape: decompress + lerp + compose + multiply. */
static float sk3_compose_palette(int num_bones, float blend, float *bones_out) {
  float sink = 0.0f;
  for (int b = 0; b < num_bones; b++) {
    const float *q0 = sk3_q0[b], *q1 = sk3_q1[b];
    float dot = q0[0]*q1[0] + q0[1]*q1[1] + q0[2]*q1[2] + q0[3]*q1[3];
    float s = dot < 0.0f ? -1.0f : 1.0f;
    float q[4];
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
    int p = sk3_parent(b);
    if (p < 0) {
      memcpy(out, m, sizeof(m));
    } else {
      const float *pm = bones_out + p * 12;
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

/* ---- render skin, ENGINE shape ---------------------------------------- */
/* Normal from the first weight's bone only; position blended per weight.
 * out: num_verts * 6 floats. Returns checksum sink. */
static float sk3_skin_render_engine(const sk3_model_t *mdl, const float *bones, float *out) {
  float sink = 0.0f;
  const sk3_vert_t *v = mdl->verts;
  for (int i = 0; i < mdl->num_verts; i++, v++) {
    float px = 0, py = 0, pz = 0;
    for (int s = 0; s < SK3_SLOTS; s++) {
      float w = v->weight[s];
      if (w == 0.0f) break; /* data property: zeros always trail */
      const float *m = bones + v->bone[s] * 12;
      px += w * (m[0]*v->pos[0] + m[1]*v->pos[1] + m[2]*v->pos[2] + m[3]);
      py += w * (m[4]*v->pos[0] + m[5]*v->pos[1] + m[6]*v->pos[2] + m[7]);
      pz += w * (m[8]*v->pos[0] + m[9]*v->pos[1] + m[10]*v->pos[2] + m[11]);
    }
    const float *m0 = bones + v->bone[0] * 12;
    float nx = m0[0]*v->nrm[0] + m0[1]*v->nrm[1] + m0[2]*v->nrm[2];
    float ny = m0[4]*v->nrm[0] + m0[5]*v->nrm[1] + m0[6]*v->nrm[2];
    float nz = m0[8]*v->nrm[0] + m0[9]*v->nrm[1] + m0[10]*v->nrm[2];
    float *o = out + i * 6;
    o[0] = px; o[1] = py; o[2] = pz; o[3] = nx; o[4] = ny; o[5] = nz;
    sink += px + nz;
  }
  return sink;
}

/* ---- render skin, OPTIMISED C (same engine shape) --------------------- */
/* Hoisted pos/nrm, __restrict, break-on-zero. Processes an arbitrary
 * vert range (used for the >=2-weight block next to the asm path). */
static float sk3_skin_render_opt_c(const sk3_vert_t *v, int nverts,
                                   const float *bones, float *out) {
  float sink = 0.0f;
  for (int i = 0; i < nverts; i++, v++) {
    const float x = v->pos[0], y = v->pos[1], z = v->pos[2];
    float px = 0, py = 0, pz = 0;
    for (int s = 0; s < SK3_SLOTS; s++) {
      float w = v->weight[s];
      if (w == 0.0f) break;
      const float * __restrict m = bones + v->bone[s] * 12;
      px += w * (m[0]*x + m[1]*y + m[2]*z + m[3]);
      py += w * (m[4]*x + m[5]*y + m[6]*z + m[7]);
      pz += w * (m[8]*x + m[9]*y + m[10]*z + m[11]);
    }
    const float * __restrict m0 = bones + v->bone[0] * 12;
    const float gx = v->nrm[0], gy = v->nrm[1], gz = v->nrm[2];
    float * __restrict o = out + i * 6;
    o[0] = px; o[1] = py; o[2] = pz;
    o[3] = m0[0]*gx + m0[1]*gy + m0[2]*gz;
    o[4] = m0[4]*gx + m0[5]*gy + m0[6]*gz;
    o[5] = m0[8]*gx + m0[9]*gy + m0[10]*gz;
    sink += px + o[5];
  }
  return sink;
}

/* ---- collision re-transform, ENGINE shape ----------------------------- */
/* Full 6 dot3 per weight (position AND normal), normal discarded,
 * 5 floats/vert stored — R_TransformEachSurface (G2_misc.cpp:414-522).
 * out: num_verts * 5 floats. */
static float sk3_skin_collide_engine(const sk3_model_t *mdl, const float *bones, float *out) {
  float sink = 0.0f;
  const sk3_vert_t *v = mdl->verts;
  for (int i = 0; i < mdl->num_verts; i++, v++) {
    float px = 0, py = 0, pz = 0, nx = 0, ny = 0, nz = 0;
    for (int s = 0; s < SK3_SLOTS; s++) {
      float w = v->weight[s];
      if (w == 0.0f) break;
      const float *m = bones + v->bone[s] * 12;
      px += w * (m[0]*v->pos[0] + m[1]*v->pos[1] + m[2]*v->pos[2] + m[3]);
      py += w * (m[4]*v->pos[0] + m[5]*v->pos[1] + m[6]*v->pos[2] + m[7]);
      pz += w * (m[8]*v->pos[0] + m[9]*v->pos[1] + m[10]*v->pos[2] + m[11]);
      nx += w * (m[0]*v->nrm[0] + m[1]*v->nrm[1] + m[2]*v->nrm[2]);
      ny += w * (m[4]*v->nrm[0] + m[5]*v->nrm[1] + m[6]*v->nrm[2]);
      nz += w * (m[8]*v->nrm[0] + m[9]*v->nrm[1] + m[10]*v->nrm[2]);
    }
    float *o = out + i * 5;
    o[0] = px; o[1] = py; o[2] = pz; o[3] = 0.0f; o[4] = 0.0f;
    sink += px + pz + nx + ny + nz; /* normal folded in so it is not DCE'd */
  }
  return sink;
}

/* ---- asm fast path (skin_asm.s) ---------------------------------------- */
/* 1-weight verts, engine shape: pos = w*(M.p), nrm = M.n (bone of slot 0).
 * out: n * 6 floats. Returns sum of px over verts (sink). */
extern float sk3_asm_1w(const sk3_vert_t *verts, int n, const float *bones, float *out);

#endif /* SKIN_CORE3_H */
