/*
 * Jedi Knight 3DS — Build 16 (LoadScreen tex2d fix + indexed
 * unique-vertex perf candidate; FLOORLOG/TEXLIVE + re-assert kept)
 *
 * Build 16 changes:
 *  (1) LOADSCREEN TEX2D FIX (night-shift F2, convicted): Build 15's
 *      LoadScreen disabled GL_TEXTURE_2D on both units and restored
 *      neither; the renderer never re-enables unit0, so TEV stage0
 *      was passthrough all run and the floor diffuse was never
 *      sampled (Build 15's visual floor test void). LoadScreen now
 *      saves each unit's tex2d enable and restores it after its
 *      draws; the bar itself is unchanged. Proof target: STATELOG
 *      unit0 tex2d=1 on the floor batch again (Builds 13/14 shape).
 *  (2) PERF CANDIDATE 1+3 (night-shift perf impl, host-verified
 *      bit-exact): indexed unique-vertex submission (23,925 indexes
 *      reference only ~6.5k unique verts) + fetchVertexFast
 *      force-inline/single-unit + fetch directly into the VBuf.
 *      Default ON; the harness A/B-alternates indexedOpt per
 *      summary window (NOTE lines) and FRAMET gains lfetchUniq.
 *  (3) F3's attribute/TEV audit landed and EXONERATED the layer
 *      (loaders, BufInfo 0x3210, shader, TEV pairing all proven
 *      correct; walls are the passing control) — no F3 fix to
 *      carry. FLOORLOG/TEXLIVE + bind-time re-assert stay in as
 *      the ongoing witnesses; the ladder is unchanged.
 *
 * Build 15 changes:
 *  (1) FLOOR HUNT (the headline): by Build 14's log, everything
 *      upstream of the GPU is proven for tex 2097
 *      (textures/rift/floor1b, the floor that still renders as
 *      static while the walls are perfect): staged bytes bit-exact
 *      (TEXSUM), allocation clean/contiguous, fetched texcoords in
 *      the submitted vertex buffer exact (STATELOG ranges are
 *      computed from the submitted vertices), and FLOORDIAG's
 *      forced non-mipmap min filter changed nothing (LOD path
 *      exonerated). The two things never read back were the C3D_Tex
 *      struct fields at draw time (citro3d builds the texture-unit
 *      register block from exactly those fields) and the texture
 *      memory contents at draw time. Build 15 reads both back:
 *      FLOORLOG dumps the struct for tex 2097 + the known-good
 *      control 2098 (pre = as found at submit, post = as emitted),
 *      TEXLIVE checksums every level in place against the layer's
 *      upload record. And the fix candidate ships in the same
 *      build: emitState now RE-ASSERTS every bound texture's
 *      GPU-visible C3D_Tex fields from the layer's own records
 *      immediately before C3D_TexBind, so the emitted register
 *      block is authoritative even if the struct was disturbed
 *      after upload. FLOORDIAG is removed (experiment concluded).
 *  (2) LOAD PROGRESS (Nate, Dec 4: no black screens during long
 *      loads): LoadScreen() draws a stage bar through the GL layer
 *      at RunBuild's real stage boundaries; the LoadWorld stage is
 *      the long pole (48% -> 88% across it). Stage labels are in
 *      the log as LOADSTAGE lines and on the bottom console.
 *
 * Build 14 changes (m3-flush2-lane-b.md, m3-noise2-lane-a.md):
 * Build 14 changes (m3-flush2-lane-b.md, m3-noise2-lane-a.md):
 * Build 13 was a PARTIAL fix: the byte-order fix cleaned the walls
 * (no red wash in Nate's photo) but the lower floor still renders
 * as multicolour static, and FRAMET showed the Ghoul2 section still
 * at ~126 ms/f with g2flush ~109 ms despite submits collapsing to
 * 23/f as designed. Two lanes:
 *  (1) FETCH FAST PATH (Lane B, convicted by bracket arithmetic +
 *      Build 13 ELF disassembly): ~90 ms of g2flush was the
 *      per-index fetchVertex loop in gl_draw.c — 9 non-inlined
 *      fetchComp calls per vertex, a vdiv per colour component,
 *      sitting OUTSIDE both layer accumulators (lemitT/ldrawT).
 *      gl_draw.c now detects the tess client-array layout per call
 *      and copies components directly (colour via a 256-entry
 *      i/255 table); output host-verified bit-identical, host
 *      timing 152->29 ns/index. New FRAMET counters lfetchT /
 *      lfetchFast% and a SHADE section print the true split.
 *  (2) FLOOR DIAGNOSTIC (Lane A): the noisy floor is tex 2097 =
 *      textures/rift/floor1b, and its content/layout/mip chain are
 *      host-proven bit-exact — the fault is at GPU sampling time.
 *      FLOORDIAG forces tex 2097 to a non-mipmap min filter for
 *      this run: floor clean/changed => LOD-past-chain sampling;
 *      floor identical => tc-fetch/TEV. TEXSUM coverage widened
 *      (gate 20->64, caller checksums for every level) so this
 *      log checksums 2097 on device (host-expected conv L0
 *      74e640da, staged0 68edf9ce — see m3-noise2-lane-a.md).
 *      the reversed order (gl_texture.c).
 *  (2) STALE TEXTURE BINDS (Lane B side finding, source-proven):
 *      bound-texture names live outside JkaState, so the submit
 *      state-diff could not see texture-only changes and emitState
 *      (the only C3D_TexBind caller) was skipped — draws sampled the
 *      previous texture. The change test now includes both units'
 *      bound names (gl_core.c).
 *  (3) SUBMIT STORM (Lane B, source+data-proven): without
 *      GL_EXT_compiled_vertex_array the renderer resolves to the
 *      strip path, whose continuation rate on the real .glm triangle
 *      lists is ZERO — one 3-vert layer submit per triangle
 *      (~7-8k/frame on Ghoul2, ~10-16 us each = the missing ~110 ms).
 *      The extension is now advertised (layer + harness gate), so
 *      R_DrawElements issues one DrawElements per stage.
 * INSTRUMENTED: TEXSUM texture-content checksums (first 20 textures
 * >=128x128: converted / staged / caller-level-1 FNV-1a), FRAMET
 * Ghoul2 sub-sections (g2surf/g2flush/wflush + layer submit census
 * lsub/lemit/lvert/lemitT/ldrawT), and the Build 12 ladder is
 * retained unchanged for phase attribution (P-A..P-D, 8 s each).
 * Log path corrected: Build 12 still wrote build11.log.
 *
 * Build 12 changes (m3-redsmear-audit.md, m3-framecost-audit.md):
 * Build 11 rendered the world WRONG (Nate: "red smeared texture on
 * a static like screen") and SLOW (~151 ms/f in the NPC view). Two
 * parallel lanes audited it. PROVEN + FIXED: the GL layer uploaded
 * caller mip levels past the chain C3D_TexInitMipmap allocated
 * (122 uploads, writes past texture allocations in linear heap —
 * heap corruption at load, prime suspect for the smear); the layer
 * now drops beyond-chain levels. INSTRUMENTED: a 4-phase 8 s ladder
 * (lightmap-only / diffuse-only / stock / texcoord-sets-swapped)
 * discriminates the remaining smear suspects on hardware, and
 * FRAMET section timing (front/world/ghoul2/other/present/harness)
 * prices the frame. Everything else is Build 11 unchanged:
 *
 *
 * Build 10's M3 harness (OpenJK rd-vanilla on our clean-room GL
 * layer, retail academy5 loaded by the engine's own BSP loader, real
 * Ghoul2 character models standing in the world, created through the
 * engine's own G2 API — source/g2chars.cpp):
 *
 *   Kyle  — at his real academy5 NPC_Kyle spawn (-1372 -1112 672, yaw 90)
 *   Luke  — at his real academy5 NPC_Luke spawn (-1392 -1104 673, yaw 270)
 *   Reborn — staged beside Kyle (academy5 has no Reborn spawn; he
 *            appears only in the intro dialogue — census, phase2/
 *            m3-model-census.md)
 *
 * All three play the retail BOTH_STAND1 idle from _humanoid's
 * animation.cfg. The camera runs Build 8's spawn pan for 20 s
 * (regression continuity), then cuts to the NPC group for the rest of
 * the run. rd-vanilla M3 PATCH 04 (tr_ghoul2.cpp) brackets skeleton
 * evaluation and vertex skinning per character (G2COST lines in the
 * log) and adds the optimised CPU skinning path (EvalRender hoist);
 * the 10 s summaries alternate r_g2SkinOpt 1/0 so one log A/Bs
 * optimised vs stock skinning on identical content.
 *
 * Build 11 changes (crash-analysis-build10.md): Builds 8 AND 10 died
 * at the identical instruction — the prologue push of
 * RB_ExecuteRenderCommands, called from R_LoadLightmaps
 * (tr_bsp.cpp:200) during LoadWorld — a main-thread STACK OVERFLOW:
 * R_LoadLightmaps alone carries a 65,636-byte frame (its
 * image[LIGHTMAP_SIZE*LIGHTMAP_SIZE*4] local), and the load/render
 * path nests worse (ParseMesh 81,920 B; R_SubdividePatchToGrid
 * ~339 KB). The RSF's StackSize 0x40000 does not govern the stack
 * these runs actually got. Fix: the whole engine run (RunBuild)
 * executes on a dedicated worker thread with a 1 MiB stack
 * (threadCreate allocates it from the heap — honoured identically
 * for CIA and .3dsx); the main thread only pumps aptMainLoop and
 * forwards an exit request. STACK log lines record the worker's SP
 * at entry and around LoadWorld so the next log states the stack
 * facts empirically. Also fixed: FindSpawn now scans the whole
 * enclosing entity block — academy5's info_player_start lists
 * "classname" LAST, so the old classname→'}' scan could never see
 * its "origin" key (hence Build 10's "SPAWN none found").
 *
 * House style: build number on log line 1, flush-per-line SD log,
 * HOME suspend survival, START to exit, clean-exit line.
 *
 * Log: sdmc:/jka/build16.log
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
#include "g2chars.h"
#include "jka_framet.h" /* Build 12 FRAMET section timing (Lane B) */
#include "qcommon/q_math.h" /* AnglesToAxis */

#include "jka_gl.h"
#include "jka_gl_platform.h"

#include "qcommon/qfiles.h" /* dheader_t / LUMP_* for the harness's own spawn+vis parse */

extern "C" refexport_t *QDECL GetRefAPI(int apiVersion, refimport_t *refimp);

#define BUILD_NUMBER 16
#define BUILD_TAG "JKP2-M3FLOOR-178"
#define LOG_PATH "sdmc:/jka/build16.log"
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

/* Build 11 worker-thread plumbing: the engine runs on a dedicated
 * 1 MiB-stack thread (see the header comment); the main thread pumps
 * aptMainLoop and sets g_exitRequested when the system asks the app
 * to quit (HOME-menu close). The worker polls it once per frame. */
static volatile bool g_exitRequested = false;
static volatile bool g_workerDone = false;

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
  /* find a spawn entity block, then its origin/angle keys. The block
   * is the WHOLE enclosing { ... }: key order in retail entity text
   * is arbitrary — academy5's info_player_start lists "classname"
   * LAST (after target/angle/origin), so scanning classname→'}'
   * (Build 10) structurally cannot see the "origin" key. Scan back
   * to the '{' that opens the block and forward to its '}'. */
  const char *classes[] = {"info_player_deathmatch", "info_player_start", "info_player_coop", NULL};
  for (int c = 0; classes[c]; c++) {
    size_t pos = ents.find(classes[c]);
    if (pos == std::string::npos) continue;
    size_t blockStart = ents.rfind('{', pos);
    size_t blockEnd = ents.find('}', pos);
    if (blockStart == std::string::npos || blockEnd == std::string::npos) continue;
    std::string block = ents.substr(blockStart, blockEnd - blockStart);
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

/* Build 15 load progress (Nate, Dec 4: no black screens during long
 * loads): a stage bar drawn through the GL layer itself at RunBuild's
 * real stage boundaries. The percentage is the weighted stage
 * position — LoadWorld is ~85% of the load wall time, hence the
 * 48 -> 88 step across it — not an animation: the bar moves when a
 * stage completes. Stage labels land in the log as LOADSTAGE lines
 * and on the bottom-screen console. Runs on the worker thread, which
 * owns the citro3d context.
 *
 * Build 16 fix (night-shift F2, night-shift-floor-tex2d.md): the
 * Build 15 version of this function disabled GL_TEXTURE_2D on both
 * units and restored neither. That claim above used to read "the
 * renderer's first frame re-emits all state, so the disables cannot
 * leak" — WRONG for tex2d: BeginFrame's emitState re-emits the
 * CURRENT jkaState, it restores nothing, and the renderer never
 * re-enables unit0 (GL_SetDefaultState is one-shot at init;
 * DrawMultitextured manages unit1 only). Result: every Build 15
 * STATELOG showed unit0 tex2d=0, TEV stage0 went passthrough, and
 * the floor's diffuse (tex 2097) was bound but never sampled —
 * Build 15's visual floor test was void. Fix: save each unit's
 * tex2d enable before disabling and restore it after the draws;
 * the active unit is left at 0, exactly as the old code left it. */
static void LoadScreen(int pct, const char *stage) {
  HLog("LOADSTAGE %d%% %s", pct, stage);
  jkaGL_PlatformBeginFrame();
  jkaGLViewport(0, 0, 400, 240);
  jkaGLDisable(GL_DEPTH_TEST);
  jkaGLDisable(GL_BLEND);
  jkaGLDisable(GL_ALPHA_TEST);
  jkaGLDisable(GL_STENCIL_TEST);
  jkaGLDisable(GL_FOG);
  jkaGLDisable(GL_CULL_FACE);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  const GLboolean saveTex2d0 = jkaGLIsEnabled(GL_TEXTURE_2D);
  jkaGLDisable(GL_TEXTURE_2D);
  jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
  const GLboolean saveTex2d1 = jkaGLIsEnabled(GL_TEXTURE_2D);
  jkaGLDisable(GL_TEXTURE_2D);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGLMatrixMode(GL_PROJECTION);
  jkaGLLoadIdentity();
  jkaGLOrtho(0.0, 400.0, 240.0, 0.0, -1.0, 1.0);
  jkaGLMatrixMode(GL_MODELVIEW);
  jkaGLLoadIdentity();
  /* background */
  jkaGLBegin(GL_QUADS);
  jkaGLColor4f(0.05f, 0.06f, 0.09f, 1.0f);
  jkaGLVertex2f(0.0f, 0.0f); jkaGLVertex2f(400.0f, 0.0f);
  jkaGLVertex2f(400.0f, 240.0f); jkaGLVertex2f(0.0f, 240.0f);
  jkaGLEnd();
  /* bar track */
  jkaGLBegin(GL_QUADS);
  jkaGLColor4f(0.22f, 0.24f, 0.30f, 1.0f);
  jkaGLVertex2f(40.0f, 148.0f); jkaGLVertex2f(360.0f, 148.0f);
  jkaGLVertex2f(360.0f, 164.0f); jkaGLVertex2f(40.0f, 164.0f);
  jkaGLEnd();
  /* bar fill */
  if (pct > 0) {
    float x1 = 40.0f + 320.0f * (pct / 100.0f);
    jkaGLBegin(GL_QUADS);
    jkaGLColor4f(0.95f, 0.75f, 0.20f, 1.0f);
    jkaGLVertex2f(40.0f, 148.0f); jkaGLVertex2f(x1, 148.0f);
    jkaGLVertex2f(x1, 164.0f); jkaGLVertex2f(40.0f, 164.0f);
    jkaGLEnd();
  }
  /* Restore the borrowed per-unit tex2d enables (Build 16, F2 fix);
   * active unit ends at 0, as the pre-fix code left it. */
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  if (saveTex2d0) jkaGLEnable(GL_TEXTURE_2D); else jkaGLDisable(GL_TEXTURE_2D);
  jkaGLActiveTextureARB(GL_TEXTURE1_ARB);
  if (saveTex2d1) jkaGLEnable(GL_TEXTURE_2D); else jkaGLDisable(GL_TEXTURE_2D);
  jkaGLActiveTextureARB(GL_TEXTURE0_ARB);
  jkaGL_PlatformPresent(0);
}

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
  LoadScreen(16, "archives open, graphics initialised");

  /* --- refimport + renderer entry --- */
  M2_FillRefImport(&g_ri);
  M2_PreseedCvar("r_picmip", "1");   /* halve texture dimensions at load: 256-unit layer, VRAM budget */
  M2_PreseedCvar("r_speeds", "1");   /* renderer's own per-frame counters into the log for the first seconds */
  M2_PreseedCvar("r_g2SkinOpt", "1"); /* M3 PATCH 04: optimised Ghoul2 skinning on; summaries A/B it */
  re = GetRefAPI(REF_API_VERSION, &g_ri);
  if (!re) {
    HLog("FATAL: GetRefAPI returned NULL (REF_API_VERSION=%d)", REF_API_VERSION);
    return;
  }
  HLog("RE GetRefAPI ok (api %d)", REF_API_VERSION);
  LoadScreen(24, "renderer initialised");

  glconfig_t glConfig;
  memset(&glConfig, 0, sizeof(glConfig));
  re->BeginRegistration(&glConfig);
  HLog("RE BeginRegistration: %dx%d color=%d depth=%d stencil=%d maxTexSize=%d maxActiveTex=%d texEnvAdd=%d",
       glConfig.vidWidth, glConfig.vidHeight, glConfig.colorBits, glConfig.depthBits, glConfig.stencilBits,
       glConfig.maxTextureSize, glConfig.maxActiveTextures, (int)glConfig.textureEnvAddAvailable);
  LoadScreen(32, "media registration open");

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
  LoadScreen(40, "spawn + visibility data read");

  /* --- load the world with the engine's own loader --- */
  {
    volatile char spMark;
    HLog("STACK sp before LoadWorld ~0x%08x (worker thread, 1 MiB stack)",
         (unsigned)(uintptr_t)&spMark);
  }
  HLog("LOAD RegisterMedia_LevelLoadBegin(%s)", M2_MAP_NAME);
  re->RegisterMedia_LevelLoadBegin(M2_MAP_NAME, eForceReload_NOTHING, qfalse);
  LoadScreen(48, "loading world academy5 — the long stage");
  u64 loadT0 = osGetTime();
  re->LoadWorld(M2_MAP_BSP);
  HLog("LOAD LoadWorld(%s) done in %llu ms, ri mem live = %lld bytes", M2_MAP_BSP,
       (unsigned long long)(osGetTime() - loadT0), M2_MemLiveTotal());
  LoadScreen(88, "world loaded");
  re->RegisterMedia_LevelLoadEnd();
  re->EndRegistration();
  HLog("LOAD registration complete — rendering");
  LoadScreen(94, "registration complete");

  /* --- M3: Ghoul2 characters (census: phase2/m3-model-census.md) ---
   * Kyle and Luke stand at their real academy5 NPC entity origins
   * (entity lump of the retail BSP). The Reborn has no academy5 spawn
   * (intro dialogue only), so he is staged beside Kyle, toward the
   * phase-B camera. NPC entity origins are at the feet. */
  static const G2CharDef kChars[] = {
      {"kyle", "models/players/kyle/model.glm", "models/players/kyle/model_default.skin",
       {-1372.0f, -1112.0f, 672.0f}, 90.0f},
      {"luke", "models/players/luke/model.glm", "models/players/luke/model_default.skin",
       {-1392.0f, -1104.0f, 673.0f}, 270.0f},
      {"reborn", "models/players/reborn/model.glm", "models/players/reborn/model_default.skin",
       {-1314.0f, -1086.0f, 672.0f}, 90.0f},
  };
  int nChars = G2Chars_Create(re, kChars, 3, 0);
  HLog("G2CHAR created %d of 3 characters", nChars);
  LoadScreen(100, "characters placed — starting");

  /* --- scripted camera ---
   * Phase A (t < 20 s): Build 8's spawn-point slow pan, unchanged
   * (regression continuity). Phase B (t >= 20 s): the NPC group —
   * camera offset +(0,175,58) from the pair's midpoint, looking back
   * at them (yaw 270 = facing -Y toward Kyle's front; positive pitch
   * looks down in Q3 axes), with a slow sway so all three models
   * cross the frame. */
  vec3_t vieworg;
  VectorCopy(spawn, vieworg);
  vieworg[2] += haveSpawn ? 40.0f : 64.0f;
  const vec3_t kNpcCam = {-1382.0f, -933.0f, 730.0f}; /* midpoint of the pair + (0,175,58) */
  bool phaseB = false;

  const float aspect = 400.0f / 240.0f;
  const float fovX = 90.0f;
  const float fovY = 2.0f * atanf(tanf(fovX * (float)M_PI / 360.0f) / aspect) * 360.0f / (float)M_PI;

  u64 runT0 = osGetTime();
  u64 lastSummary = runT0;
  unsigned frame = 0;
  unsigned windowStartFrame = 0;
  int ladderPhase = -1; /* Build 12 red-smear ladder (m3-redsmear-audit.md) */
  int skinOptMode = 1; /* r_g2SkinOpt value active during the current summary window */
  int indexedOptMode = 1; /* GL-layer indexed unique-vertex path (night-shift perf candidate 1) active during the current summary window; summaries A/B it like r_g2SkinOpt */
  jkaGLDebugSetIndexedOpt(1); /* default ON: host-verified bit-exact (night-shift-perf-impl.md) */
  bool speedsOn = true;

  jkaFtReset(); /* Build 12 FRAMET (Lane B): accumulators start clean */

  while (!g_exitRequested) { /* main thread pumps aptMainLoop (see main) */
    const unsigned long long ftHarnessT0 = svcGetSystemTick(); /* FRAMET harness segment 1 */
    hidScanInput();
    if (hidKeysDown() & KEY_START) break;

    u64 now = osGetTime();
    float tSec = (now - runT0) / 1000.0f;

    /* --- Build 12 red-smear phase ladder (m3-redsmear-audit.md) ---
     * Four 8 s phases, cycling, driven ONLY by the renderer's own
     * stock cvars + the GL layer's debug TC-swap; no rendering code
     * is modified. Each phase change logs its full intended state and
     * arms the layer's one-shot STATELOG at the next draw.
     *   P-A lightmap only   (r_lightmap=1: non-lightmap stages are
     *                        skipped, lightmap stage TexEnv=REPLACE)
     *   P-B diffuse only    (r_fullbright=1: lightmap bundle binds
     *                        *whiteimage, so diffuse x white)
     *   P-C stock multitexture (both cvars 0)
     *   P-D stock + texcoord sets swapped in the GL layer          */
    {
      static const char *kLadderName[4] = {
          "P-A lightmap-only", "P-B diffuse-only-no-lightmap",
          "P-C stock-multitexture", "P-D tc-sets-swapped"};
      int ph = ((int)(tSec / 8.0f)) % 4;
      if (ph != ladderPhase) {
        ladderPhase = ph;
        M2_SetCvar("r_lightmap", ph == 0 ? "1" : "0");
        M2_SetCvar("r_fullbright", ph == 1 ? "1" : "0");
        jkaGLDebugSetTcSwap(ph == 3 ? 1 : 0);
        jkaGLDebugArmStateLog();
        jkaGLDebugArmFloorLog(); /* Build 15: FLOORLOG/TEXLIVE readback for tex 2097/2098 this phase */
        HLog("LADDER %s begin t=%.1fs frame=%u state: r_lightmap=%d r_fullbright=%d tcSwap=%d (STATELOG armed for next draw; bound images/texenv in the STATELOG lines)",
             kLadderName[ph], tSec, frame, ph == 0 ? 1 : 0, ph == 1 ? 1 : 0, ph == 3 ? 1 : 0);
      }
    }

    if (speedsOn && frame > 240) {
      /* ~4 s of the renderer's own r_speeds counters is plenty, and
       * per-frame logging would distort the timings after that. */
      M2_SetCvar("r_speeds", "0");
      speedsOn = false;
      HLog("NOTE r_speeds off after frame %u (timings from here are clean)", frame);
    }

    vec3_t angles;
    vec3_t frameOrg;
    if (tSec < 20.0f) {
      angles[PITCH] = 6.0f * sinf(tSec * 0.23f);
      angles[YAW] = spawnYaw + tSec * 6.0f; /* one full pan per minute */
      VectorCopy(vieworg, frameOrg);
    } else {
      if (!phaseB) {
        phaseB = true;
        HLog("CAMERA phase B: NPC group (Kyle/Luke at their academy5 spawns, Reborn staged)");
      }
      float tB = tSec - 20.0f;
      angles[PITCH] = 16.0f + 3.0f * sinf(tB * 0.07f + 1.3f);
      angles[YAW] = 270.0f + 13.0f * sinf(tB * 0.10f);
      VectorCopy(kNpcCam, frameOrg);
    }
    angles[ROLL] = 0;

    refdef_t refdef;
    memset(&refdef, 0, sizeof(refdef));
    refdef.x = 0;
    refdef.y = 0;
    refdef.width = 400;
    refdef.height = 240;
    refdef.fov_x = fovX;
    refdef.fov_y = fovY;
    VectorCopy(frameOrg, refdef.vieworg);
    AnglesToAxis(angles, refdef.viewaxis);
    refdef.time = (int)(now - runT0);
    refdef.rdflags = 0;
    M2_SetFrameTime(refdef.time);

    JKA_FT_ADD(JKA_FT_HARNESS, ftHarnessT0); /* FRAMET: harness segment 1 ends */
    {
      /* FRAMET: C3D_FrameBegin(SYNCDRAW) inside PlatformBeginFrame is
       * where a saturated GPU/command buffer blocks — charge it to
       * PRESENT, not to harness overhead. */
      const unsigned long long ftBeginT0 = svcGetSystemTick();
      jkaGL_PlatformBeginFrame();
      JKA_FT_ADD(JKA_FT_PRESENT, ftBeginT0);
    }
    M2_MarkFrameBegun();
    re->BeginFrame(STEREO_CENTER);
    re->ClearScene();
    G2Chars_CrowdLOD_Stub(); /* Phase-1 A2/A4 hook: named no-op in M3 (see g2chars.h) */
    G2Chars_AddToScene(re);
    re->RenderScene(&refdef);
    int frontMs = 0, backMs = 0;
    re->EndFrame(&frontMs, &backMs);
    M2_PresentIfNeeded();
    frame++;
    const unsigned long long ftHarness2T0 = svcGetSystemTick(); /* FRAMET harness segment 2 */

    if (now - lastSummary >= 10000) {
      JKA_FT_ADD(JKA_FT_HARNESS, ftHarness2T0);
      HLog("FRAME %u t=%.1fs avg=%.2f ms/frame over the run so far, ri mem live = %lld bytes",
           frame, tSec, frame ? (double)(now - runT0) / frame : 0.0, M2_MemLiveTotal());
      {
        /* FRAMET (Build 12, Lane B): per-section ms/frame over this
         * summary window. wall is the window's own wall average;
         * resid = wall - sections (RE command plumbing, ClearScene,
         * AddRefEntityToScene, this logging). See jka_framet.h. */
        const int wf = (int)(frame - windowStartFrame);
        if (wf > 0) {
          const double wallMs = (double)(now - lastSummary) / wf;
          double sec[JKA_FT_N];
          double sum = 0;
          for (int s = 0; s < JKA_FT_N; s++) {
            sec[s] = (double)jkaFtTicks[s] / 268123.480 / wf;
            /* Build 13: G2SURF/G2FLUSH/WFLUSH are sub-sections of
             * the GHOUL2/WORLD intervals — excluded from the resid
             * sum so resid keeps its Build 12 meaning. */
            if (s < JKA_FT_G2SURF) sum += sec[s];
          }
          /* Build 13 (Lane B): Ghoul2 flush sub-sections + the GL
           * layer's submit census for the same window. g2surf =
           * RB_SurfaceGhoul total, g2flush/wflush = RB_EndSurface
           * totals by batch class; lsub/lemit/lvert = layer submits,
           * emitState calls and submitted verts per frame by class
           * (w/g); lemitT/ldrawT = layer ms/frame inside emitState
           * vs drawChunks. Build 14 (Lane B, m3-flush2-lane-b.md):
           * lfetchT/lfetchFast = gl_draw.c fetch/convert ms/frame
           * and fast-path coverage; shade = shade-calc ms/frame.
           * Snapshot BEFORE jkaFtReset() (it resets
           * the layer counters too). */
          JkaGlSubmitStats ls;
          jkaGLDebugGetSubmitStats(&ls);
          HLog("FRAMET win=%df wall=%.2f front=%.2f world=%.2f ghoul2=%.2f other=%.2f present=%.2f harness=%.2f resid=%.2f surfs(w/g/o)=%.1f/%.1f/%.1f g2surf=%.2f g2flush=%.2f wflush=%.2f lsub(w/g)=%.1f/%.1f lemit(w/g)=%.1f/%.1f lvert(w/g)=%.0f/%.0f lemitT=%.2f ldrawT=%.2f lfetchT=%.2f lfetchFast=%.0f%% lfetchUniq=%.0f shade=%.2f",
               wf, wallMs, sec[JKA_FT_FRONT], sec[JKA_FT_WORLD], sec[JKA_FT_GHOUL2],
               sec[JKA_FT_OTHER], sec[JKA_FT_PRESENT], sec[JKA_FT_HARNESS], wallMs - sum,
               (double)jkaFtSurfs[JKA_FT_WORLD] / wf, (double)jkaFtSurfs[JKA_FT_GHOUL2] / wf,
               (double)jkaFtSurfs[JKA_FT_OTHER] / wf,
               sec[JKA_FT_G2SURF], sec[JKA_FT_G2FLUSH], sec[JKA_FT_WFLUSH],
               (double)ls.submits[0] / wf, (double)ls.submits[1] / wf,
               (double)ls.emits[0] / wf, (double)ls.emits[1] / wf,
               (double)ls.verts[0] / wf, (double)ls.verts[1] / wf,
               (double)ls.emitTicks / 268123.480 / wf, (double)ls.drawTicks / 268123.480 / wf,
               /* Build 14 (Lane B): lfetchT = gl_draw.c fetch/convert
                * ms/frame (all classes); lfetchFast = % of fetched
                * verts taken by the direct-copy fast path; shade =
                * tr_shade.cpp shade-calc ms/frame (Deform +
                * ComputeColors + ComputeTexCoords, both classes). */
               (double)ls.fetchTicks / 268123.480 / wf,
               ls.fetchVerts ? (double)ls.fetchFastVerts * 100.0 / (double)ls.fetchVerts : 0.0,
               /* Night-shift perf (candidate 1 proof counter):
                * unique vertices fetched per frame — must read
                * ~6.9k in character windows while lvert(g) stays
                * 23,925 in indexedOpt=1 windows. */
               (double)ls.fetchUniqueVerts / wf,
               sec[JKA_FT_SHADE]);
        }
        jkaFtReset();
      }
      G2Chars_LogSummary((int)(frame - windowStartFrame), skinOptMode);
      /* A/B the skinning path: alternate r_g2SkinOpt every window so a
       * single log prices stock vs optimised on identical content. */
      skinOptMode = skinOptMode ? 0 : 1;
      M2_SetCvar("r_g2SkinOpt", skinOptMode ? "1" : "0");
      HLog("NOTE r_g2SkinOpt -> %d for the next window (M3 PATCH 04 A/B)", skinOptMode);
      /* A/B the indexed unique-vertex path the same way: alternate
       * the GL-layer switch every window so one log prices indexed
       * vs Build 14 expanded fetch on identical content. */
      indexedOptMode = indexedOptMode ? 0 : 1;
      jkaGLDebugSetIndexedOpt(indexedOptMode);
      HLog("NOTE indexedOpt -> %d for the next window (night-shift perf candidate 1 A/B)", indexedOptMode);
      windowStartFrame = frame;
      lastSummary = now;
    } else {
      JKA_FT_ADD(JKA_FT_HARNESS, ftHarness2T0);
    }
  }

  u64 runMs = osGetTime() - runT0;
  HLog("SUMMARY frames=%u elapsed=%llu ms avg=%.2f ms/frame ri mem live = %lld bytes",
       frame, (unsigned long long)runMs, frame ? (double)runMs / frame : 0.0, M2_MemLiveTotal());

  re->Shutdown(qtrue, qfalse);
  HLog("RE Shutdown done");
  jkaGL_PlatformShutdown();
}

/* The whole engine run, on the worker thread (Build 11). The
 * setjmp recovery stays in this function so a renderer longjmp
 * lands in the thread that armed it. */
static void WorkerMain(void *arg) {
  (void)arg;
  {
    volatile char spMark;
    HLog("STACK worker entry sp ~0x%08x, stack size = 1 MiB (threadCreate)",
         (unsigned)(uintptr_t)&spMark);
  }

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

  g_workerDone = true;
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;

  gfxInitDefault();
  consoleInit(GFX_BOTTOM, NULL);
  printf("JEDI KNIGHT 3DS - BUILD %d\n%s M3 Ghoul2 characters in the world\n", BUILD_NUMBER, BUILD_TAG);

  mkdir(PORT_DIR, 0777);
  HLogOpen(LOG_PATH);
  HLog("JKA3DS BUILD %d tag=%s rsf-SystemModeExt=178MB", BUILD_NUMBER, BUILD_TAG);

  /* Build 11: engine on a 1 MiB-stack worker thread (the main-thread
   * stack overflowed in the world load path — crash-analysis-
   * build10.md). Main thread only pumps APT and forwards quit. */
  s32 mainPrio = 0x30;
  svcGetThreadPriority(&mainPrio, CUR_THREAD_HANDLE);
  Thread worker = threadCreate(WorkerMain, NULL, 1024 * 1024, mainPrio, -2, false);
  if (!worker) {
    HLog("FATAL: threadCreate(1 MiB stack) failed — running on the main thread as a last resort (load path may overflow again)");
    WorkerMain(NULL);
  } else {
    while (!g_workerDone) {
      if (!aptMainLoop()) g_exitRequested = true;
      svcSleepThread(10000000ULL); /* 10 ms */
    }
    threadJoin(worker, U64_MAX);
    threadFree(worker);
  }

  HLog("JKA3DS BUILD %d tag=%s EXIT clean", BUILD_NUMBER, BUILD_TAG);
  gfxExit();
  return 0;
}
