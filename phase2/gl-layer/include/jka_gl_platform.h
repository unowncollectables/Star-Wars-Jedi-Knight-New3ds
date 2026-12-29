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

#include <stddef.h> /* size_t (jkaGLDebugCopyStats) */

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

/* M5B14 Lane D — bottom-screen spec UI seam (bottom-ui-impl-spec
 * §3.2/§3.3, kit §7): a second citro3d target (GFX_BOTTOM) created
 * beside the top target in gl_core.c, drawn ONLY inside the
 * renderer's already-open frame. The host registers the UI module's
 * draw hook + dirty query after PlatformInit; the backend's present
 * path invokes the hook before frame close, only when the dirty
 * query reads 1, switching C3D_FrameDrawOn to the bottom target and
 * restoring the top target after. The layer includes no host header
 * and the hook adds ZERO C3D_FrameBegin/FrameEnd/FrameSync/
 * gxCmdQueueWait sites (registry class 80 stays absent). */
typedef void (*jkaGLBottomDrawHook)(void);
typedef int  (*jkaGLBottomDirtyFn)(void);
void jkaGL_SetBottomDrawHook(jkaGLBottomDrawHook fn);
void jkaGL_SetBottomDirtyFn(jkaGLBottomDirtyFn fn);
/* 1 when the bottom target was created (UI may draw); 0 = creation
 * failed (logged once in the layer) and the UI module stays inert —
 * the bottom screen is never a boot blocker. */
int  jkaGL_BottomTargetReady(void);
/* JK M5B22 load pump: present the bottom target alone when no frame
 * is open (map loads present nothing for minutes). 1 = presented. */
int  jkaGL_PumpBottomOnly(void);
/* JK M5B22: TexSubImage2D drops so far (bottom UI falls back to a full upload). */
unsigned int jkaGlTexSubDroppedCount(void);
/* M5B14 Lane D: 1 once any character-preview-class submit (the
 * PREVIEWDRAW sub-rect-viewport signature) has been seen — the
 * CREATION discriminator the host's frame-loop poll reads. */
int  jkaGLDebugPreviewSeen(void);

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

/* M4-3 submit census (phase2/m4-3-impl.md): log the next `submits`
 * draw submissions, one CENSUS line each — menu-space rect, unit-0
 * texture name/size/mean colour, verts[0] colour, blend/alpha/depth
 * state — then a CENSUS DONE line. Unlike the one-shot arms above,
 * this names every submit in a frame. Inert unless armed. */
void jkaGLDebugArmCensus(int submits);

/* M4-4 probe arms (phase2/m4-3-artabsence.md §7 + hardware-verdict-
 * m4-3.md §9b): CENSUS2 is the census line plus the EMITTED-state
 * fields the M4-3 census never logged (depthFunc/depthMask,
 * colorMask, scissor, viewport, cull/front, fog, stencil, unit-1
 * state, unit-0 allocLevels + minFilter, tc ranges, v0 clip) — the
 * only channels left that could separate the art-absence victims
 * from the survivors. The three frame arms are set by the host for
 * exactly one menu frame each, sequenced by frame count:
 *   DepthKill  — emitState forces depthTest off for every submit
 *                (art-absence P2: depth channel convicted or dead).
 *   EmitAll    — every submit runs a full emitState, no diffing
 *                (P3: emit-diffing/shadow desync convicted or dead).
 *   Isolate    — only the submit with this per-frame ordinal draws
 *                (P5; -1 = off). Because menu frames never clear,
 *                art that lands during an armed frame PERSISTS on
 *                screen — one photo after the sequence reads the
 *                accumulated result, and the log names the arm that
 *                was active when each submit first landed. */
void jkaGLDebugArmCensus2(int submits);
void jkaGLDebugSetDepthKill(int on);
void jkaGLDebugSetEmitAll(int on);
void jkaGLDebugSetIsolateSubmit(int idx);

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

/* M5B4 geometry staging ring (phase2/cheatsheet-quake3ds-audit.md
 * §2/§6): since-boot high-waters of the vertex/index ring cursors
 * and the ring fence (flush) count. The hardware log's proof the
 * append+fence discipline engaged: high-waters well past a single
 * draw's footprint mean submissions appended instead of rewriting
 * offset 0, and every flush line in the log is one wrap that
 * waited for the GPU before reusing in-flight space. */
void jkaGLDebugRingStats(unsigned *vHigh, unsigned *iHigh, unsigned *flushes);

/* M5B12 (THE WITNESS): the ring's CURRENT state for the
 * witness sampler — staged bytes (vertex cursor x vertex
 * size + index cursor x 2), the vertex-ring cursor in bytes
 * (the W31 ringoff field), the vertex cursor and capacity in
 * vertices (the W31 gxq pair), and the since-boot flush
 * count (the W31 gxsub field). Plain loads only; called from
 * the sampler thread. */
void jkaGLDebugWitnessRing(unsigned *stagedBytes, unsigned *ringOffBytes,
                           unsigned *gxqNum, unsigned *gxqMax, unsigned *flushes);

/* M5B4 CPU-copy release: count of retained level-0 CPU copies
 * freed at build (mip-chain and ETC builds only — see
 * texBuildPending in gl_texture.c) and their total bytes. The
 * hardware log's proof the menu-path load headroom was returned. */
void jkaGLDebugCopyStats(unsigned *released, size_t *bytes);

/* JK M5B31 T1/R5: aggregate ETC1 encode cost since boot —
 * call count, total encode milliseconds, total 4x4 blocks
 * encoded. Read by the host at MAP REACHED, beside the COPY
 * RELEASE line (lane 4 R5: the encode share of the load was
 * unmeasured on hardware before this build). */
/* JK M5B43 TEXCACHE: finished level-0 texture records (see gl_texture.c). */
typedef struct
{
    unsigned gpuFmt;
    int w, h, srcW, srcH, bpp;
    int etc, etcAlpha, fmt565, fmtRgba4, fmt5551, packed16, mipmapped, ladderHalf;
    unsigned bytes;
} JkaTexCacheRec;
void jkaGLTexCaptureArm(void);
int  jkaGLTexCaptureTake(JkaTexCacheRec *rec, void **bytes);
int  jkaGLTexImageCached(const JkaTexCacheRec *rec, const void *bytes);
int  jkaGLTexCacheInfo(unsigned name, JkaTexCacheRec *rec, const void **data); /* M5B59 TEXPACK */
void jkaGLVramArm(int enabled);
void jkaGLTexDescribe(unsigned name, char *out, unsigned cap); /* M5B63 G2TEX */
void jkaGLMipArm(int enabled);   /* M5B63 MIPS: after each level load */
/* M5B63 WORLDCACHE (gl_core.c / gl_draw.c) */
void *jkaGLWcArenaGet(int wantVerts, int *gotVerts);
void jkaGLWcCaptureArm(void *dst, int nverts);
int  jkaGLWcCaptureDone(void);
void jkaGLWcDrawNext(void);
void jkaGLWcStats(unsigned *draws, unsigned *idx, unsigned *caps, unsigned *miss);
void jkaGLMipSample(int on);     /* M5B63 MIPS: A/B switch, takes effect at the next bind */
void jkaGLMipStats(unsigned *built, unsigned *bytes, unsigned *ms, int *sampling); /* M5B62 VRAMTEX: start counting after a level load (enabled 0 = keep all linear) */
int  jkaGLTexImageCachedRead(const JkaTexCacheRec *rec, int (*readFn)(void *dst, unsigned n, void *ctx), void *ctx, unsigned expectFnv); /* M5B59 */
unsigned jkaGLTexHash(const void *p, unsigned n); /* M5B59 */
void jkaGLTexReleaseCpuCopy(void);
/* JK M5B51 ETCART: 1 around the upload of a never-updated texture loaded from a file. */
void jkaGLSetStaticArtHint(int on);

void jkaGLDebugEtcStats(unsigned *calls, unsigned *ms, unsigned *blocks);

/* M5B5 PREVIEWDRAW: since-boot totals of submits that arrived
 * under a sub-rect viewport (the character-creation preview's
 * signature — see jkaSubmitInternal in gl_core.c) and their
 * vertex count. Zero after a character-creation visit convicts
 * the path upstream of the GL layer; nonzero with verts > 0
 * proves the layer receives the preview's draws. */
void jkaGLDebugPreviewDraws(unsigned *submits, unsigned *verts);

/* M4-2: TexSubImage2D counters for host frame reports — applied
 * sub-uploads (merged + re-uploaded) and dropped ones (level != 0 /
 * no retained CPU copy / bad format; each class log-once). */
unsigned jkaGLDebugTexSubApplied(void);
unsigned jkaGLDebugTexSubDropped(void);

/* M4-4 cinematic-freeze arm (hardware-verdict-m4-3.md §9b): while
 * set, TexSubImage2D calls are counted as frozen and not applied —
 * the cinematic texture holds its last frame while the menu keeps
 * animating. Set by the host for a bounded window mid-run; the
 * frozen counter is the log-side proof the arm caught calls. */
void jkaGLDebugSetTexSubFreeze(int on);
unsigned jkaGLDebugTexSubFrozen(void);

/* M5B14 Lane G (ingame-perf-plan §3 / present-path-research §5 /
 * backdrop-floorhunt-prep §§1-2):
 * - CpuCopyFnv: D2's ONE shared debug accessor — FNV-1a 32 over a
 *   texture's retained CPU copy (decode+merge output, caller
 *   order, above the upload row-flip). Device TEXSUBCHK and the
 *   host m5roq tool call this same function over this same
 *   buffer, so the two sides cannot drift. Returns 0 and
 *   *bytesOut=0 when the texture/copy is gone.
 * - CinTexName: GL name of the cinematic (backdrop) texture —
 *   the first texture a TexSubImage2D sub is applied to (the
 *   cinematic is the only TexSub caller class). 0 until then.
 * - TexFrameStats: TEXFRAME window counters — texture level
 *   uploads (C3D_TexLoadImage calls on both upload paths) since
 *   the last reset: count, bytes, CPU ticks spent inside the
 *   load call. The client resets at MAP REACHED and per FRAMET
 *   window, so a nonzero read in-game is a first-use upload.
 * - GpuTimes: citro3d's own timers for the last completed frame,
 *   captured in jkaBackend_BeginFrame after the SYNCDRAW begin
 *   fenced it: C3D_GetDrawingTime / C3D_GetProcessingTime (ms).
 * - FrameBeginAsync: optimisation #1(a) A/B — 0 (default) =
 *   shipped C3D_FRAME_SYNCDRAW begin; 1 = C3D_FRAME_NONBLOCK
 *   begin (on a busy return the layer falls back to SYNCDRAW so
 *   a frame always opens, and counts the miss in *asyncMisses
 *   via jkaGLDebugFrameBeginAsync). Falsifiable in one FRAMET
 *   window: the FRAMET line carries async= + the GPU times.
 * - SetStateChk: D3 STATECHK re-arm (auto-arms once per run when
 *   the cinematic reaches 10 applied subs; this setter follows
 *   the jkaGLDebugSetTexSubFreeze pattern for later re-arms). */
unsigned jkaGLDebugCpuCopyFnv(unsigned name, size_t *bytesOut);
unsigned jkaGLDebugCinTexName(void);
/* JK M5B30 T3: register the bottom panel's GL texture name
 * (jk_btm's tex, the first texture created) so TEXSUBCHK
 * can give the panel's transfers their own readback cadence
 * across the load and cinematic windows (the global cadence
 * — first 3 subs + every 60th — only ever witnessed the
 * panel through creation). 0 (never called) = no panel
 * cadence, the pre-M5B30 behaviour. */
void jkaGLDebugSetPanelTex(unsigned name);
void jkaGLTexSetLiveRect(unsigned name, int w, int h);	/* M5B66 SWIZFAST */
void jkaGLDebugTexFrameStats(unsigned *uploads, unsigned *bytes,
                             unsigned long long *ticks);
void jkaGLDebugResetTexFrameStats(void);
void jkaGLDebugGpuTimes(float *drawingMs, float *processingMs);
void jkaGLDebugSetFrameBeginAsync(int on);
int  jkaGLDebugFrameBeginAsync(unsigned *misses);
void jkaGLDebugSetStateChk(int on);

/* M4-7: the M4-5 demote A/B switch (jkaGLDebugSetDemoteEnabled /
 * jkaGLDebugDemoteEnabled) and the M4-6 sentinel arm
 * (jkaGLSentinelArm) are DELETED with the demote rebuild
 * (phase2/cheatsheet-texture-audit.md). NoMip is handled by the
 * maxLevel clamp in jkaTexReassert — there is no switch, no phase
 * A/B, and no sentinel in this build. */

#ifdef __cplusplus
}
#endif

#endif /* JKA_GL_PLATFORM_H */
