/* jka_witness.h — JK M5B12 Item 2: THE WITNESS client (Jedi
 * Knight's adoption of the programme-wide live logger; the
 * protocol is ~/workspace/the-witness/witness-protocol.md,
 * the integration contract is
 * ~/workspace/the-witness/client/INTEGRATION.md).
 *
 * The design is Sam's, proven on hardware in Sam Build 31:
 * stamps are plain volatile stores into a snapshot cell
 * (atomic on ARM11, no locks, no syscalls — safe from any
 * thread, any context); a dedicated sampler thread wakes
 * every 250 ms, formats each line itself, and emits it on
 * TWO channels carrying identical sequence numbers: a UDP
 * stream to The Witness receiver on Nate's PC, and a
 * private per-line-flushed SD file that stays authoritative
 * when the stream cannot run.
 *
 * JK's numbering mirrors Sam's exactly (engine 1-5, backend
 * 6+; the protocol's same-fields rule — a W31* token may be
 * reused only by a record carrying the same fields):
 *   engine (OpenJK frame loop, code/qcommon/common.cpp
 *   Com_Frame + platform3ds/sys_3ds_window.cpp WIN_Present):
 *     1 FRAME_BEGIN   Com_Frame entered
 *     2 RENDER_START  about to call CL_Frame
 *     3 RENDER_END    CL_Frame returned
 *     4 SWAP_CALL     about to present (WIN_Present)
 *     5 SWAP_RET      present returned
 *   backend (gl-layer):
 *     6  BEGINFRAME   jkaGL_PlatformBeginFrame
 *     7  SUBMIT       jkaSubmitInternal entry (the layer's
 *                     single submit choke point — both
 *                     jkaBackend_Submit and
 *                     jkaBackend_SubmitIndexed funnel here)
 *     8  UPLOAD       a texture level handed to
 *                     C3D_TexLoadImage (both upload paths)
 *     9  REWIND       ringFlush entry (a ring wrap/reuse)
 *     10 FENCE_IN     about to fence (FrameEnd+FrameBegin
 *                     SYNCDRAW, or a bare FrameSync)
 *     11 FENCE_OUT    fence returned
 *     12 ENDFRAME     jkaBackend_Present (the frame's
 *                     C3D_FrameEnd)
 *
 * Build gates (the release-strip contract): JK_WITNESS=0
 * compiles the implementation TU to empty entry points and
 * every call site still links; JK_WITNESS_NET=0 keeps the
 * file channel and compiles the stream out. The M5 build
 * scripts pass neither — the witness ships ON in M5B12.
 */
#ifndef JKA_WITNESS_H
#define JKA_WITNESS_H

#ifndef JK_WITNESS
#define JK_WITNESS 1
#endif
#ifndef JK_WITNESS_NET
#define JK_WITNESS_NET 1
#endif

#define JK_WP_FRAME_BEGIN	1
#define JK_WP_RENDER_START	2
#define JK_WP_RENDER_END	3
#define JK_WP_SWAP_CALL		4
#define JK_WP_SWAP_RET		5
#define JK_WP_BEGINFRAME	6
#define JK_WP_SUBMIT		7
#define JK_WP_UPLOAD		8
#define JK_WP_REWIND		9
#define JK_WP_FENCE_IN		10
#define JK_WP_FENCE_OUT		11
#define JK_WP_ENDFRAME		12

#ifdef __cplusplus
extern "C" {
#endif

/* One plain store (plus the transition ring). Never blocks,
 * never allocates, never prints. Safe before init (a no-op
 * until the cell is live) and after shutdown. */
void JKWitnessStamp(int iWaypoint);

/* Start the sampler (idempotent). Called at the top of
 * M4_RunClient, before Com_Init, so the witness spans every
 * load; nothing in any load path ever joins the sampler. */
void JKWitnessInit(void);

/* Stop + join the sampler, emit W31END, close both channels.
 * Called only at client-loop-over teardown points. */
void JKWitnessShutdown(void);

/* M5B14: the module's own reported stream-live state
 * (1 = stream up, exactly the W31NET line's stream=on;
 * 0 otherwise, including JK_WITNESS_NET=0 builds). A plain
 * read of a sampler-owned flag — safe from any thread.
 * The bottom-screen UI's witness-liveness dot consumes it
 * ONLY through the frame-loop poll in client code
 * (JKBtm_SetWitnessLive(JKWitnessStreamLive())); the
 * sampler thread never calls into the UI module. */
int JKWitnessStreamLive(void);

/* M5B14 class-81 load brackets: called from cl_main.cpp at
 * the synchronous world load's entry (CL_MapLoading) and
 * exit (CL_StartHunkUsers, after CL_InitCGame). Each emits
 * a W31LOAD line and records the bracket in sampler-
 * visible state for the W31LIVE discriminator. */
void JKWitnessLoadBegin(void);
void JKWitnessLoadEnd(void);

#ifdef __cplusplus
}
#endif

#endif /* JKA_WITNESS_H */
