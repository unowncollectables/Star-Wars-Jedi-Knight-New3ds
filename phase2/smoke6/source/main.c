/*
 * Jedi Knight 3DS — Build 6 (Spike A ladder: clip-space fix verification)
 *
 * Build 5's log was flawless and the screen was solid clear-blue: the
 * geometry was submitted but never visible. Root cause, proven from
 * citro3d's own matrices (phase2/clip-space-analysis-build6.md): the
 * layer's MVP fold targeted clip z in [0,1], but PICA200 clip space
 * is z in [-1,0] — every fragment was hardware z-clipped. The fold,
 * the tilt (row swap, not in-row permutation) and the uniform upload
 * (rows verbatim, no transpose) are all fixed in the layer.
 *
 * This build is the confirmation ladder. Four phases cycle, ~4 s
 * each, all through the SAME layer:
 *   P1 RAW    — identity matrices, no texture, no depth test: one
 *               big red/green/blue vertex-coloured triangle via
 *               client arrays. Reference phase: isolates draw
 *               submission + MVP identity + TEV passthrough.
 *   P2 SCENE  — the exact Build 5 scene (ortho, textured triangle
 *               via client arrays + drifting two-texture combiner
 *               quad via immediate mode, depth test on).
 *   P3 NODEPTH— the Build 5 scene with the depth test OFF, on a
 *               magenta-tinted clear. If P2 fails but P3 shows,
 *               depth is still implicated.
 *   P4 CULL   — the Build 5 scene with GL_CULL_FACE on (BACK/CCW).
 *               If only P4 loses the shapes, winding/cull mapping
 *               is implicated.
 * At each phase start the app arms the layer's one-shot CLIPLOG,
 * which logs the first submission's vertex count, cull/depth state
 * and the clip coordinates of its first vertices (computed by the
 * layer's own matrix code) into this log.
 *
 * House style: build number on log line 1, flush-per-line SD log,
 * HOME suspend survival markers, clean-exit line.
 *
 * Log: sdmc:/jka/build6.log
 */
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <sys/stat.h>

#include "jka_gl.h"
#include "jka_gl_platform.h"

#define BUILD_NUMBER 6
#define BUILD_TAG "JKP2-LADDER-178"
#define LOG_PATH "sdmc:/jka/build6.log"
#define PORT_DIR "sdmc:/jka"
#define EXPECTED_COMMIT_178 (186646528LL)
#define PHASE_FRAMES 240 /* ~4 s per phase at 60 fps */

u32 __ctru_heap_size = 16 * 1024 * 1024;
u32 __ctru_linear_heap_size = 8 * 1024 * 1024;

static int g_log_ok = 0;
static u64 g_t0 = 0;

static void logline(const char *fmt, ...) {
  char buf[640];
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

/* layer log lines land in the same house log */
static void layer_log(const char *line) { logline("GL %s", line); }

static u64 now_ms(void) { return osGetTime(); }

/* ---------------- procedural textures (as Build 5) ---------------- */

static void make_checker(GLubyte *px, int w, int h) {
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      GLubyte *p = px + (y * w + x) * 4;
      int on = ((x >> 3) + (y >> 3)) & 1;
      p[0] = on ? 235 : 30;  p[1] = on ? 200 : 60;
      p[2] = on ? 40 : 160;  p[3] = 255;
    }
}

static void make_cross(GLubyte *px, int w, int h) {
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      GLubyte *p = px + (y * w + x) * 4;
      int bar = (abs(x - w / 2) < 4) || (abs(y - h / 2) < 4);
      p[0] = bar ? 255 : 0;  p[1] = bar ? 120 : 0;
      p[2] = bar ? 0 : 90;   p[3] = 255;
    }
}

static GLuint g_texA = 0, g_texB = 0;

static void scene_init(void) {
  static GLubyte bufA[64 * 64 * 4], bufB[64 * 64 * 4];
  logline("SCENE begin (texA checker mipmapped/linear, texB cross non-mip/VRAM)");
  make_checker(bufA, 64, 64);
  make_cross(bufB, 64, 64);

  logline("SCENE texA upload begin");
  jkaGLGenTextures(1, &g_texA);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texA);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  jkaGLTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, bufA);
  logline("SCENE texA upload done A=%u", g_texA);

  logline("SCENE texB upload begin");
  jkaGLGenTextures(1, &g_texB);
  jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texB);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  jkaGLTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  jkaGLTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, bufB);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);

  logline("SCENE texB upload done B=%u", g_texB);
  logline("SCENE textures uploaded A=%u B=%u (64x64 RGBA, A mipmapped)", g_texA, g_texB);
}

/* ---------------- phases ---------------- */

/* P1: raw reference — identity matrices, untextured, no depth test.
 * One big vertex-coloured triangle through client arrays. Through
 * the fixed tilt it appears rotated; presence is the verdict. */
static void draw_phase_raw(void) {
  static const GLfloat pos[9]  = { -0.90f, -0.80f, 0.0f,   0.90f, -0.80f, 0.0f,   0.0f, 0.85f, 0.0f };
  static const GLfloat col[12] = { 1,0,0,1,   0,1,0,1,   0,0,1,1 };

  jkaGLClearColor(0.05f, 0.07f, 0.16f, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
  jkaGLDisable(GL_TEXTURE_2D);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGLDisable(GL_TEXTURE_2D);
  jkaGLDisable(GL_DEPTH_TEST);
  jkaGLDisable(GL_CULL_FACE);

  jkaGLMatrixMode(GL_PROJECTION);
  jkaGLLoadIdentity();
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLLoadIdentity();

  jkaGLEnableClientState(GL_VERTEX_ARRAY);
  jkaGLEnableClientState(GL_COLOR_ARRAY);
  jkaGLVertexPointer(3, GL_FLOAT, 0, pos);
  jkaGLColorPointer(4, GL_FLOAT, 0, col);
  jkaGLDrawArrays(GL_TRIANGLES, 0, 3);
  jkaGLDisableClientState(GL_VERTEX_ARRAY);
  jkaGLDisableClientState(GL_COLOR_ARRAY);
}

/* P2/P3/P4: the Build 5 scene. depth_on toggles the depth test,
 * cull_on enables GL_CULL_FACE (BACK / CCW defaults). */
static void draw_phase_scene(unsigned frame, int depth_on, int cull_on,
                             float cr, float cg, float cb) {
  float drift = ((frame % 240) < 120) ? (frame % 240) / 120.0f : 2.0f - (frame % 240) / 120.0f;
  float qx = -0.85f + drift * 0.5f;

  jkaGLClearColor(cr, cg, cb, 1.0f);
  jkaGLClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  jkaGLEnable(GL_TEXTURE_2D);
  if (depth_on) {
    jkaGLEnable(GL_DEPTH_TEST);
    jkaGLDepthFunc(GL_LEQUAL);
  } else {
    jkaGLDisable(GL_DEPTH_TEST);
  }
  if (cull_on) jkaGLEnable(GL_CULL_FACE);
  else          jkaGLDisable(GL_CULL_FACE);

  jkaGLMatrixMode(GL_PROJECTION);
  jkaGLLoadIdentity();
  jkaGLOrtho(-1.0, 1.0, -0.75, 0.75, -1.0, 1.0);
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLLoadIdentity();

  /* --- textured triangle, CLIENT ARRAYS, unit0 MODULATE --- */
  static const GLfloat tri_pos[9] = { -0.80f, -0.55f, 0.0f,  -0.10f, -0.55f, 0.0f,  -0.45f, 0.45f, 0.0f };
  static const GLfloat tri_tc[6]  = { 0.0f, 0.0f,  1.0f, 0.0f,  0.5f, 1.0f };
  static const GLfloat tri_col[12] = { 1,1,1,1,  1,1,1,1,  1,1,1,1 };

  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texA);
  jkaGLTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  jkaGLEnableClientState(GL_VERTEX_ARRAY);
  jkaGLEnableClientState(GL_TEXTURE_COORD_ARRAY);
  jkaGLEnableClientState(GL_COLOR_ARRAY);
  jkaGLVertexPointer(3, GL_FLOAT, 0, tri_pos);
  jkaGLTexCoordPointer(2, GL_FLOAT, 0, tri_tc);
  jkaGLColorPointer(4, GL_FLOAT, 0, tri_col);
  jkaGLDrawArrays(GL_TRIANGLES, 0, 3);
  jkaGLDisableClientState(GL_VERTEX_ARRAY);
  jkaGLDisableClientState(GL_TEXTURE_COORD_ARRAY);
  jkaGLDisableClientState(GL_COLOR_ARRAY);

  /* --- two-texture quad, IMMEDIATE MODE, unit0 MODULATE + unit1 ADD --- */
  jkaGLPushMatrix();
  jkaGLTranslatef(qx, 0.0f, 0.0f);
  jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
  jkaGLEnable(GL_TEXTURE_2D);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texB);
  jkaGLTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_ADD);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGLBindTexture(GL_TEXTURE_2D, g_texA);
  jkaGLTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

  jkaGLBegin(GL_TRIANGLE_STRIP);
  jkaGLColor4f(0.9f, 0.9f, 0.9f, 1.0f);
  jkaGLTexCoord2f(0.0f, 0.0f); jkaGLMultiTexCoord2fARB(GL_TEXTURE1_ARB, 0.0f, 0.0f); jkaGLVertex3f(0.05f, -0.50f, 0.0f);
  jkaGLTexCoord2f(1.0f, 0.0f); jkaGLMultiTexCoord2fARB(GL_TEXTURE1_ARB, 1.0f, 0.0f); jkaGLVertex3f(0.75f, -0.50f, 0.0f);
  jkaGLTexCoord2f(0.0f, 1.0f); jkaGLMultiTexCoord2fARB(GL_TEXTURE1_ARB, 0.0f, 1.0f); jkaGLVertex3f(0.05f,  0.50f, 0.0f);
  jkaGLTexCoord2f(1.0f, 1.0f); jkaGLMultiTexCoord2fARB(GL_TEXTURE1_ARB, 1.0f, 1.0f); jkaGLVertex3f(0.75f,  0.50f, 0.0f);
  jkaGLEnd();
  jkaGLPopMatrix();
}

static const char *phase_name(int phase) {
  switch (phase) {
    case 0: return "P1-RAW identity untextured vertex-colour triangle, no depth";
    case 1: return "P2-SCENE Build5 scene, depth on";
    case 2: return "P3-NODEPTH Build5 scene, depth OFF, magenta clear";
    default: return "P4-CULL Build5 scene, GL_CULL_FACE on (BACK/CCW)";
  }
}

static void draw_frame(unsigned frame) {
  int phase = (frame / PHASE_FRAMES) % 4;
  jkaGL_PlatformBeginFrame();
  switch (phase) {
    case 0: draw_phase_raw(); break;
    case 1: draw_phase_scene(frame, 1, 0, 0.05f, 0.07f, 0.16f); break;
    case 2: draw_phase_scene(frame, 0, 0, 0.16f, 0.05f, 0.12f); break;
    default: draw_phase_scene(frame, 1, 1, 0.05f, 0.07f, 0.16f); break;
  }
  jkaGL_PlatformPresent(0);
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  g_t0 = now_ms();

  gfxInitDefault();
  consoleInit(GFX_BOTTOM, NULL);
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s Spike A ladder\n", BUILD_NUMBER, BUILD_TAG);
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
    logline("SMOKE platform init FAILED - no frame drawn");
    gfxExit();
    return 1;
  }
  logline("CAPABILITY VERSION = %s", (const char *)jkaGLGetString(GL_VERSION));
  logline("CAPABILITY RENDERER = %s", (const char *)jkaGLGetString(GL_RENDERER));
  logline("CAPABILITY EXTENSIONS = %s", (const char *)jkaGLGetString(GL_EXTENSIONS));
  GLint maxu = 0, maxtex = 0;
  jkaGLGetIntegerv(GL_MAX_TEXTURE_UNITS_ARB, &maxu);
  jkaGLGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxtex);
  logline("CAPABILITY maxTextureUnits=%d maxTextureSize=%d (glow gate needs >=4 units + rect tex + ARB programs: NOT advertised)", maxu, maxtex);

  scene_init();
  logline("READY - ladder cycling P1..P4, %d frames each; HOME to suspend, START to exit", PHASE_FRAMES);

  unsigned frame = 0;
  int cur_phase = -1;
  u64 last_report = now_ms();
  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START) break;
    int phase = (frame / PHASE_FRAMES) % 4;
    if (phase != cur_phase) {
      cur_phase = phase;
      logline("PHASE %s begin frame=%u", phase_name(phase), frame);
      jkaGLDebugArmClipLog();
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

  logline("SMOKE DONE frames=%u elapsed=%llu ms", frame, (unsigned long long)(now_ms() - g_t0));
  logline("START pressed - process alive after any suspend");
  logline("CLEAN-EXIT markers: closing GL/gfx now");
  jkaGL_PlatformShutdown();
  gfxExit();
  FILE *f = fopen(LOG_PATH, "a");
  if (f) { fprintf(f, "JKA3DS BUILD %d tag=%s EXIT clean\n", BUILD_NUMBER, BUILD_TAG); fclose(f); }
  return 0;
}
