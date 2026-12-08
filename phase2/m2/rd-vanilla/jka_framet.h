/*
 * jka_framet.h — JK3DS Build 12 (Lane B): per-section frame timing.
 *
 * Sibling of the M3 PATCH 04 G2COST pattern (tr_ghoul2.cpp): sections
 * are bracketed with svcGetSystemTick and accumulated as raw ticks
 * (268123480 Hz) in the extern block below; the harness converts to
 * ms/frame and prints FRAMET lines next to the FRAME/G2COST summaries
 * (source/main.cpp), then resets via jkaFtReset().
 *
 * Sections (see phase2/m3-framecost-audit.md for the full cost model):
 *   FRONT    RE_RenderScene frontend: vis, drawsurf generation/sort
 *            (tr_scene.cpp). Includes Ghoul2 skeleton evaluation,
 *            which G2COST already showed is ~0.01 ms/frame.
 *   WORLD    backend time attributed to world batches (SF_FACE /
 *            SF_GRID / SF_TRIANGLES / SF_MD3, non-sky) inside
 *            RB_RenderDrawSurfList, including the RB_EndSurface flush
 *            of each batch (inter-surface interval attribution:
 *            the interval between two surface calls is charged to
 *            the surface that opened it, so a batch's EndSurface —
 *            which runs at the NEXT batch's shader change — lands
 *            on the batch that produced the tess data).
 *   GHOUL2   same, for SF_MDX (Ghoul2) batches. This is the whole
 *            Ghoul2 backend cost: RB_SurfaceGhoul tess fill (the
 *            skinning G2COST already prices at ~15 ms/frame for the
 *            three M3 characters) PLUS the shade/GL-submit flush.
 *   OTHER    everything else in RB_RenderDrawSurfList:
 *            RB_BeginDrawingView, sky batches, SF_POLY/SF_FLARE/
 *            SF_ENTITY/SF_DISPLAY_LIST, shadow finish, post-renders.
 *   PRESENT  RB_SwapBuffers' finish + ri.WIN_Present (tr_backend.cpp)
 *            plus the harness's jkaGL_PlatformBeginFrame, whose
 *            C3D_FrameBegin(C3D_FRAME_SYNCDRAW) is where a saturated
 *            GPU/command buffer would actually block.
 *   HARNESS  harness work outside the RE calls (input, camera,
 *            refdef setup, post-present bookkeeping).
 * Whatever a window's wall time leaves after these six is printed
 * as FRAMET resid (RE_BeginFrame/RE_EndFrame command plumbing,
 * RE_ClearScene, RE_AddRefEntityToScene, summary logging).
 */
#pragma once

#ifdef __3DS__
#include <3ds.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	JKA_FT_FRONT = 0,
	JKA_FT_WORLD = 1,
	JKA_FT_GHOUL2 = 2,
	JKA_FT_OTHER = 3,
	JKA_FT_PRESENT = 4,
	JKA_FT_HARNESS = 5,
	/* Build 13 (Lane B, m3-ghoul2-flush-audit.md): Ghoul2 flush
	 * sub-sections. G2SURF = whole RB_SurfaceGhoul call (vs the
	 * G2COST skin bracket inside it). G2FLUSH / WFLUSH = whole
	 * RB_EndSurface call (stage iterator + shade calc + GL submits)
	 * for batches whose last surface was Ghoul2 / world-class,
	 * bracketed at the RB_RenderDrawSurfList call sites. */
	JKA_FT_G2SURF = 6,
	JKA_FT_G2FLUSH = 7,
	JKA_FT_WFLUSH = 8,
	/* Build 14 (Lane B, m3-flush2-lane-b.md): shade-calc sub-section
	 * of the flush — RB_DeformTessGeometry + ComputeColors +
	 * ComputeTexCoords, bracketed in tr_shade.cpp. A sub-section of
	 * the G2FLUSH/WFLUSH intervals (both classes accumulate here;
	 * the FRAMET print excludes it from the resid sum like the
	 * other sub-sections). */
	JKA_FT_SHADE = 9,
	JKA_FT_N = 10
};

extern volatile unsigned long long jkaFtTicks[JKA_FT_N];
/* Backend surface-call counts for WORLD/GHOUL2/OTHER (indices 1..3). */
extern volatile unsigned int jkaFtSurfs[JKA_FT_N];

void jkaFtReset(void);

/* M5B14 Lane G (ingame-perf-plan §3): the G2COST per-slot timers
 * (tr_ghoul2.cpp, M3 PATCH 04) and the SKINCHK in-game re-arm.
 * The client host (client_boot.cpp) reads the G2 arrays per
 * FRAMET window, prints G2COST in the harness's format, and
 * resets via jkaG2TimReset(). Slots: 8, keyed by Ghoul2
 * instance; jkaG2SlotModel names the slot's model ("" = unused).
 * r_lodbias rides the G2COST line (client-supplied) so the
 * ghoul2-crowd-research A/B arms are read in the same log. */
#define JKA_G2_MAX_SLOTS 8
extern volatile unsigned long long jkaG2SkelTicks[JKA_G2_MAX_SLOTS];
extern volatile unsigned long long jkaG2SkinTicks[JKA_G2_MAX_SLOTS];
extern volatile unsigned int jkaG2SkinVerts[JKA_G2_MAX_SLOTS];
extern volatile unsigned int jkaG2SkelCalls[JKA_G2_MAX_SLOTS];
void jkaG2TimReset(void);
const char *jkaG2SlotModel(int slot);
void JKA_SkinChkRearmInGame(void);

/* M5B7 second-core Ghoul2 skinning (tr_ghoul2.cpp): drain every
 * queued skin job and pump the checksum records. Called at the
 * top of RB_EndSurface (tr_shade.cpp) — every tess consumer
 * lives below that point, so one drain there covers them all.
 * No-op when the split never engaged. */
void JKA_SkinDrain(void);

/* GL-layer submit-stats class hint (gl_core.c, declared in
 * jka_gl_platform.h): 0 = world/other, 1 = ghoul2. Set from
 * RB_RenderDrawSurfList's interval tracker so the layer's
 * per-class submit/emitState/vert counters attribute each
 * jkaBackend_Submit to the batch that produced it. */
void jkaGLDebugSetSubmitClass(int cls);

#ifdef __cplusplus
}
#endif

#define JKA_FT_ADD(idx_, t0_) \
	do { jkaFtTicks[idx_] += (unsigned long long)(svcGetSystemTick() - (unsigned long long)(t0_)); } while (0)

#else /* !__3DS__: host syntax checks keep the call sites, timing is a no-op */
#define JKA_FT_FRONT 0
#define JKA_FT_WORLD 1
#define JKA_FT_GHOUL2 2
#define JKA_FT_OTHER 3
#define JKA_FT_PRESENT 4
#define JKA_FT_HARNESS 5
#define JKA_FT_G2SURF 6
#define JKA_FT_G2FLUSH 7
#define JKA_FT_WFLUSH 8
#define JKA_FT_SHADE 9
#define JKA_FT_N 10
#define JKA_FT_ADD(idx_, t0_) do { } while (0)
#define JKA_SkinDrain() do { } while (0)
#endif
