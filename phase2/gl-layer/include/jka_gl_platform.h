/*
 * jka_gl_platform.h — platform seam between the GL layer and the host.
 *
 * The layer never initialises hardware by itself. The host (the future
 * GLimp-equivalent in the engine, or a test app like the Spike A smoke
 * build) calls these. Present takes an eye parameter from day one so
 * Phase 2's stereo decision is not designed out (scope §8, R6).
 */
#ifndef JKA_GL_PLATFORM_H
#define JKA_GL_PLATFORM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Create the citro3d context + top-screen render target (400x240,
 * RGBA8 colour, 24-bit depth + 8-bit stencil) and reset all layer
 * state to GL defaults. Returns 1 on success, 0 on failure (logged). */
int  jkaGL_PlatformInit(void);

/* Submit the frame: flush state, end the citro3d frame, present.
 * eye: 0 = left/mono. Spike A renders eye 0 only. */
void jkaGL_PlatformPresent(int eye);

/* Start a new frame (bind target, apply pending viewport). Called by
 * the host once per frame before any GL drawing. */
void jkaGL_PlatformBeginFrame(void);

/* Tear down citro3d + free layer allocations. */
void jkaGL_PlatformShutdown(void);

/* Frame counter / timing for test harnesses. */
unsigned jkaGL_PlatformFrameCount(void);

/* Debug: arm a one-shot log at the next draw submission — vertex
 * count, emitted cull/depth state, and the clip coordinates of the
 * first vertices as the layer's own matrix code computes them.
 * For "submitted but invisible" diagnosis; see gl_core.c. */
void jkaGLDebugArmClipLog(void);

/* Build 12 red-smear ladder (phase2/m3-redsmear-audit.md): arm a
 * one-shot log at the next draw submission — bound texture name per
 * unit, per-unit texenv mode + GL_TEXTURE_2D enable, the client-array
 * texcoord pointers per unit, and the tc0/tc1 ranges of the submitted
 * vertices. Discriminates texcoord cross-feeding at draw time. */
void jkaGLDebugArmStateLog(void);

/* Build 15 floor hunt (phase2/work-log.md Build 15): arm the
 * FLOORLOG/TEXLIVE readback — the next submissions that bind the
 * watched textures (2097 = textures/rift/floor1b, the noisy floor;
 * 2098 = the temple walls, the known-good control) dump their
 * C3D_Tex GPU-visible fields (pre = as found at submit, post = as
 * emitted after the bind-time re-assert) and, on the pre print,
 * checksum the texture memory in place against the upload record.
 * The arm clears once both textures have printed pre and post. */
void jkaGLDebugArmFloorLog(void);

/* Build 12 red-smear ladder, phase P-D: while non-zero, the layer
 * exchanges the two texcoord sets of every fetched/immediate vertex
 * (diffuse sampled with the lightmap set and vice versa). Pure
 * instrumentation: stock rendering is restored by setting it to 0. */
void jkaGLDebugSetTcSwap(int swap);
int  jkaGLDebugTcSwap(void);

/* Night-shift perf (phase2/night-shift-perf-plan.md candidates 1+3):
 * A/B switch for the indexed unique-vertex submission path in
 * gl_draw.c. While non-zero (the default — host verification of the
 * indexed path against the original per-index path is bit-exact;
 * see phase2/night-shift-perf-impl.md), DrawElements on the fast
 * layout fetches each batch's unique vertices once and submits
 * them with a u16 index buffer. Set to 0 to restore the Build 14
 * expanded per-index fetch for A/B comparison. Same debug-setter
 * pattern as jkaGLDebugSetTcSwap; the harness alternates it per
 * summary window like r_g2SkinOpt. */
void jkaGLDebugSetIndexedOpt(int on);
int  jkaGLDebugIndexedOpt(void);

/* Build 13 (Lane B, m3-ghoul2-flush-audit.md): jkaBackend_Submit
 * instrumentation — per-class (0 = world/other, 1 = ghoul2, set via
 * jkaGLDebugSetSubmitClass) submit / emitState / vertex counters and
 * emitState-vs-drawChunks tick accumulators. Pure counters; the
 * getter copies a consistent-enough snapshot for log lines. */
typedef struct
{
    unsigned long long emitTicks;
    unsigned long long drawTicks;
    unsigned int submits[2];
    unsigned int emits[2];
    unsigned int verts[2];
    /* Build 14 (Lane B, m3-flush2-lane-b.md): fetch/convert time in
     * gl_draw.c's DrawElements/DrawArrays loops (index decode +
     * per-index vertex fetch), which runs before jkaBackend_Submit
     * and was therefore outside the emit/draw brackets above.
     * fetchVerts counts fetched vertices (all classes);
     * fetchFastVerts counts those taken by the direct-copy fast
     * path, so fast-path coverage is visible in the same line. */
    unsigned long long fetchTicks;
    unsigned int fetchVerts;
    unsigned int fetchFastVerts;
    /* Night-shift perf (candidate 1): unique vertices actually
     * fetched by the indexed path (per submitted index on every
     * other path, where no dedup happens). Proof counter for the
     * plan: lfetchT/ldrawT must fall at unchanged lvert while this
     * reads ~unique/index of fetchVerts. */
    unsigned int fetchUniqueVerts;
} JkaGlSubmitStats;

void jkaGLDebugSetSubmitClass(int cls);
void jkaGLDebugGetSubmitStats(JkaGlSubmitStats *out);
void jkaGLDebugResetSubmitStats(void);

/* M4-2: TexSubImage2D counters for host frame reports — applied
 * sub-uploads (merged + re-uploaded) and dropped ones (level != 0 /
 * no retained CPU copy / bad format; each class log-once). */
unsigned jkaGLDebugTexSubApplied(void);
unsigned jkaGLDebugTexSubDropped(void);

#ifdef __cplusplus
}
#endif

#endif /* JKA_GL_PLATFORM_H */
