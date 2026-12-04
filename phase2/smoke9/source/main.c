/*
 * Jedi Knight 3DS — Build 9 (Spike A / M1: state-scene verification)
 *
 * The smoke scenes of Builds 4-6 proved submission, textures, matrices
 * and depth compare. They never exercised the state machinery the M2
 * world renderer depends on. This build is one screen cycling six
 * phases, each constructed so a wrong answer is VISIBLE, with the
 * layer's own state logs corroborating the picture:
 *
 *   P1 FOG       — perspective corridor, LINEAR fog (start 8, end 32,
 *                  near 1, far 60). Near panels crisp, far panels melt
 *                  into the pale-blue fog colour. A reversed LUT would
 *                  fog the NEAR panels instead — unmistakable. The
 *                  layer logs its computed LUT (FOGLUT line).
 *   P2 STENCIL   — StencilOpSeparate split-pass verdict. A closed cube
 *                  in front of the camera (camera OUTSIDE: front
 *                  INCR_WRAP / back DECR_WRAP net to zero) and a cube
 *                  around the camera (INSIDE: back faces only, net
 *                  wraps to 255). A red tint pass (stencil != 0) must
 *                  cover everything EXCEPT the front cube's clean
 *                  pale-blue silhouette. The layer logs its two-pass
 *                  split line when the volume is submitted.
 *   P3 CLEARWORD — the clear depth/stencil word, probed: buffer
 *                  cleared to GL depth 0.25 / stencil 0xA5. A green
 *                  quad at depth 0.20 must SHOW (passes LESS), a red
 *                  quad at 0.30 must NOT, a blue quad testing stencil
 *                  == 0xA5 must SHOW.
 *   P4 PRECISION — depth-resolution chart at 60 units: six bands of
 *                  green-over-red with gaps 0, .002, .005, .01, .02,
 *                  .05 under a slow camera sway. Only the zero-gap
 *                  band should shimmer (one depth LSB at 60 units is
 *                  ~0.0002 units with near=1).
 *   P5 DECAL     — PolygonOffset A/B: two red crosses exactly coplanar
 *                  with a wall. Left: no offset (must speckle). Right:
 *                  POLYGON_OFFSET_FILL + PolygonOffset(-1,-2) — the
 *                  renderer's own decal values (tr_shade.cpp) — must
 *                  sit solid. The units term is folded into the layer's
 *                  MVP z-row (M1); the factor term stays recorded-only.
 *   P6 ENVCOLOR  — GL_TEXTURE_ENV_COLOR via the new jkaGLTexEnvfv:
 *                  two BLEND quads over an alpha-ramp texture, vertex
 *                  colour green. Left env colour (0,0,0,0): fades
 *                  green->black. Right env colour red (set through
 *                  TexEnvfv): fades green->red.
 *
 * House style: build number on log line 1, flush-per-line SD log,
 * HOME suspend survival markers, clean-exit line.
 *
 * Log: sdmc:/jka/build9.log
 */
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <malloc.h>
#include <sys/stat.h>

#include "jka_gl.h"
#include "jka_gl_platform.h"

#define BUILD_NUMBER 9
#define BUILD_TAG "JKP2-M1STATE-178"
#define LOG_PATH "sdmc:/jka/build9.log"
#define PORT_DIR "sdmc:/jka"
#define EXPECTED_COMMIT_178 (186646528LL)
#define PHASE_FRAMES 240 /* ~4 s per phase at 60 fps */
#define NUM_PHASES 6

u32 __ctru_heap_size = 16 * 1024 * 1024;
u32 __ctru_linear_heap_size = 8 * 1024 * 1024;

static int g_log_ok = 0;
static u64 g_t0 = 0;

static void logline(const char *fmt, ...) {
  char buf[768];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  printf("%s\n", buf);
  if (g_log_ok) {
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fprintf(f, "%s\n", buf); fclose(f); }
  }
}

static void layer_log(const char *line) { logline("GL %s", line); }
static u64 now_ms(void) { return osGetTime(); }

/* ---------------- draw helpers (client arrays, flat colour) -------- */

typedef struct { float x, y, z; } V3;

/* One quad as two triangles, single flat colour, no texcoords. */
static void quad_flat(V3 a, V3 b, V3 c, V3 d, float r, float g, float bl, float al) {
  GLfloat pos[18] = { a.x,a.y,a.z,  b.x,b.y,b.z,  c.x,c.y,c.z,
                      a.x,a.y,a.z,  c.x,c.y,c.z,  d.x,d.y,d.z };
  GLfloat col[24];
  int i;
  for (i = 0; i < 6; i++) { col[i*4+0]=r; col[i*4+1]=g; col[i*4+2]=bl; col[i*4+3]=al; }
  jkaGLEnableClientState(GL_VERTEX_ARRAY);
  jkaGLEnableClientState(GL_COLOR_ARRAY);
  jkaGLVertexPointer(3, GL_FLOAT, 0, pos);
  jkaGLColorPointer(4, GL_FLOAT, 0, col);
  jkaGLDrawArrays(GL_TRIANGLES, 0, 6);
  jkaGLDisableClientState(GL_VERTEX_ARRAY);
  jkaGLDisableClientState(GL_COLOR_ARRAY);
}

/* Axis-aligned box, outward CCW winding, single flat colour. */
static void box_flat(float cx, float cy, float cz, float h,
                     float r, float g, float bl, float al) {
  static const float f[36][3] = {
    {-1,-1, 1},{ 1,-1, 1},{ 1, 1, 1},  {-1,-1, 1},{ 1, 1, 1},{-1, 1, 1}, /* +z */
    { 1,-1,-1},{-1,-1,-1},{-1, 1,-1},  { 1,-1,-1},{-1, 1,-1},{ 1, 1,-1}, /* -z */
    { 1,-1, 1},{ 1,-1,-1},{ 1, 1,-1},  { 1,-1, 1},{ 1, 1,-1},{ 1, 1, 1}, /* +x */
    {-1,-1,-1},{-1,-1, 1},{-1, 1, 1},  {-1,-1,-1},{-1, 1, 1},{-1, 1,-1}, /* -x */
    {-1, 1, 1},{ 1, 1, 1},{ 1, 1,-1},  {-1, 1, 1},{ 1, 1,-1},{-1, 1,-1}, /* +y */
    {-1,-1,-1},{ 1,-1,-1},{ 1,-1, 1},  {-1,-1,-1},{ 1,-1, 1},{-1,-1, 1}  /* -y */
  };
  GLfloat pos[36 * 3], col[36 * 4];
  int i;
  for (i = 0; i < 36; i++) {
    pos[i*3+0] = cx + f[i][0] * h;
    pos[i*3+1] = cy + f[i][1] * h;
    pos[i*3+2] = cz + f[i][2] * h;
    col[i*4+0]=r; col[i*4+1]=g; col[i*4+2]=bl; col[i*4+3]=al;
  }
  jkaGLEnableClientState(GL_VERTEX_ARRAY);
  jkaGLEnableClientState(GL_COLOR_ARRAY);
  jkaGLVertexPointer(3, GL_FLOAT, 0, pos);
  jkaGLColorPointer(4, GL_FLOAT, 0, col);
  jkaGLDrawArrays(GL_TRIANGLES, 0, 36);
  jkaGLDisableClientState(GL_VERTEX_ARRAY);
  jkaGLDisableClientState(GL_COLOR_ARRAY);
}

/* Textured quad (unit 0), flat vertex colour, full 0..1 texcoords. */
static void quad_tex(float x0, float y0, float x1, float y1, float z,
                     float r, float g, float b, float a) {
  GLfloat pos[18] = { x0,y0,z,  x1,y0,z,  x1,y1,z,  x0,y0,z,  x1,y1,z,  x0,y1,z };
  GLfloat tc[12]  = { 0,0,  1,0,  1,1,  0,0,  1,1,  0,1 };
  GLfloat col[24];
  int i;
  for (i = 0; i < 6; i++) { col[i*4+0]=r; col[i*4+1]=g; col[i*4+2]=b; col[i*4+3]=a; }
  jkaGLEnableClientState(GL_VERTEX_ARRAY);
  jkaGLEnableClientState(GL_TEXTURE_COORD_ARRAY);
  jkaGLEnableClientState(GL_COLOR_ARRAY);
  jkaGLVertexPointer(3, GL_FLOAT, 0, pos);
  jkaGLTexCoordPointer(2, GL_FLOAT, 0, tc);
  jkaGLColorPointer(4, GL_FLOAT, 0, col);
  jkaGLDrawArrays(GL_TRIANGLES, 0, 6);
  jkaGLDisableClientState(GL_VERTEX_ARRAY);
  jkaGLDisableClientState(GL_TEXTURE_COORD_ARRAY);
  jkaGLDisableClientState(GL_COLOR_ARRAY);
}

/* Standard GL perspective (column-major), via LoadMatrixf. */
static void load_perspective(double fovy_deg, double aspect, double near, double far) {
  double f = 1.0 / tan(fovy_deg * 3.14159265358979 / 360.0);
  GLfloat m[16];
  int i;
  for (i = 0; i < 16; i++) m[i] = 0.0f;
  m[0]  = (GLfloat)(f / aspect);
  m[5]  = (GLfloat)f;
  m[10] = (GLfloat)((far + near) / (near - far));
  m[11] = -1.0f;
  m[14] = (GLfloat)((2.0 * far * near) / (near - far));
  jkaGLMatrixMode(GL_PROJECTION);
  jkaGLLoadMatrixf(m);
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLLoadIdentity();
}

static void load_identity_2d(void) {
  jkaGLMatrixMode(GL_PROJECTION);
  jkaGLLoadIdentity();
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLLoadIdentity();
}

/* Full known state at every phase start: phases cycle, state persists,
 * so each phase begins from this baseline and sets only its own deltas. */
static const GLfloat ENV_ZERO[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
static void reset_state(void) {
  jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
  jkaGLDisable(GL_TEXTURE_2D);
  jkaGLTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  jkaGLTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, ENV_ZERO);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGLDisable(GL_TEXTURE_2D);
  jkaGLTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  jkaGLTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, ENV_ZERO);
  jkaGLDisable(GL_FOG);
  jkaGLDisable(GL_BLEND);
  jkaGLDisable(GL_ALPHA_TEST);
  jkaGLDisable(GL_STENCIL_TEST);
  jkaGLDisable(GL_CULL_FACE);
  jkaGLDisable(GL_SCISSOR_TEST);
  jkaGLDisable(GL_POLYGON_OFFSET_FILL);
  jkaGLDisable(GL_POLYGON_OFFSET_LINE);
  jkaGLEnable(GL_DEPTH_TEST);
  jkaGLDepthFunc(GL_LESS);
  jkaGLDepthMask(GL_TRUE);
  jkaGLColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  jkaGLStencilFunc(GL_ALWAYS, 0, 0xFFFFFFFFu);
  jkaGLStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
  jkaGLPolygonOffset(0.0f, 0.0f);
  jkaGLClearDepth(1.0);
  jkaGLClearStencil(0);
}

/* ---------------- P6 texture: white, alpha ramps 0 -> 255 in x ------ */
static GLuint g_texRamp = 0;
static void scene_init(void) {
  static GLubyte px[64 * 64 * 4];
  int x, y;
  for (y = 0; y < 64; y++)
    for (x = 0; x < 64; x++) {
      GLubyte *p = px + (y * 64 + x) * 4;
      p[0] = 240; p[1] = 240; p[2] = 240;
      p[3] = (GLubyte)((x * 255) / 63);
    }
  jkaGLGenTextures(1, &g_texRamp);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texRamp);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  jkaGLTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
  logline("SCENE alpha-ramp texture uploaded tex=%u (white, alpha 0->255 across x)", g_texRamp);
}

/* ---------------- P1: fog corridor ---------------------------------- */
static void draw_p1_fog(void) {
  static const float panel_col[8][3] = {
    {0.95f,0.15f,0.10f},{0.98f,0.55f,0.05f},{0.95f,0.90f,0.10f},{0.15f,0.85f,0.20f},
    {0.10f,0.75f,0.90f},{0.20f,0.30f,0.98f},{0.65f,0.20f,0.95f},{0.98f,0.98f,0.98f}
  };
  int i;
  load_perspective(55.0, 400.0 / 240.0, 1.0, 60.0);
  jkaGLClearColor(0.55f, 0.75f, 1.0f, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  jkaGLEnable(GL_FOG);
  jkaGLFogf(GL_FOG_MODE, (GLfloat)GL_LINEAR);
  jkaGLFogf(GL_FOG_START, 8.0f);
  jkaGLFogf(GL_FOG_END, 32.0f);
  { static const GLfloat fc[4] = { 0.55f, 0.75f, 1.0f, 1.0f };
    jkaGLFogfv(GL_FOG_COLOR, fc); }

  /* floor: one long quad — the fog gradient must sweep along it */
  quad_flat((V3){-6.0f,-1.5f,-2.0f}, (V3){6.0f,-1.5f,-2.0f},
            (V3){6.0f,-1.5f,-50.0f}, (V3){-6.0f,-1.5f,-50.0f},
            0.35f, 0.55f, 0.30f, 1.0f);
  /* panels of saturated colour at growing distances */
  for (i = 0; i < 8; i++) {
    float z = -4.0f - 6.0f * (float)i;
    float x = (i & 1) ? 3.2f : -3.2f;
    quad_flat((V3){x-1.5f,-1.5f,z}, (V3){x+1.5f,-1.5f,z},
              (V3){x+1.5f, 1.5f,z}, (V3){x-1.5f, 1.5f,z},
              panel_col[i][0], panel_col[i][1], panel_col[i][2], 1.0f);
  }
}

/* ---------------- P2: stencil split-pass ----------------------------- */
static void draw_p2_stencil(void) {
  int gx, gy;
  load_perspective(55.0, 400.0 / 240.0, 0.5, 30.0);
  jkaGLClearColor(0.04f, 0.05f, 0.09f, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

  /* backdrop: dark checker wall at z=-14 (stencil test still off) */
  for (gy = 0; gy < 6; gy++)
    for (gx = 0; gx < 10; gx++) {
      float x0 = -10.0f + 2.0f * gx, y0 = -6.0f + 2.0f * gy;
      float v = ((gx + gy) & 1) ? 0.16f : 0.08f;
      quad_flat((V3){x0,y0,-14.0f}, (V3){x0+2.0f,y0,-14.0f},
                (V3){x0+2.0f,y0+2.0f,-14.0f}, (V3){x0,y0+2.0f,-14.0f},
                v, v, v * 1.4f, 1.0f);
    }
  /* the front cube, solid pale blue — its silhouette must stay clean */
  box_flat(0.0f, 0.0f, -6.0f, 1.1f, 0.45f, 0.65f, 1.0f, 1.0f);

  /* volume pass: colour/depth writes off, depth ALWAYS so ZPASS ops
   * fire everywhere; FRONT +1 wrap, BACK -1 wrap via the split. */
  logline("P2 volume pass begin (layer split-pass line should follow in the GL log)");
  jkaGLDebugArmClipLog();
  jkaGLColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
  jkaGLDepthMask(GL_FALSE);
  jkaGLDepthFunc(GL_ALWAYS);
  jkaGLEnable(GL_STENCIL_TEST);
  jkaGLStencilFunc(GL_ALWAYS, 0, 0xFFFFFFFFu);
  jkaGLStencilOpSeparate(GL_FRONT, GL_KEEP, GL_KEEP, GL_INCR_WRAP);
  jkaGLStencilOpSeparate(GL_BACK,  GL_KEEP, GL_KEEP, GL_DECR_WRAP);
  box_flat(0.0f, 0.0f, -6.0f, 1.1f, 0, 0, 0, 0); /* cube A: camera outside -> net 0 */
  box_flat(0.0f, 0.0f,  0.0f, 3.0f, 0, 0, 0, 0); /* cube B: camera inside  -> net 255 */

  /* tint pass: translucent red wherever stencil != 0 */
  jkaGLColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  jkaGLDepthMask(GL_TRUE);
  jkaGLDisable(GL_DEPTH_TEST);
  jkaGLStencilFunc(GL_NOTEQUAL, 0, 0xFFFFFFFFu);
  jkaGLStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
  jkaGLEnable(GL_BLEND);
  jkaGLBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  load_identity_2d();
  quad_flat((V3){-1,-1,0}, (V3){1,-1,0}, (V3){1,1,0}, (V3){-1,1,0},
            1.0f, 0.22f, 0.22f, 0.55f);
}

/* ---------------- P3: clear depth/stencil word ----------------------- */
static void draw_p3_clearword(void) {
  load_identity_2d();
  jkaGLClearColor(0.10f, 0.10f, 0.12f, 1.0f);
  jkaGLClearDepth(0.25);
  jkaGLClearStencil(0xA5);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

  /* A: window depth 0.20 < clear 0.25 -> LESS passes -> VISIBLE */
  jkaGLDepthFunc(GL_LESS);
  quad_flat((V3){-0.95f,-0.5f,-0.6f}, (V3){-0.35f,-0.5f,-0.6f},
            (V3){-0.35f, 0.5f,-0.6f}, (V3){-0.95f, 0.5f,-0.6f},
            0.15f, 0.95f, 0.20f, 1.0f);
  /* B: window depth 0.30 > clear 0.25 -> LESS fails -> INVISIBLE */
  quad_flat((V3){-0.30f,-0.5f,-0.4f}, (V3){0.30f,-0.5f,-0.4f},
            (V3){0.30f, 0.5f,-0.4f}, (V3){-0.30f, 0.5f,-0.4f},
            0.95f, 0.15f, 0.15f, 1.0f);
  /* C: stencil == 0xA5 ? VISIBLE : invisible (depth test off) */
  jkaGLDisable(GL_DEPTH_TEST);
  jkaGLEnable(GL_STENCIL_TEST);
  jkaGLStencilFunc(GL_EQUAL, 0xA5, 0xFFu);
  jkaGLStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
  quad_flat((V3){0.35f,-0.5f,0.0f}, (V3){0.95f,-0.5f,0.0f},
            (V3){0.95f, 0.5f,0.0f}, (V3){0.35f, 0.5f,0.0f},
            0.20f, 0.40f, 1.00f, 1.0f);
}

/* ---------------- P4: depth precision chart -------------------------- */
static void draw_p4_precision(unsigned frame) {
  static const float gaps[6] = { 0.0f, 0.002f, 0.005f, 0.01f, 0.02f, 0.05f };
  int i;
  load_perspective(50.0, 400.0 / 240.0, 1.0, 160.0);
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLTranslatef(0.6f * sinf(frame * 0.011f), 0.0f, 0.0f);
  jkaGLClearColor(0.05f, 0.05f, 0.08f, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  for (i = 0; i < 6; i++) {
    float yc = 8.0f - 3.2f * (float)i;
    float zr = -60.0f, zg = -60.0f + gaps[i];
    quad_flat((V3){-14.0f,yc-1.3f,zr}, (V3){14.0f,yc-1.3f,zr},
              (V3){14.0f,yc+1.3f,zr}, (V3){-14.0f,yc+1.3f,zr},
              0.90f, 0.15f, 0.12f, 1.0f);
    quad_flat((V3){-14.0f,yc-1.3f,zg}, (V3){14.0f,yc-1.3f,zg},
              (V3){14.0f,yc+1.3f,zg}, (V3){-14.0f,yc+1.3f,zg},
              0.15f, 0.90f, 0.25f, 1.0f);
  }
}

/* ---------------- P5: decal / polygon offset A/B --------------------- */
static void cross_at(float cx, float z) {
  /* a plus-sign of two thin quads, exactly in the wall plane */
  quad_flat((V3){cx-0.18f,-1.1f,z}, (V3){cx+0.18f,-1.1f,z},
            (V3){cx+0.18f, 1.1f,z}, (V3){cx-0.18f, 1.1f,z},
            0.95f, 0.20f, 0.15f, 1.0f);
  quad_flat((V3){cx-1.1f,-0.18f,z}, (V3){cx+1.1f,-0.18f,z},
            (V3){cx+1.1f, 0.18f,z}, (V3){cx-1.1f, 0.18f,z},
            0.95f, 0.20f, 0.15f, 1.0f);
}

static void draw_p5_decal(unsigned frame) {
  load_perspective(55.0, 400.0 / 240.0, 1.0, 60.0);
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLTranslatef(0.15f * sinf(frame * 0.017f), 0.0f, 0.0f);
  jkaGLClearColor(0.06f, 0.06f, 0.07f, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  jkaGLDepthFunc(GL_LEQUAL);
  /* the wall, two halves */
  quad_flat((V3){-4.2f,-2.4f,-8.0f}, (V3){-0.1f,-2.4f,-8.0f},
            (V3){-0.1f, 2.4f,-8.0f}, (V3){-4.2f, 2.4f,-8.0f},
            0.72f, 0.72f, 0.75f, 1.0f);
  quad_flat((V3){ 0.1f,-2.4f,-8.0f}, (V3){ 4.2f,-2.4f,-8.0f},
            (V3){ 4.2f, 2.4f,-8.0f}, (V3){ 0.1f, 2.4f,-8.0f},
            0.72f, 0.72f, 0.75f, 1.0f);
  /* left cross: coplanar, NO offset — must speckle under the sway */
  cross_at(-2.15f, -8.0f);
  /* right cross: coplanar + the renderer's decal offset (-1,-2) */
  jkaGLEnable(GL_POLYGON_OFFSET_FILL);
  jkaGLPolygonOffset(-1.0f, -2.0f);
  cross_at(2.15f, -8.0f);
  jkaGLDisable(GL_POLYGON_OFFSET_FILL);
  jkaGLPolygonOffset(0.0f, 0.0f);
}

/* ---------------- P6: TexEnv env colour ------------------------------ */
static void draw_p6_envcolor(void) {
  static const GLfloat ENV_RED[4] = { 1.0f, 0.05f, 0.05f, 1.0f };
  jkaGLMatrixMode(GL_PROJECTION);
  jkaGLLoadIdentity();
  jkaGLOrtho(-1.0, 1.0, -0.75, 0.75, -1.0, 1.0);
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLLoadIdentity();
  jkaGLClearColor(0.05f, 0.05f, 0.10f, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  jkaGLDisable(GL_DEPTH_TEST);

  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGLEnable(GL_TEXTURE_2D);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texRamp);
  jkaGLTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_BLEND);
  /* left: env colour (0,0,0,0) — the GL default, set explicitly so
   * every cycle is deterministic; BLEND fades green -> env colour. */
  jkaGLTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, ENV_ZERO);
  quad_tex(-0.92f, -0.5f, -0.06f, 0.5f, 0.0f, 0.25f, 0.95f, 0.25f, 1.0f);
  /* right: env colour red via TexEnvfv — fades green -> red. */
  jkaGLTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, ENV_RED);
  quad_tex(0.06f, -0.5f, 0.92f, 0.5f, 0.0f, 0.25f, 0.95f, 0.25f, 1.0f);
}

/* ---------------- phase machinery ------------------------------------ */
static const char *phase_name(int phase) {
  switch (phase) {
    case 0: return "P1-FOG corridor, LINEAR fog start=8 end=32, near=1 far=60";
    case 1: return "P2-STENCIL StencilOpSeparate split: outside cube net 0, inside cube net 255, red tint where != 0";
    case 2: return "P3-CLEARWORD clear depth 0.25 / stencil 0xA5 probes";
    case 3: return "P4-PRECISION gap chart at 60 units (gaps 0/.002/.005/.01/.02/.05)";
    case 4: return "P5-DECAL coplanar crosses: left no offset, right PolygonOffset(-1,-2)";
    default: return "P6-ENVCOLOR BLEND quads: left env (0,0,0,0), right env red via TexEnvfv";
  }
}

static const char *phase_expect(int phase) {
  switch (phase) {
    case 0: return "EXPECT: near panels crisp colour, far panels melt into pale blue; FOGLUT log visibility factors run low->high (far->near)";
    case 1: return "EXPECT: red tint everywhere EXCEPT the pale-blue cube silhouette stays clean";
    case 2: return "EXPECT: left GREEN block visible, middle RED block NOT visible, right BLUE block visible";
    case 3: return "EXPECT: only the top band (gap 0) speckles/shimmers; bands 2-6 solid green";
    case 4: return "EXPECT: left red cross speckles/flickers, right red cross solid on the wall";
    default: return "EXPECT: left quad fades green->black, right quad fades green->red";
  }
}

static void draw_frame(unsigned frame) {
  int phase = (frame / PHASE_FRAMES) % NUM_PHASES;
  jkaGL_PlatformBeginFrame();
  reset_state();
  switch (phase) {
    case 0: draw_p1_fog(); break;
    case 1: draw_p2_stencil(); break;
    case 2: draw_p3_clearword(); break;
    case 3: draw_p4_precision(frame); break;
    case 4: draw_p5_decal(frame); break;
    default: draw_p6_envcolor(); break;
  }
  jkaGL_PlatformPresent(0);
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  g_t0 = now_ms();

  gfxInitDefault();
  consoleInit(GFX_BOTTOM, NULL);
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s M1 state scene\n", BUILD_NUMBER, BUILD_TAG);
  printf("log: %s\n", LOG_PATH);

  mkdir(PORT_DIR, 0777);
  { FILE *f = fopen(LOG_PATH, "a"); if (f) { fclose(f); g_log_ok = 1; } }

  logline("JKA3DS BUILD %d tag=%s rsf-SystemModeExt=178MB", BUILD_NUMBER, BUILD_TAG);

  bool isN3DS = false;
  APT_CheckNew3DS(&isN3DS);
  logline("MODEL new3ds=%d", isN3DS ? 1 : 0);

  Handle resLimit = 0;
  if (R_SUCCEEDED(svcGetResourceLimit(&resLimit, CUR_PROCESS_HANDLE))) {
    ResourceLimitType names[1] = { RESLIMIT_COMMIT };
    s64 lim[1] = {0};
    if (R_SUCCEEDED(svcGetResourceLimitLimitValues(lim, resLimit, names, 1))) {
      logline("APPMEMALLOC limit = %lld bytes (%.1f MiB) verdict = %s", lim[0], lim[0] / 1048576.0,
              lim[0] == EXPECTED_COMMIT_178 ? "MATCHES 178MB PROFILE" : "NOT 178MB (.3dsx run or profile did not take)");
    }
    svcCloseHandle(resLimit);
  }

  jkaGL_SetLogFn(layer_log);
  if (!jkaGL_PlatformInit()) {
    logline("STATE-SCENE platform init FAILED - no frame drawn");
    gfxExit();
    return 1;
  }
  logline("CAPABILITY VERSION = %s", (const char *)jkaGLGetString(GL_VERSION));
  logline("CAPABILITY RENDERER = %s", (const char *)jkaGLGetString(GL_RENDERER));
  logline("CAPABILITY EXTENSIONS = %s", (const char *)jkaGLGetString(GL_EXTENSIONS));

  scene_init();
  logline("P4 theory: one 24-bit depth LSB at 60 units, near=1: ~%.5f units (gaps >= 0.002 should be stable)",
          3600.0 / 16777216.0);
  logline("READY - state scene cycling P1..P6, %d frames each; HOME to suspend, START to exit", PHASE_FRAMES);

  unsigned frame = 0;
  int cur_phase = -1;
  u64 last_report = now_ms();
  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START) break;
    int phase = (frame / PHASE_FRAMES) % NUM_PHASES;
    if (phase != cur_phase) {
      cur_phase = phase;
      logline("PHASE %s begin frame=%u", phase_name(phase), frame);
      logline("%s", phase_expect(phase));
    }
    if (frame == 0) logline("FRAME 0 begin (first draw through the layer)");
    draw_frame(frame++);
    if (frame == 1) logline("FRAME 0 presented (first frame completed the full draw+present path)");
    if (frame % 120 == 0) {
      u64 t = now_ms();
      logline("FRAME %u elapsed=%llu ms (%.1f ms/frame over last 120)", frame,
              (unsigned long long)(t - g_t0), (t - last_report) / 120.0);
      last_report = t;
    }
  }

  logline("STATE-SCENE DONE frames=%u elapsed=%llu ms", frame, (unsigned long long)(now_ms() - g_t0));
  logline("START pressed - process alive after any suspend");
  logline("CLEAN-EXIT markers: closing GL/gfx now");
  jkaGL_PlatformShutdown();
  gfxExit();
  FILE *f = fopen(LOG_PATH, "a");
  if (f) { fprintf(f, "JKA3DS BUILD %d tag=%s EXIT clean\n", BUILD_NUMBER, BUILD_TAG); fclose(f); }
  return 0;
}
