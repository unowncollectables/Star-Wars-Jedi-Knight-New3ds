/*
 * g2chars — M3 harness module: real Ghoul2 character models standing in
 * the world, created through the engine's own G2 API (the same calls
 * the game makes in g_client.cpp / cg_ents.cpp), posed with the retail
 * BOTH_STAND1 idle from models/players/_humanoid/animation.cfg, and
 * added to the scene every frame as RT_MODEL ref entities.
 *
 * Per-character skeleton/skin costs come from the renderer's M3
 * PATCH 04 timing exports (rd-vanilla/tr_ghoul2.cpp); G2Chars_LogSummary
 * formats them for the build log.
 */
#pragma once

#include "ri.h" /* refexport_t, refEntity_t, qhandle_t, vec3_t */

struct G2CharDef {
  const char *label;    /* short name for the log ("kyle") */
  const char *glmPath;  /* models/players/<who>/model.glm */
  const char *skinPath; /* models/players/<who>/model_default.skin */
  float origin[3];      /* feet position (NPC entity origins are at the feet) */
  float yaw;            /* facing, degrees */
};

/* Create all characters. Call after EndRegistration (media registered),
 * before the frame loop. nowMs is the refdef.time base (0 at loop start).
 * Returns how many characters were created successfully. */
int G2Chars_Create(refexport_t *re, const G2CharDef *defs, int count, int nowMs);

/* Add every created character to the scene. Call each frame after
 * re->ClearScene() and before re->RenderScene(). */
void G2Chars_AddToScene(refexport_t *re);

/* Log one line per character with the window's mean skeleton and skin
 * costs (ms/frame), skinned verts/frame, and the renderer's own model
 * filename for the slot (proof the numbers belong to that character).
 * skinOptMode is the r_g2SkinOpt value that was active during the
 * window. Resets the renderer counters for the next window. */
void G2Chars_LogSummary(int windowFrames, int skinOptMode);

/* Phase-1 skinning architecture, pieces NOT in M3 (stubbed-by-design):
 * A2 crowd ranking (per-NPC LOD bias by distance rank across the crowd)
 * and A4 half-rate skeleton evaluation for far NPCs. Retail
 * G2_ComputeLOD already performs projected-radius distance LOD inside
 * the renderer; this hook is where the crowd layer will live. It is
 * deliberately a no-op in Build 10 — named here so the shortfall is
 * explicit in code, not silent. */
void G2Chars_CrowdLOD_Stub(void);
