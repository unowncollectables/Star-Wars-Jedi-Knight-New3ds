/*
 * g2chars.cpp — see g2chars.h. M3: Ghoul2 characters in the world.
 *
 * Instance creation mirrors the game's own idiom:
 *   G2API_InitGhoul2Model(vec, glm, 0, NULL_HANDLE, NULL_HANDLE, 0, 0)
 *   re->RegisterModel(glm) / re->RegisterSkin(skin)
 *   G2API_SetGhoul2ModelIndexes(vec, modelList, skinList)
 *   rootBone = G2API_GetBoneIndex(&vec[0], "model_root", qtrue)
 *   G2API_SetBoneAnimIndex(&vec[0], rootBone, first, last,
 *                          BONE_ANIM_OVERRIDE_LOOP, fps/20, time, first, 0)
 * (compare code/game/g_client.cpp and code/cgame/cg_ents.cpp).
 *
 * The idle's frame range is DATA, read from the retail
 * models/players/_humanoid/animation.cfg through pk3fs — the same file
 * the game's G_ParseAnimationFile consumes. Retail line (verified):
 *   BOTH_STAND1  14651  2  0  20     (firstFrame numFrames loopFrames fps)
 * Ghoul2 advances frames at (time/50)*animSpeed, so animSpeed = fps/20
 * reproduces the authored rate against the renderer's ms clock.
 *
 * ri.GetG2VertSpaceServer() returns NULL in this harness; it is used
 * only by the collision/gore paths, never by the render path, and this
 * module calls no collision APIs.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "g2chars.h"
#include "harness_log.h"
#include "pk3fs.h"

#include "ghoul2/G2.h"
#ifndef BONE_ANIM_OVERRIDE_LOOP
#define BONE_ANIM_OVERRIDE_LOOP 0x0010 /* code/game/ghoul2_shared.h */
#endif

/* M3 PATCH 04 timing exports (rd-vanilla/tr_ghoul2.cpp). Raw system
 * ticks at 268123480 Hz (the 3DS svcGetSystemTick rate). */
extern "C" {
extern volatile unsigned long long jkaG2SkelTicks[8];
extern volatile unsigned long long jkaG2SkinTicks[8];
extern volatile unsigned int jkaG2SkinVerts[8];
extern volatile unsigned int jkaG2SkelCalls[8];
void jkaG2TimReset(void);
const char *jkaG2SlotModel(int slot);
}
#define JKA_TICKS_PER_MS 268123.480

#define MAX_CHARS 8

struct CharInst {
  CGhoul2Info_v info; /* the Ghoul2 instance (single model at index 0) */
  qhandle_t hModel;
  int rootBone;
  G2CharDef def;
  bool ok;
};

static CharInst g_chars[MAX_CHARS];
static int g_nChars = 0;

struct AnimRange {
  int firstFrame;
  int numFrames;
  int fps;
};

/* Parse one animation's range out of the retail animation.cfg. */
static bool FindAnim(const char *animName, AnimRange *out) {
  void *buf = NULL;
  int len = pk3fs::ReadFile("models/players/_humanoid/animation.cfg", &buf);
  if (len <= 0 || !buf) {
    HLog("G2ANIM animation.cfg NOT readable — using compiled-in BOTH_STAND1 fallback");
    return false;
  }
  /* the file is a flat token stream of lines:
   *   NAME firstFrame numFrames loopFrames fps   (// comments possible) */
  char *text = (char *)buf;
  char *save = NULL;
  for (char *line = strtok_r(text, "\r\n", &save); line;
       line = strtok_r(NULL, "\r\n", &save)) {
    char name[64];
    int first = 0, num = 0, loop = 0, fps = 0;
    if (sscanf(line, " %63s %d %d %d %d", name, &first, &num, &loop, &fps) == 5 &&
        strcmp(name, animName) == 0) {
      out->firstFrame = first;
      out->numFrames = num;
      out->fps = fps;
      pk3fs::Free(buf);
      return true;
    }
  }
  pk3fs::Free(buf);
  return false;
}

int G2Chars_Create(refexport_t *re, const G2CharDef *defs, int count, int nowMs) {
  AnimRange idle;
  if (!FindAnim("BOTH_STAND1", &idle)) {
    /* retail-verified fallback (assets1.pk3, see header comment) */
    idle.firstFrame = 14651;
    idle.numFrames = 2;
    idle.fps = 20;
  }
  HLog("G2ANIM BOTH_STAND1 first=%d frames=%d fps=%d (animSpeed=%.3f)",
       idle.firstFrame, idle.numFrames, idle.fps, idle.fps / 20.0f);

  g_nChars = 0;
  for (int i = 0; i < count && i < MAX_CHARS; i++) {
    CharInst &c = g_chars[g_nChars];
    memset(&c.def, 0, sizeof(c.def));
    c.def = defs[i];
    c.ok = false;

    G2API_InitGhoul2Model(c.info, c.def.glmPath, 0, NULL_HANDLE, NULL_HANDLE, 0, 0);
    c.hModel = re->RegisterModel(c.def.glmPath);
    qhandle_t hSkin = re->RegisterSkin(c.def.skinPath);
    qhandle_t modelList[1] = {c.hModel};
    qhandle_t skinList[1] = {hSkin};
    G2API_SetGhoul2ModelIndexes(c.info, modelList, skinList);

    c.rootBone = G2API_GetBoneIndex(&c.info[0], "model_root", qtrue);
    if (c.rootBone < 0) {
      HLog("G2CHAR %s FAILED: no model_root bone in %s", c.def.label, c.def.glmPath);
      g_nChars++; /* slot consumed: re-initialising a used instance would append */
      continue;
    }
    G2API_SetBoneAnimIndex(&c.info[0], c.rootBone, idle.firstFrame,
                           idle.firstFrame + idle.numFrames - 1,
                           BONE_ANIM_OVERRIDE_LOOP, idle.fps / 20.0f, nowMs,
                           (float)idle.firstFrame, 0);
    c.ok = true;
    HLog("G2CHAR %s created: %s skin=%s hModel=%d rootBone=%d at (%.0f %.0f %.0f) yaw %.0f",
         c.def.label, c.def.glmPath, c.def.skinPath, (int)c.hModel, c.rootBone,
         c.def.origin[0], c.def.origin[1], c.def.origin[2], c.def.yaw);
    g_nChars++;
  }
  jkaG2TimReset();
  return g_nChars;
}

void G2Chars_AddToScene(refexport_t *re) {
  for (int i = 0; i < g_nChars; i++) {
    CharInst &c = g_chars[i];
    if (!c.ok) continue;
    refEntity_t ent;
    memset(&ent, 0, sizeof(ent));
    ent.reType = RT_MODEL;
    ent.hModel = c.hModel;
    ent.ghoul2 = &c.info;
    ent.origin[0] = c.def.origin[0];
    ent.origin[1] = c.def.origin[1];
    ent.origin[2] = c.def.origin[2];
    ent.angles[0] = 0.0f;
    ent.angles[1] = c.def.yaw;
    ent.angles[2] = 0.0f;
    ent.modelScale[0] = 1.0f;
    ent.modelScale[1] = 1.0f;
    ent.modelScale[2] = 1.0f;
    ent.renderfx = 0;
    re->AddRefEntityToScene(&ent);
  }
}

void G2Chars_LogSummary(int windowFrames, int skinOptMode) {
  if (windowFrames <= 0) return;
  for (int s = 0; s < 8; s++) {
    const char *model = jkaG2SlotModel(s);
    if (!model || !model[0]) continue;
    double skelMs = (double)jkaG2SkelTicks[s] / JKA_TICKS_PER_MS / windowFrames;
    double skinMs = (double)jkaG2SkinTicks[s] / JKA_TICKS_PER_MS / windowFrames;
    double verts = (double)jkaG2SkinVerts[s] / windowFrames;
    HLog("G2COST slot=%d model=%s skel=%.3f ms/f skin=%.3f ms/f verts=%.0f/f skelcalls=%u skinopt=%d",
         s, model, skelMs, skinMs, verts, (unsigned)jkaG2SkelCalls[s], skinOptMode);
  }
  jkaG2TimReset();
}

void G2Chars_CrowdLOD_Stub(void) {
  /* Stubbed-by-design (see g2chars.h): retail distance LOD is active
   * inside the renderer; the Phase-1 crowd-ranking / half-rate layer
   * is not implemented in M3. This function exists so the hook point
   * is named in code and called from the frame loop. */
}
