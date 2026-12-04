/*
 * Jedi Knight 3DS — Build 8 (M2: BSP world rendering, glow-gate fix)
 *
 * The first build that runs the actual engine renderer: OpenJK's
 * rd-vanilla, compiled for ARM11 against our clean-room GL layer
 * (the qgl.h retarget from Spike A), hosted by a small harness that
 * provides refimport_t (see ri.cpp) instead of the full engine.
 *
 * The harness opens Nate's retail archives in sdmc:/jka/base/ through
 * pk3fs, calls GetRefAPI + BeginRegistration (which runs the
 * renderer's own R_Init against the layer), loads a real retail map
 * with the engine's own BSP loader (RE_LoadWorldMap), then renders
 * the world from the map's own spawn point with a slow scripted pan.
 * No game logic, no entities — world surfaces, lightmaps and sky
 * through rd-vanilla + our layer.
 *
 * House style: build number on log line 1, flush-per-line SD log,
 * HOME suspend survival, START to exit, clean-exit line.
 *
 * Build 8 vs 7: M2 PATCH 03 (rd-vanilla/tr_arb.cpp) — ARB_InitGlowShaders
 * now honours g_bDynamicGlowSupported instead of the macro-retargeted
 * qglGenProgramsARB address test, which could never fail and led to the
 * assert(iErrPos == -1) abort that silently killed Build 7 during
 * R_InitShaders. See phase2/hardware-verdict-build7.md.
 *
 * Log: sdmc:/jka/build8.log
 */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <string>

#include "harness_log.h"
#include "pk3fs.h"
#include "ri.h"
#include "qcommon/q_math.h" /* AnglesToAxis */

#include "jka_gl.h"
#include "jka_gl_platform.h"

#include "qcommon/qfiles.h" /* dheader_t / LUMP_* for the harness's own spawn+vis parse */

extern "C" refexport_t *QDECL GetRefAPI(int apiVersion, refimport_t *refimp);

#define BUILD_NUMBER 8
#define BUILD_TAG "JKP2-M2WORLD-178"
#define LOG_PATH "sdmc:/jka/build8.log"
#define PORT_DIR "sdmc:/jka"
#define BASE_DIR "sdmc:/jka/base"
#define EXPECTED_COMMIT_178 (186646528LL)

/* The M2 target map (see phase2/m2-map-selection.md): academy5 —
 * the smallest real SP map (1.53 MiB, Yavin academy hub), only 10
 * texture/shader names, 22 lightmap pages, spawn (-1408 272 728)
 * angle 270. Chosen over the smaller duel maps for its proper
 * lightmap lump and SP provenance. */
#ifndef M2_MAP_BSP
#define M2_MAP_BSP "maps/academy5.bsp"
#endif
#ifndef M2_MAP_NAME
#define M2_MAP_NAME "academy5"
#endif

u32 __ctru_heap_size = 96 * 1024 * 1024;
u32 __ctru_linear_heap_size = 48 * 1024 * 1024;

static refexport_t *re = NULL;
static refimport_t g_ri; /* the renderer's own global `ri` gets a copy of this in GetRefAPI */

/* ------------------------------------------------------------------ */
/* BSP spawn / vis extraction (harness camera scripting only — the    */
/* engine's own loader does the real work in RE_LoadWorldMap)         */
/* ------------------------------------------------------------------ */

static bool FindSpawn(const byte *bsp, int bspLen, vec3_t origin, float *yaw) {
  const dheader_t *hdr = (const dheader_t *)bsp;
  int ofs = (int)hdr->lumps[LUMP_ENTITIES].fileofs;
  int len = (int)hdr->lumps[LUMP_ENTITIES].filelen;
  if (ofs <= 0 || len <= 0 || ofs + len > bspLen) return false;
  std::string ents((const char *)bsp + ofs, (size_t)len);
  /* find a spawn entity block, then its origin/angle keys */
  const char *classes[] = {"info_player_deathmatch", "info_player_start", "info_player_coop", NULL};
  for (int c = 0; classes[c]; c++) {
    size_t pos = ents.find(classes[c]);
    if (pos == std::string::npos) continue;
    size_t blockEnd = ents.find('}', pos);
    std::string block = ents.substr(pos, blockEnd == std::string::npos ? std::string::npos : blockEnd - pos);
    float ox = 0, oy = 0, oz = 0, ang = 0;
    bool haveOrigin = false;
    size_t op = block.find("\"origin\"");
    if (op != std::string::npos) {
      const char *s = block.c_str() + op + 8;
      haveOrigin = sscanf(s, " \"%f %f %f\"", &ox, &oy, &oz) == 3;
    }
    size_t ap = block.find("\"angle\"");
    if (ap != std::string::npos) sscanf(block.c_str() + ap + 7, " \"%f\"", &ang);
    if (haveOrigin) {
      origin[0] = ox; origin[1] = oy; origin[2] = oz;
      *yaw = ang;
      HLog("SPAWN %s at (%.0f %.0f %.0f) angle %.0f", classes[c], ox, oy, oz, ang);
      return true;
    }
  }
  return false;
}

static byte *ExtractVis(const byte *bsp, int bspLen, int *numClusters, int *clusterBytes) {
  const dheader_t *hdr = (const dheader_t *)bsp;
  int ofs = (int)hdr->lumps[LUMP_VISIBILITY].fileofs;
  int len = (int)hdr->lumps[LUMP_VISIBILITY].filelen;
  if (ofs <= 0 || len <= 8 || ofs + len > bspLen) return NULL;
  const int *hdrInts = (const int *)(bsp + ofs);
  *numClusters = hdrInts[0];
  *clusterBytes = hdrInts[1];
  byte *vis = (byte *)malloc((size_t)(len - 8));
  memcpy(vis, bsp + ofs + 8, (size_t)(len - 8));
  return vis;
}

/* ------------------------------------------------------------------ */

static void RunBuild(void) {
  /* --- filesystem over the retail archives --- */
  if (!pk3fs::Init(BASE_DIR)) {
    HLog("FATAL: no pk3 archives opened in %s — is the data in place?", BASE_DIR);
    return;
  }

  /* --- GL layer up first (WIN_Init only reports its config) --- */
  jkaGL_SetLogFn(HLogLayer);
  if (!jkaGL_PlatformInit()) {
    HLog("FATAL: GL layer platform init failed");
    return;
  }
  HLog("CAPABILITY VERSION = %s", (const char *)jkaGLGetString(GL_VERSION));
  HLog("CAPABILITY RENDERER = %s", (const char *)jkaGLGetString(GL_RENDERER));
  HLog("CAPABILITY EXTENSIONS = %s", (const char *)jkaGLGetString(GL_EXTENSIONS));

  /* --- refimport + renderer entry --- */
  M2_FillRefImport(&g_ri);
  M2_PreseedCvar("r_picmip", "1");   /* halve texture dimensions at load: 256-unit layer, VRAM budget */
  M2_PreseedCvar("r_speeds", "1");   /* renderer's own per-frame counters into the log for the first seconds */
  re = GetRefAPI(REF_API_VERSION, &g_ri);
  if (!re) {
    HLog("FATAL: GetRefAPI returned NULL (REF_API_VERSION=%d)", REF_API_VERSION);
    return;
  }
  HLog("RE GetRefAPI ok (api %d)", REF_API_VERSION);

  glconfig_t glConfig;
  memset(&glConfig, 0, sizeof(glConfig));
  re->BeginRegistration(&glConfig);
  HLog("RE BeginRegistration: %dx%d color=%d depth=%d stencil=%d maxTexSize=%d maxActiveTex=%d texEnvAdd=%d",
       glConfig.vidWidth, glConfig.vidHeight, glConfig.colorBits, glConfig.depthBits, glConfig.stencilBits,
       glConfig.maxTextureSize, glConfig.maxActiveTextures, (int)glConfig.textureEnvAddAvailable);

  /* --- read the BSP once ourselves: spawn anchor + CM vis data --- */
  vec3_t spawn = {0, 0, 0};
  float spawnYaw = 0;
  bool haveSpawn = false;
  {
    void *bspBuf = NULL;
    int bspLen = pk3fs::ReadFile(M2_MAP_BSP, &bspBuf);
    if (bspLen > 0 && bspBuf) {
      HLog("BSP %s: %d bytes (harness copy for spawn/vis)", M2_MAP_BSP, bspLen);
      haveSpawn = FindSpawn((const byte *)bspBuf, bspLen, spawn, &spawnYaw);
      int nc = 0, cb = 0;
      byte *vis = ExtractVis((const byte *)bspBuf, bspLen, &nc, &cb);
      if (vis) M2_SetVisData(vis, nc, cb); /* buffer intentionally leaked: lives for the run */
      pk3fs::Free(bspBuf);
    } else {
      HLog("BSP %s: harness copy NOT read (engine load will fail too if the file is absent)", M2_MAP_BSP);
    }
  }
  if (!haveSpawn) HLog("SPAWN none found — camera at origin (0 0 64), expect a poor view");

  /* --- load the world with the engine's own loader --- */
  HLog("LOAD RegisterMedia_LevelLoadBegin(%s)", M2_MAP_NAME);
  re->RegisterMedia_LevelLoadBegin(M2_MAP_NAME, eForceReload_NOTHING, qfalse);
  u64 loadT0 = osGetTime();
  re->LoadWorld(M2_MAP_BSP);
  HLog("LOAD LoadWorld(%s) done in %llu ms, ri mem live = %lld bytes", M2_MAP_BSP,
       (unsigned long long)(osGetTime() - loadT0), M2_MemLiveTotal());
  re->RegisterMedia_LevelLoadEnd();
  re->EndRegistration();
  HLog("LOAD registration complete — rendering");

  /* --- scripted camera: spawn point, slow full pan --- */
  vec3_t vieworg;
  VectorCopy(spawn, vieworg);
  vieworg[2] += haveSpawn ? 40.0f : 64.0f;

  const float aspect = 400.0f / 240.0f;
  const float fovX = 90.0f;
  const float fovY = 2.0f * atanf(tanf(fovX * (float)M_PI / 360.0f) / aspect) * 360.0f / (float)M_PI;

  u64 runT0 = osGetTime();
  u64 lastSummary = runT0;
  unsigned frame = 0;
  bool speedsOn = true;

  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START) break;

    u64 now = osGetTime();
    float tSec = (now - runT0) / 1000.0f;

    if (speedsOn && frame > 240) {
      /* ~4 s of the renderer's own r_speeds counters is plenty, and
       * per-frame logging would distort the timings after that. */
      M2_SetCvar("r_speeds", "0");
      speedsOn = false;
      HLog("NOTE r_speeds off after frame %u (timings from here are clean)", frame);
    }

    vec3_t angles;
    angles[PITCH] = 6.0f * sinf(tSec * 0.23f);
    angles[YAW] = spawnYaw + tSec * 6.0f; /* one full pan per minute */
    angles[ROLL] = 0;

    refdef_t refdef;
    memset(&refdef, 0, sizeof(refdef));
    refdef.x = 0;
    refdef.y = 0;
    refdef.width = 400;
    refdef.height = 240;
    refdef.fov_x = fovX;
    refdef.fov_y = fovY;
    VectorCopy(vieworg, refdef.vieworg);
    AnglesToAxis(angles, refdef.viewaxis);
    refdef.time = (int)(now - runT0);
    refdef.rdflags = 0;
    M2_SetFrameTime(refdef.time);

    jkaGL_PlatformBeginFrame();
    M2_MarkFrameBegun();
    re->BeginFrame(STEREO_CENTER);
    re->ClearScene();
    re->RenderScene(&refdef);
    int frontMs = 0, backMs = 0;
    re->EndFrame(&frontMs, &backMs);
    M2_PresentIfNeeded();
    frame++;

    if (now - lastSummary >= 10000) {
      HLog("FRAME %u t=%.1fs avg=%.2f ms/frame over the run so far, ri mem live = %lld bytes",
           frame, tSec, frame ? (double)(now - runT0) / frame : 0.0, M2_MemLiveTotal());
      lastSummary = now;
    }
  }

  u64 runMs = osGetTime() - runT0;
  HLog("SUMMARY frames=%u elapsed=%llu ms avg=%.2f ms/frame ri mem live = %lld bytes",
       frame, (unsigned long long)runMs, frame ? (double)runMs / frame : 0.0, M2_MemLiveTotal());

  re->Shutdown(qtrue, qfalse);
  HLog("RE Shutdown done");
  jkaGL_PlatformShutdown();
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;

  gfxInitDefault();
  consoleInit(GFX_BOTTOM, NULL);
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s M2 BSP world rendering (glow-gate fix)\n", BUILD_NUMBER, BUILD_TAG);

  mkdir(PORT_DIR, 0777);
  HLogOpen(LOG_PATH);
  HLog("JKA3DS BUILD %d tag=%s rsf-SystemModeExt=178MB", BUILD_NUMBER, BUILD_TAG);

  bool isN3DS = false;
  APT_CheckNew3DS(&isN3DS);
  HLog("MODEL new3ds=%d", isN3DS ? 1 : 0);

  Handle resLimit = 0;
  if (R_SUCCEEDED(svcGetResourceLimit(&resLimit, CUR_PROCESS_HANDLE))) {
    ResourceLimitType names[1] = { RESLIMIT_COMMIT };
    s64 lim[1] = {0};
    if (R_SUCCEEDED(svcGetResourceLimitLimitValues(lim, resLimit, names, 1))) {
      HLog("APPMEMALLOC limit = %lld bytes (%.1f MiB) verdict = %s", lim[0], lim[0] / 1048576.0,
           lim[0] == EXPECTED_COMMIT_178 ? "MATCHES 178MB PROFILE" : "NOT 178MB (.3dsx run or profile did not take)");
    }
    svcCloseHandle(resLimit);
  }

  if (setjmp(g_riJump) == 0) {
    g_riJumpArmed = true;
    RunBuild();
    g_riJumpArmed = false;
  } else {
    g_riJumpArmed = false;
    HLog("FATAL (renderer error, recovered): the run ended on a renderer error, not a crash — see the RI-ERROR / COM-ERROR line above for the cause.");
  }

  HLog("JKA3DS BUILD %d tag=%s EXIT clean", BUILD_NUMBER, BUILD_TAG);
  gfxExit();
  return 0;
}
