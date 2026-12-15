/* jk_witness.cpp — JK M5B12 Item 2: THE WITNESS client for
 * Jedi Knight (Star Wars adopts second, per
 * ~/workspace/the-witness/ADOPTION.md; Sam proved the design
 * on hardware in its Build 31).
 *
 * A snapshot cell stamped with plain volatile stores at
 * twelve waypoints (five in OpenJK's frame loop, seven at
 * the GL layer's choke points — see jka_witness.h), and a
 * dedicated sampler thread that wakes every 250 ms, formats
 * each line itself, and emits it on two channels carrying
 * identical sequence numbers: a UDP stream to The Witness
 * receiver on Nate's PC, and a private per-line-flushed SD
 * file (sdmc:/jka/<buildtag>-witness.log) that stays
 * authoritative when the stream cannot run.
 *
 * Discipline (the integration contract, INTEGRATION.md):
 *  - Stamps are atomic stores only — no locks, no syscalls,
 *    no formatting, safe from any thread. All formatting,
 *    file and socket work happens on the sampler thread.
 *  - The sampler is created at client boot (top of
 *    M4_RunClient, before Com_Init) and is NEVER joined
 *    across a load; it is stopped only at client-loop-over
 *    teardown. It outlives every load by construction.
 *  - Core: 2 first, then 1, taken from the boot core census
 *    (main.cpp's raw svcCreateThread probes fill
 *    g_jkCoreGranted before the client thread starts); if
 *    the census is somehow empty at init, the sampler
 *    probes the cores itself the way Sam's client does.
 *  - socInit is for LOGGING ONLY (the stream). The RSF
 *    already grants soc:U (phase2/m4/jka-178.rsf,
 *    ServiceAccessControl) — no RSF change was needed.
 *  - Emission NEVER goes through CL_RefPrintf: that funnel
 *    is engine-thread code and was M5B7's crash site. The
 *    sampler writes through its own FILE* and socket only.
 *  - Emission policy (protocol §3): a heartbeat line every
 *    20 samples (5 s) while everything flows; a line every
 *    sample once the ENGINE layer has dwelled >= 1 s (a
 *    park); the 32-entry transition ring dumped once per
 *    episode at >= 2 s.
 *  - In the Azahar gate every sendto fails with a
 *    permission errno (13, EACCES, in this build's gate —
 *    the emulator's soc:U refuses sends; a known limit, not
 *    a client bug): the client names that failure once in
 *    its own W31NETERR line and the file channel is the
 *    gate's authority, exactly as Sam's gate ran.
 *
 * JK M5B13 — the stream that can't be silenced
 * (hardware-verdict-m5-12.md): on HARDWARE the M5B12 stream
 * died at birth — socket() failed on the sampler's single
 * boot-time attempt, no retry was ever made, and no errno
 * was captured, so the run's witness was file-only and the
 * failure itself was invisible. Three changes:
 *  - RETRY LADDER: bringing the stream up is a per-attempt
 *    function (JKWitnessNetTry) the sampler calls at start
 *    and then once per 20 wakes (5 s) until the stream is
 *    up or the sampler stops. EVERY failed attempt emits
 *    one W31NETERR line naming the step (memalign /
 *    socInit / socket) and its error (errno + strerror for
 *    socket, the Result for socInit). socInit failure no
 *    longer aborts the attempt — the ladder continues to
 *    socket(), which is the operative test (Sam's client
 *    shape: its sampler starts later in boot and treats the
 *    socket attempt itself as the test even when socInit
 *    lost to an earlier owner). The soc buffer is allocated
 *    once across attempts; socExit is owed only when our
 *    socInit actually succeeded. On recovery the sampler
 *    re-emits W31HEAD + W31NET with "(recovered, attempt N)".
 *  - BEACON AUTO-DISCOVERY (the-witness/LIVE-VIEW-DESIGN.md
 *    §5, JK column — items 1-2 only; JK has no shot/video
 *    sender, so §5 items 3-4 do not apply): at stream-up
 *    the socket also bind()s the witness port; each wake
 *    the sampler drains up to 4 datagrams non-blocking, and
 *    a datagram starting "W2BEACON" adopts its SOURCE
 *    sockaddr verbatim as the unicast target (nothing is
 *    parsed out of the payload). Adoption is logged once
 *    per change; if no beacon arrives for 10 s while
 *    adopted, the target reverts to the home destination
 *    (cfg / broadcast) and the revert is logged once.
 *    witness.cfg stays an optional override that sets the
 *    home destination; broadcast is the fallback until the
 *    first beacon. If bind() fails the stream runs exactly
 *    as M5B12's did (ephemeral port, no drain) and the
 *    W31NET line says bind=failed.
 *  - Tiny-client rules hold throughout: sampler thread
 *    only, every socket non-blocking, drop-don't-block —
 *    the drain is bounded and a full queue costs nothing.
 *
 * JK M5B14 — witness client fixes (m5b14-brief.md §§0.10,
 * 0.11, 3.2):
 *  - NETERR errno fix (neterr-errno-research.md §6):
 *    calico's socket layer stores a NEGATIVE errno on
 *    service-level failure; the M5B13 formatter's
 *    `iErrno >= 0` sign-sentinel discarded it and printed
 *    the call site's dummy rc=0. The formatter now branches
 *    on an explicit kind (JK_WNE_ERRNO / JK_WNE_RESULT),
 *    captures are sign-normalised at the call site, and
 *    the raw value rides the line (`errno=%d (%s) raw=%d`);
 *    deep-band magnitudes (> 255, not POSIX errnos) are
 *    labelled `soc-internal`, never passed to strerror.
 *    Invariants: errno is read at the call site, by value,
 *    BEFORE JKWitnessEmit performs any file I/O; every
 *    failed ladder attempt emits exactly one NETERR line
 *    naming step + measured error — a line carrying an
 *    unmeasured constant in either slot is a defect by
 *    definition. Gate-only synthetic captures ride
 *    JK_GATE_WITNESS_ERRNO (never defined in ship builds).
 *  - RECEIVE CENSUS (jk-discovery-audit.md JK-D1): the
 *    beacon drain counts EVERY successful recvfrom into
 *    jkWitDiscRx before any classification; discrx= rides
 *    the W31 sample and W31END lines, so silence is a
 *    number, not an absence (Sam B35's discrx= shape).
 *  - BIND LATCH (jk-discovery-audit.md JK-D2/D3): a failed
 *    bind no longer latches discovery off for the life of
 *    the process. Bind state is tracked as not-attempted /
 *    ok / failed (with its measured errno); while the
 *    stream is up and unbound, the sampler retries the
 *    bind on the ladder cadence (every 20 wakes) on the
 *    SAME socket — the working stream is never torn down
 *    to retry a bind.
 *  - CLASS-81 (hardware-verdict-m5-13.md §5 — the app
 *    misread M5B13's synchronous load as a stall): load
 *    brackets + an independent heartbeat, Sam B33's shape.
 *    JKWitnessLoadBegin/End bracket the synchronous world
 *    load (call sites in cl_main.cpp: CL_MapLoading entry,
 *    CL_StartHunkUsers just after CL_InitCGame returns)
 *    and emit W31LOAD begin/end lines; the sampler pairs
 *    every W31 sample with a W31LIVE line whose live=
 *    discriminator (FLOW / LOAD / MOVE / STILL) reads the
 *    bracket state + raw counters, so a long load files
 *    as LOAD, not a park. The bracket emits are the one
 *    deliberate exception to sampler-only emission — a
 *    handful per load, through JKWitnessEmit, as Sam's.
 *  - EXIT FUNNEL CHANGE 4 (exit-funnel-final.md §3 item
 *    5): JKWitnessShutdown branches on the threadJoin
 *    result — on timeout it logs a W31JOINTIMEOUT line
 *    and SKIPS threadFree (the handle leaks into process
 *    exit); on success it frees exactly as before.
 *
 * JK's W31 field meanings (the protocol's same-fields rule:
 * the tokens are reused because the fields are the same):
 *   engframes = FRAME_BEGIN stamps (the cell's own count)
 *   frames    = jkaGL_PlatformFrameCount() (presented)
 *   draws     = SUBMIT stamps (jkaSubmitInternal entries)
 *   staged    = ring bytes currently staged (v+i cursors)
 *   gxsub     = ring flush (fence) count since boot
 *   ringoff   = vertex-ring cursor, bytes
 *   gxq       = vertex cursor / ring capacity, in vertices
 *   cmdbuf    = 0, trace = 0 — JK exposes no citro3d
 *               command-buffer or staging-trace counter;
 *               the fields ride as documented constants so
 *               the record shape stays Sam's.
 *   net       = stream datagrams sent / failed
 *   discrx    = datagrams received by the beacon drain
 *               since boot, counted before classification
 *               (M5B14; Sam B35's counted receive probe)
 *
 * Build gates: JK_WITNESS=0 -> the three entry points below
 * compile empty and every call site still links (the
 * release strip). JK_WITNESS_NET=0 -> file channel only.
 */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <malloc.h>

#include "jka_witness.h"
#include "jka_gl_platform.h"	/* jkaGL_PlatformFrameCount, jkaGLDebugWitnessRing */
#include "../source/harness_log.h"	/* HLog */

extern "C" const char *g_m4BuildTag;		/* main.cpp (BUILD_TAG) */
extern "C" volatile int g_jkCoreGranted[3];	/* main.cpp core census */

#if JK_WITNESS

/* ------------------------------------------------------------------ */
/* The snapshot cell. Plain volatile fields; writers store, */
/* the sampler loads. The sequence is bumped LAST in every  */
/* stamp, so a sample whose seq moved mid-read is visible   */
/* as such (the receiver counts gaps from net= anyway).     */
/* ------------------------------------------------------------------ */

#define JK_WITNESS_RING 32

typedef struct JKWitnessRingEnt_s
{
	volatile unsigned int uiSeq;
	volatile int          iWP;
	volatile unsigned int uiT;
	volatile int          iEngFrames;
	volatile int          iDraws;
} JKWitnessRingEnt;

typedef struct JKWitnessCell_s
{
	volatile int          iWP;		/* last backend waypoint */
	volatile unsigned int uiT;		/* ms of last backend stamp */
	volatile int          iEngWP;		/* last engine waypoint */
	volatile unsigned int uiEngT;		/* ms of last engine stamp */
	volatile int          iEngFrames;	/* FRAME_BEGIN stamps */
	volatile int          iSubmits;		/* SUBMIT stamps */
	volatile unsigned int uiSeq;		/* bumped last, every stamp */
	JKWitnessRingEnt      aRing[JK_WITNESS_RING];
	volatile unsigned int uiRingHead;	/* next ring slot */
} JKWitnessCell;

static JKWitnessCell jkWitCell;
static volatile int  jkWitLive = 0;

/* M5B14 class-81 load bracket state: plain volatile stores
 * from the load thread (JKWitnessLoadBegin/End), read by
 * the sampler's W31LIVE discriminator. Depth-counted so a
 * nested or repeated entry cannot close the bracket early. */
static volatile int           jkWitLoadDepth = 0;
static volatile unsigned int  jkWitLoadStartMs = 0;

static const char *JK_WP_Name(int iWP)
{
	switch (iWP)
	{
	case 0:  return "NONE";
	case JK_WP_FRAME_BEGIN:  return "FRAME_BEGIN";
	case JK_WP_RENDER_START: return "RENDER_START";
	case JK_WP_RENDER_END:   return "RENDER_END";
	case JK_WP_SWAP_CALL:    return "SWAP_CALL";
	case JK_WP_SWAP_RET:     return "SWAP_RET";
	case JK_WP_BEGINFRAME:   return "BEGINFRAME";
	case JK_WP_SUBMIT:       return "SUBMIT";
	case JK_WP_UPLOAD:       return "UPLOAD";
	case JK_WP_REWIND:       return "REWIND";
	case JK_WP_FENCE_IN:     return "FENCE_IN";
	case JK_WP_FENCE_OUT:    return "FENCE_OUT";
	case JK_WP_ENDFRAME:     return "ENDFRAME";
	default:                 return "?";
	}
}

extern "C" void JKWitnessStamp(int iWaypoint)
{
	if (!jkWitLive)
	{
		return;
	}
	const unsigned int uiNow = (unsigned int)osGetTime();
	if (iWaypoint >= JK_WP_FRAME_BEGIN && iWaypoint <= JK_WP_SWAP_RET)
	{
		if (iWaypoint == JK_WP_FRAME_BEGIN)
		{
			jkWitCell.iEngFrames++;
		}
		jkWitCell.iEngWP = iWaypoint;
		jkWitCell.uiEngT = uiNow;
	}
	else
	{
		if (iWaypoint == JK_WP_SUBMIT)
		{
			jkWitCell.iSubmits++;
		}
		jkWitCell.iWP = iWaypoint;
		jkWitCell.uiT = uiNow;
	}
	JKWitnessRingEnt *pEnt = (JKWitnessRingEnt *)&jkWitCell.aRing[jkWitCell.uiRingHead % JK_WITNESS_RING];
	pEnt->iWP = iWaypoint;
	pEnt->uiT = uiNow;
	pEnt->iEngFrames = jkWitCell.iEngFrames;
	pEnt->iDraws = jkWitCell.iSubmits;
	pEnt->uiSeq = jkWitCell.uiSeq + 1;
	jkWitCell.uiRingHead++;
	jkWitCell.uiSeq++;	/* bumped last */
}

/* ------------------------------------------------------------------ */
/* Channels. Both are sampler-thread only.                  */
/* ------------------------------------------------------------------ */

static FILE          *jkWitFile = NULL;
static char           jkWitFilePath[64] = "";
static char           jkWitTag[16] = "JK/?";	/* "JK/12" from the build tag */
static int            jkWitCore = -2;

#if JK_WITNESS_NET
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>

#define JK_WITNESS_SOC_BYTES 0x100000

static void          *jkWitSocBuf = NULL;
static int            jkWitSocOwned = 0;
static int            jkWitSock = -1;
static struct sockaddr_in jkWitDest;		/* live target (home, or the adopted beacon source) */
static struct sockaddr_in jkWitDestHome;	/* cfg / broadcast — the fallback target */
static char           jkWitDestText[64] = "";	/* home target as text */
static char           jkWitLiveText[64] = "";	/* live target as text */
static int            jkWitPort = 39731;
static int            jkWitCfgRead = 0;
static int            jkWitSocUp = 0;		/* our socInit succeeded */
static int            jkWitBound = 0;		/* bind() to the witness port ok — beacon drain live */
static int            jkWitAttempts = 0;
static int            jkWitBeaconAdopted = 0;
static unsigned int   jkWitLastBeaconMs = 0;
static int            jkWitNetUp = 0;
static int            jkWitNetErrTold = 0;
static volatile int   jkWitNetSent = 0;
static volatile int   jkWitNetFailed = 0;
/* M5B14 receive census (JK-D1): EVERY datagram the beacon
 * drain's recvfrom returns, counted before classification. */
static volatile int   jkWitDiscRx = 0;
/* M5B14 bind state (JK-D2/D3): 0 = not attempted,
 * 1 = ok, 2 = failed (jkWitBindErrRaw holds the measured
 * raw capture, jkWitBindTries the failed-attempt count). */
static int            jkWitBindState = 0;
static int            jkWitBindErrRaw = 0;
static int            jkWitBindTries = 0;

/* M5B14 NETERR errno discipline (neterr-errno-research.md
 * §6): calico's socket layer stores a NEGATIVE errno on
 * service-level failure, so the formatter branches on an
 * explicit kind — never on the sign of the value — and the
 * errno branch carries the normalised magnitude in iErrno
 * plus the RAW capture in the rc slot. One tiny helper
 * picks the parenthetical for both errno lines (the ladder
 * line and the first-sendto line) so they can never drift:
 * strerror only for a plausible POSIX magnitude (1..255);
 * the deep service band is labelled soc-internal. */
enum { JK_WNE_ERRNO = 0, JK_WNE_RESULT = 1 };
static int JKWitnessErrnoNorm(int iRawErr)
{
	return (iRawErr < 0) ? -iRawErr : iRawErr;
}
static const char *JKWitnessErrnoName(int iErr)
{
	return (iErr > 0 && iErr <= 255) ? strerror(iErr) : "soc-internal";
}
#endif /* JK_WITNESS_NET */

/* Emit one formatted line (no trailing newline in pszLine)
 * on every live channel, with the same text — the sequence
 * numbers inside are the cell's, so both channels agree. */
static void JKWitnessEmit(const char *pszLine)
{
	if (jkWitFile)
	{
		fprintf(jkWitFile, "%s\n", pszLine);
		/* JK M5B37 LOGQUIET: the witness ran on core 2 flushing
		 * every line (~1,700 lines across M5B35's load), each an
		 * SD write queued in the same FS service the load reads
		 * its pk3s through. Flush at most every 3 s now. */
		static u64 s_witLastFlush = 0;
		const u64 tNow = svcGetSystemTick();
		if (tNow - s_witLastFlush >= (u64)SYSCLOCK_ARM11 * 3)
		{
			fflush(jkWitFile);
			s_witLastFlush = tNow;
		}
	}
#if JK_WITNESS_NET
	if (jkWitNetUp && jkWitSock >= 0)
	{
		char szWire[640];
		int iLen = snprintf(szWire, sizeof(szWire), "%s\n", pszLine);
		if (iLen < 0)
		{
			iLen = 0;
		}
		if (iLen >= (int)sizeof(szWire))
		{
			iLen = (int)sizeof(szWire) - 1;
		}
		if (sendto(jkWitSock, szWire, iLen, 0, (struct sockaddr *)&jkWitDest, sizeof(jkWitDest)) >= 0)
		{
			jkWitNetSent++;
		}
		else
		{
			jkWitNetFailed++;
			if (!jkWitNetErrTold)
			{
				jkWitNetErrTold = 1;
				/* Name the failure in the client's own line
				 * (Sam's W31NETERR shape): under Azahar this
				 * is errno 1 (EPERM) — the emulator refuses
				 * every send; on hardware a failure here is
				 * real news. The file channel carries this
				 * line either way. M5B14 (§6.4): the capture
				 * is taken into a local FIRST and normalised
				 * like the ladder's — calico can store a
				 * negative errno here too — with the raw
				 * value preserved on the line. */
				if (jkWitFile)
				{
					const int iRawErr = errno;
					const int iErr = JKWitnessErrnoNorm(iRawErr);
					fprintf(jkWitFile, "%s W31NETERR first sendto failed errno=%d (%s) raw=%d - stream dead this run, file channel authoritative\n",
						jkWitTag, iErr, JKWitnessErrnoName(iErr), iRawErr);
					fflush(jkWitFile);
				}
			}
		}
	}
#endif
}

/* M5B14 class-81 load brackets (Sam B33's shape): called
 * from cl_main.cpp at the synchronous world load's true
 * entry (CL_MapLoading) and exit (CL_StartHunkUsers, just
 * after CL_InitCGame returns). Each call records the
 * bracket in the sampler-visible state above AND emits its
 * W31LOAD line through JKWitnessEmit. A load that dies
 * mid-bracket (Sys_Error unwind) never calls End — the
 * bracket stays open and the sampler's W31LIVE line keeps
 * filing the dwell as LOAD, which is the point. */
extern "C" void JKWitnessLoadBegin(void)
{
	if (!jkWitLive)
	{
		return;
	}
	const unsigned int uiNow = (unsigned int)osGetTime();
	if (jkWitLoadDepth == 0)
	{
		jkWitLoadStartMs = uiNow;
	}
	jkWitLoadDepth++;
	char szLine[640];
	snprintf(szLine, sizeof(szLine), "%s W31LOAD begin fn=worldload depth=%d t=%llu engframes=%d frames=%d",
		jkWitTag, (int)jkWitLoadDepth, (unsigned long long)uiNow,
		(int)jkWitCell.iEngFrames, (int)jkaGL_PlatformFrameCount());
	JKWitnessEmit(szLine);
}

extern "C" void JKWitnessLoadEnd(void)
{
	if (!jkWitLive || jkWitLoadDepth <= 0)
	{
		return;
	}
	jkWitLoadDepth--;
	const unsigned int uiNow = (unsigned int)osGetTime();
	char szLine[640];
	snprintf(szLine, sizeof(szLine), "%s W31LOAD end fn=worldload ok=1 depth=%d dur=%d t=%llu engframes=%d frames=%d",
		jkWitTag, (int)jkWitLoadDepth,
		(int)(uiNow - jkWitLoadStartMs), (unsigned long long)uiNow,
		(int)jkWitCell.iEngFrames, (int)jkaGL_PlatformFrameCount());
	JKWitnessEmit(szLine);
}

#if JK_WITNESS_NET
/* One W31NETERR line per failed attempt, naming the step
 * and its error — the M5B13 ladder's receipt (see the file
 * header). Emitted through JKWitnessEmit, which reaches the
 * file channel while the stream is down. */
static void JKWitnessNetErrStep(const char *pszStep, int iKind, int iErrno, Result rc)
{
	char szLine[640];
	if (iKind == JK_WNE_ERRNO)
	{
		/* iErrno is the NORMALISED magnitude; rc carries
		 * the RAW capture verbatim (see the discipline
		 * note at the helpers). */
		snprintf(szLine, sizeof(szLine), "%s W31NETERR attempt=%d step=%s errno=%d (%s) raw=%d - retry in 5s",
			jkWitTag, jkWitAttempts, pszStep, iErrno,
			JKWitnessErrnoName(iErrno), (int)rc);
	}
	else
	{
		snprintf(szLine, sizeof(szLine), "%s W31NETERR attempt=%d step=%s rc=%d (0x%08lx) - retry in 5s",
			jkWitTag, jkWitAttempts, pszStep, (int)rc, (unsigned long)rc);
	}
	JKWitnessEmit(szLine);
}

/* The capture shape every errno call site uses (§6.2):
 * the caller reads errno into a local IMMEDIATELY after
 * the failed call (by value, before any JKWitnessEmit
 * file I/O can touch it) and hands the raw value here;
 * normalisation happens exactly once, here. */
static void JKWitnessNetErrErrno(const char *pszStep, int iRawErr)
{
	JKWitnessNetErrStep(pszStep, JK_WNE_ERRNO,
		JKWitnessErrnoNorm(iRawErr), (Result)iRawErr);
}

/* One bind attempt on the CURRENT socket (M5B14 bind-latch
 * fix, JK-D2): used by JKWitnessNetTry at stream-up and by
 * the sampler's ladder-cadence retries while the stream is
 * up. Success sets jkWitBound; failure records the state +
 * measured errno and names it on a NETERR line — but only
 * on the first failure or when the errno changes, so a
 * permanently refused bind cannot flood the log at the
 * retry cadence (the state rides every W31NET line). */
static void JKWitnessTryBind(void)
{
	struct sockaddr_in bindAddr;
	memset(&bindAddr, 0, sizeof(bindAddr));
	bindAddr.sin_family = AF_INET;
	bindAddr.sin_port = htons((u16)jkWitPort);
	bindAddr.sin_addr.s_addr = INADDR_ANY;
	errno = 0;
	if (bind(jkWitSock, (struct sockaddr *)&bindAddr, sizeof(bindAddr)) == 0)
	{
		jkWitBound = 1;
		jkWitBindState = 1;
		return;
	}
	const int iRawErr = errno;
	jkWitBound = 0;
	jkWitBindState = 2;
	jkWitBindTries++;
	if (iRawErr != jkWitBindErrRaw || jkWitBindTries == 1)
	{
		JKWitnessNetErrErrno("bind", iRawErr);
	}
	jkWitBindErrRaw = iRawErr;
}

/* One attempt at bringing the stream up (M5B13: the retry
 * ladder's rung — the sampler calls this at start and then
 * every 20 wakes until it returns 1). Steps: cfg (once) ->
 * soc buffer (once) -> socInit (once up, stays up) ->
 * socket -> bind. socInit failure does NOT abort the
 * attempt: socket() is the operative test (Sam's shape). */
static int JKWitnessNetTry(void)
{
	jkWitAttempts++;
	if (!jkWitCfgRead)
	{
		jkWitCfgRead = 1;
		/* Home target: sdmc:/jka/witness.cfg (ip= / port=
		 * lines), defaulting to the broadcast Sam ships
		 * with. The cfg is an optional override; the
		 * beacon (below) supersedes it while beacons
		 * arrive. */
		char szIp[48] = "255.255.255.255";
		FILE *pfCfg = fopen("sdmc:/jka/witness.cfg", "rt");
		if (pfCfg)
		{
			char szLine[128];
			while (fgets(szLine, sizeof(szLine), pfCfg))
			{
				if (!strncasecmp(szLine, "ip=", 3))
				{
					strncpy(szIp, szLine + 3, sizeof(szIp) - 1);
					szIp[sizeof(szIp) - 1] = '\0';
					strtok(szIp, " \t\r\n");
				}
				else if (!strncasecmp(szLine, "port=", 5))
				{
					jkWitPort = atoi(szLine + 5);
				}
			}
			fclose(pfCfg);
		}
		snprintf(jkWitDestText, sizeof(jkWitDestText), "%s:%d", szIp, jkWitPort);
		memset(&jkWitDestHome, 0, sizeof(jkWitDestHome));
		jkWitDestHome.sin_family = AF_INET;
		jkWitDestHome.sin_port = htons((u16)jkWitPort);
		jkWitDestHome.sin_addr.s_addr = inet_addr(szIp);
	}
	if (!jkWitSocBuf)
	{
		errno = 0;
		jkWitSocBuf = memalign(0x1000, JK_WITNESS_SOC_BYTES);
		if (!jkWitSocBuf)
		{
			/* M5B14: raw capture by value, normalised in
			 * the helper (uniform with the socket site). */
			JKWitnessNetErrErrno("memalign", errno);
			return 0;
		}
	}
	if (!jkWitSocUp)
	{
		const Result rc = socInit((u32 *)jkWitSocBuf, JK_WITNESS_SOC_BYTES);
		if (rc != 0)
		{
			/* Named, then the attempt CONTINUES to socket()
			 * — if an earlier owner holds the service the
			 * socket can still work, and if it can't, its
			 * own errno is the conviction. M5B14: the old
			 * -1 sign-sentinel is now the explicit
			 * JK_WNE_RESULT kind. */
			JKWitnessNetErrStep("socInit", JK_WNE_RESULT, 0, rc);
		}
		else
		{
			jkWitSocUp = 1;
			jkWitSocOwned = 1;
		}
	}
	errno = 0;
	jkWitSock = socket(AF_INET, SOCK_DGRAM, 0);
	if (jkWitSock < 0)
	{
		/* THE M5B12 CONVICTION, now with its errno captured:
		 * this is the step that failed silently at boot on
		 * hardware. M5B14: the capture goes through the
		 * normalising helper — under calico this value is
		 * NEGATIVE on a service-level refusal, which is
		 * exactly what the old sign-sentinel discarded. */
		JKWitnessNetErrErrno("socket", errno);
		return 0;
	}
	int iOne = 1;
	setsockopt(jkWitSock, SOL_SOCKET, SO_BROADCAST, &iOne, sizeof(iOne));
	const int iFlags = fcntl(jkWitSock, F_GETFL, 0);
	if (iFlags >= 0)
	{
		fcntl(jkWitSock, F_SETFL, iFlags | O_NONBLOCK);
	}
	/* Beacon auto-discovery (§5 item 1): bind the witness
	 * port so the app's W2BEACON datagrams can reach us.
	 * A bind failure is NOT fatal — the stream runs
	 * exactly as M5B12's did (ephemeral source port, no
	 * drain) and W31NET says so. M5B14 (JK-D2): it is no
	 * longer LATCHED either — JKWitnessTryBind records the
	 * failure and the sampler retries the bind on the
	 * ladder cadence while the stream stays up. */
	jkWitBindState = 0;
	jkWitBindErrRaw = 0;
	jkWitBindTries = 0;
	JKWitnessTryBind();
	jkWitDest = jkWitDestHome;
	jkWitBeaconAdopted = 0;
	snprintf(jkWitLiveText, sizeof(jkWitLiveText), "%s", jkWitDestText);
	jkWitNetUp = 1;
	return 1;
}

/* The beacon drain + staleness revert (§5 item 2), called
 * every sampler wake while the stream is up. Bounded and
 * non-blocking: at most 4 datagrams per wake, and only a
 * datagram starting "W2BEACON" has any effect — its SOURCE
 * becomes the unicast target, verbatim (nothing is parsed
 * out of the payload). W2ACK / W2MODE datagrams are drained
 * and ignored: JK has no shot/video sender yet. */
static void JKWitnessBeaconPoll(unsigned int uiNow)
{
	char szLine[640];
	if (jkWitBound)
	{
		for (int i = 0; i < 4; i++)
		{
			char szBuf[64];
			struct sockaddr_in src;
			socklen_t iSrcLen = (socklen_t)sizeof(src);
			const int iLen = recvfrom(jkWitSock, szBuf, sizeof(szBuf), 0,
				(struct sockaddr *)&src, &iSrcLen);
			if (iLen < 0)
			{
				break;	/* EAGAIN — the queue is drained */
			}
			/* M5B14 receive census (JK-D1): count EVERY
			 * received datagram here, before any
			 * classification — beacons, back-channel,
			 * foreign traffic alike — so the W31 line's
			 * discrx= distinguishes "nothing arrived"
			 * from "arrived but not adopted". */
			jkWitDiscRx++;
			if (iLen >= 8 && memcmp(szBuf, "W2BEACON", 8) == 0)
			{
				const int bChanged = !jkWitBeaconAdopted
					|| src.sin_addr.s_addr != jkWitDest.sin_addr.s_addr
					|| src.sin_port != jkWitDest.sin_port;
				jkWitDest = src;
				jkWitBeaconAdopted = 1;
				jkWitLastBeaconMs = uiNow;
				snprintf(jkWitLiveText, sizeof(jkWitLiveText), "%s:%d",
					inet_ntoa(src.sin_addr), (int)ntohs(src.sin_port));
				if (bChanged)
				{
					snprintf(szLine, sizeof(szLine), "%s W31NET beacon adopted target=%s (unicast)",
						jkWitTag, jkWitLiveText);
					JKWitnessEmit(szLine);
				}
			}
		}
	}
	if (jkWitBeaconAdopted && (int)(uiNow - jkWitLastBeaconMs) > 10000)
	{
		jkWitDest = jkWitDestHome;
		jkWitBeaconAdopted = 0;
		snprintf(jkWitLiveText, sizeof(jkWitLiveText), "%s", jkWitDestText);
		snprintf(szLine, sizeof(szLine), "%s W31NET beacon lost (no beacon for 10s) - reverted target=%s",
			jkWitTag, jkWitLiveText);
		JKWitnessEmit(szLine);
	}
}

static void JKWitnessNetDown(void)
{
	if (jkWitSock >= 0)
	{
		close(jkWitSock);
		jkWitSock = -1;
	}
	jkWitNetUp = 0;
	jkWitBound = 0;
	jkWitBindState = 0;	/* M5B14: next socket starts at not-attempted */
	jkWitBindErrRaw = 0;
	jkWitBindTries = 0;
	jkWitBeaconAdopted = 0;
	if (jkWitSocOwned)
	{
		socExit();
		jkWitSocOwned = 0;
	}
	jkWitSocUp = 0;
	if (jkWitSocBuf)
	{
		free(jkWitSocBuf);
		jkWitSocBuf = NULL;
	}
}
#endif /* JK_WITNESS_NET */

/* HEAD + W31NET emission, shared by the sampler's start
 * and its recovery path (M5B13: a stream that comes up on
 * a retry re-announces itself, with the attempt count). */
static void JKWitnessEmitHead(void)
{
	char szLine[640];
	snprintf(szLine, sizeof(szLine), "%s W31HEAD file=%s core=%d t=%llu build=JKA3DS-%s",
		jkWitTag, jkWitFilePath, jkWitCore,
		(unsigned long long)osGetTime(), g_m4BuildTag);
	JKWitnessEmit(szLine);
}

static void JKWitnessEmitNetLine(const char *pszSuffix)
{
	char szLine[640];
#if JK_WITNESS_NET
	/* M5B14 (JK-D3): bind= tells the truth about the bind
	 * state — not-attempted (no socket yet, e.g. the line
	 * after a socket() failure), ok, or failed with the
	 * measured errno (normalised + raw, the NETERR
	 * discipline). M5B13 printed the initial boolean as
	 * bind=failed even when no bind had been tried. */
	char szBind[64];
	if (jkWitBound)
	{
		snprintf(szBind, sizeof(szBind), "ok");
	}
	else if (jkWitBindState == 2)
	{
		const int iErr = JKWitnessErrnoNorm(jkWitBindErrRaw);
		snprintf(szBind, sizeof(szBind), "failed errno=%d (%s) raw=%d",
			iErr, JKWitnessErrnoName(iErr), jkWitBindErrRaw);
	}
	else
	{
		snprintf(szBind, sizeof(szBind), "not-attempted");
	}
	snprintf(szLine, sizeof(szLine), "%s W31NET stream=%s target=%s socInit=%s bind=%s beacon=%s%s",
		jkWitTag, jkWitNetUp ? "on" : "off", jkWitLiveText,
		jkWitSocUp ? "ok" : "failed-or-unowned",
		szBind,
		jkWitBeaconAdopted ? "adopted" : "awaiting",
		pszSuffix ? pszSuffix : "");
#else
	snprintf(szLine, sizeof(szLine), "%s W31NET stream=off (JK_WITNESS_NET=0 build gate)", jkWitTag);
	(void)pszSuffix;
#endif
	JKWitnessEmit(szLine);
}

/* ------------------------------------------------------------------ */
/* Core probe fallback (Sam's shape): only used if the boot */
/* census in main.cpp somehow has no grant recorded when    */
/* the witness inits.                                       */
/* ------------------------------------------------------------------ */

static volatile int jkWitProbeRan = 0;
static u8           jkWitProbeStack[0x1000] __attribute__((aligned(8)));

static void JKWitnessProbeFn(u32)
{
	jkWitProbeRan = 1;
}

static int JKWitnessProbeCore(int iCore)
{
	jkWitProbeRan = 0;
	s32 iPrio = 0x30;
	svcGetThreadPriority(&iPrio, CUR_THREAD_HANDLE);
	Handle h = 0;
	const Result rc = svcCreateThread(&h, JKWitnessProbeFn, 0,
		(u32 *)(jkWitProbeStack + sizeof(jkWitProbeStack)), iPrio, iCore);
	if (rc != 0 || !h)
	{
		return 0;
	}
	svcWaitSynchronization(h, 200000000LL);	/* 200 ms is generous for one store */
	svcCloseHandle(h);
	return jkWitProbeRan != 0;
}

/* ------------------------------------------------------------------ */
/* The sampler thread.                                      */
/* ------------------------------------------------------------------ */

static Thread         jkWitThread = NULL;
static volatile int   jkWitStop = 0;

static void JKWitnessSamplerFn(void *)
{
	char szLine[640];
#if JK_WITNESS_NET
	/* M5B13: attempt 1 of the retry ladder (see the file
	 * header). A failed attempt has already emitted its
	 * W31NETERR line(s); the ladder continues in the loop. */
	JKWitnessNetTry();
#endif
	/* HEAD: the first line on both channels — the receiver
	 * keys the session on the tag. */
	JKWitnessEmitHead();
	JKWitnessEmitNetLine(NULL);

	int iSinceBeat = 0;
	int iWakesSinceTry = 0;	/* M5B13: the retry ladder's cadence counter */
	int iWakesSinceBindTry = 0;	/* M5B14: the bind ladder's cadence counter */
	int iRingDumpedFor = -1;	/* engframes value the ring was dumped for */
	/* M5B14 W31LIVE: the previous sample's raw counters —
	 * the MOVE discriminator compares against these. */
	int iPrevEngFrames = 0, iPrevFrames = 0, iPrevDraws = 0;
	for (;;)
	{
		if (jkWitStop)
		{
			break;
		}
		svcSleepThread(250000000LL);	/* 250 ms */
		if (jkWitStop)
		{
			break;
		}
		const unsigned int uiNow = (unsigned int)osGetTime();
#if JK_WITNESS_NET
		/* M5B13 net maintenance, EVERY wake and BEFORE the
		 * emission policy below (whose heartbeat cadence
		 * would otherwise starve it): while the stream is
		 * down, one ladder attempt per 20 wakes (5 s) — on
		 * recovery the stream re-announces itself; while
		 * it is up, the beacon drain + staleness revert. */
		if (!jkWitNetUp)
		{
			if (++iWakesSinceTry >= 20)
			{
				iWakesSinceTry = 0;
				if (JKWitnessNetTry())
				{
					char szSuffix[64];
					snprintf(szSuffix, sizeof(szSuffix), " (recovered, attempt %d)", jkWitAttempts);
					JKWitnessEmitHead();
					JKWitnessEmitNetLine(szSuffix);
				}
			}
		}
		else
		{
			/* M5B14 bind ladder (JK-D2): stream up but the
			 * bind failed — retry the bind on the SAME
			 * socket at the ladder cadence (20 wakes,
			 * 5 s) until it lands; the working stream is
			 * never torn down for it. Recovery re-announces
			 * the W31NET line (now reading bind=ok). */
			if (!jkWitBound && ++iWakesSinceBindTry >= 20)
			{
				iWakesSinceBindTry = 0;
				JKWitnessTryBind();
				if (jkWitBound)
				{
					char szSuffix[64];
					snprintf(szSuffix, sizeof(szSuffix), " (bind recovered, try %d)", jkWitBindTries + 1);
					JKWitnessEmitNetLine(szSuffix);
				}
			}
			JKWitnessBeaconPoll(uiNow);
		}
#endif
		const int iEngDwell = (int)(uiNow - jkWitCell.uiEngT);
		const int iDwell = (int)(uiNow - jkWitCell.uiT);
		const int bParked = iEngDwell >= 1000;
		iSinceBeat++;
		if (!bParked && iSinceBeat < 20)
		{
			continue;	/* flowing: heartbeat cadence only */
		}
		iSinceBeat = 0;

		unsigned uiStaged = 0, uiRingOff = 0, uiGxQ = 0, uiGxQMax = 0, uiFlushes = 0;
		jkaGLDebugWitnessRing(&uiStaged, &uiRingOff, &uiGxQ, &uiGxQMax, &uiFlushes);
		const int iFrames = (int)jkaGL_PlatformFrameCount();
#if JK_WITNESS_NET
		const int iNetSent = jkWitNetSent, iNetFailed = jkWitNetFailed;
		const int iDiscRx = jkWitDiscRx;
#else
		const int iNetSent = 0, iNetFailed = 0;
		const int iDiscRx = 0;
#endif
		snprintf(szLine, sizeof(szLine),
			"%s W31 t=%llu seq=%u wp=%s(%d) dwell=%d engwp=%s(%d) engdwell=%d engframes=%d frames=%d draws=%d staged=%u gxsub=%u ringoff=%u cmdbuf=%u trace=%d gxq=%u/%u net=%d/%d discrx=%d",
			jkWitTag, (unsigned long long)osGetTime(), jkWitCell.uiSeq,
			JK_WP_Name(jkWitCell.iWP), (int)jkWitCell.iWP, iDwell,
			JK_WP_Name(jkWitCell.iEngWP), (int)jkWitCell.iEngWP, iEngDwell,
			(int)jkWitCell.iEngFrames, iFrames, (int)jkWitCell.iSubmits,
			uiStaged, uiFlushes, uiRingOff, 0u, 0, uiGxQ, uiGxQMax,
			iNetSent, iNetFailed, iDiscRx);
		JKWitnessEmit(szLine);

		/* M5B14 class-81 independent heartbeat (Sam B33's
		 * W31LIVE shape): emitted paired with EVERY W31
		 * sample — the sampler's own cadence, regardless
		 * of engine stamps — and carrying the raw counters
		 * the discriminator read, so the label never has
		 * to be taken on faith. Precedence is Sam's:
		 * FLOW (stamps fresh) > LOAD (a load bracket is
		 * open — ground truth, not inference) > MOVE (raw
		 * counters moved since the last sample) > STILL
		 * (the only reading allowed to mean "frozen", and
		 * it now needs both views to agree). */
		{
			const char *pszLive;
			if (iEngDwell < 1000)
			{
				pszLive = "FLOW";
			}
			else if (jkWitLoadDepth > 0)
			{
				pszLive = "LOAD";
			}
			else if ((int)jkWitCell.iEngFrames != iPrevEngFrames
				|| iFrames != iPrevFrames
				|| (int)jkWitCell.iSubmits != iPrevDraws)
			{
				pszLive = "MOVE";
			}
			else
			{
				pszLive = "STILL";
			}
			snprintf(szLine, sizeof(szLine),
				"%s W31LIVE t=%llu live=%s bracket=%d loaddur=%d engframes=%d frames=%d draws=%d seq=%u discrx=%d",
				jkWitTag, (unsigned long long)osGetTime(), pszLive,
				(int)jkWitLoadDepth,
				jkWitLoadDepth > 0 ? (int)(uiNow - jkWitLoadStartMs) : 0,
				(int)jkWitCell.iEngFrames, iFrames, (int)jkWitCell.iSubmits,
				jkWitCell.uiSeq, iDiscRx);
			JKWitnessEmit(szLine);
			iPrevEngFrames = (int)jkWitCell.iEngFrames;
			iPrevFrames = iFrames;
			iPrevDraws = (int)jkWitCell.iSubmits;
		}

		/* Ring dump: once per park episode, at >= 2 s of
		 * engine dwell, keyed to the frozen engframes value
		 * so a recovered engine re-arms it. */
		if (iEngDwell >= 2000 && iRingDumpedFor != (int)jkWitCell.iEngFrames)
		{
			iRingDumpedFor = (int)jkWitCell.iEngFrames;
			const unsigned int uiHead = jkWitCell.uiRingHead;
			for (unsigned int i = 0; i < JK_WITNESS_RING; i++)
			{
				const JKWitnessRingEnt *pEnt = (const JKWitnessRingEnt *)&jkWitCell.aRing[(uiHead + i) % JK_WITNESS_RING];
				if (!pEnt->uiSeq)
				{
					continue;
				}
				snprintf(szLine, sizeof(szLine), "%s W31RING seq=%u wp=%s(%d) t=%u engframes=%d draws=%d",
					jkWitTag, pEnt->uiSeq, JK_WP_Name(pEnt->iWP), (int)pEnt->iWP,
					pEnt->uiT, (int)pEnt->iEngFrames, (int)pEnt->iDraws);
				JKWitnessEmit(szLine);
			}
		}
		if (!bParked)
		{
			iRingDumpedFor = -1;
		}
	}

	/* END: emitted from the sampler's own exit so the line
	 * is ordered after every sample. */
#if JK_WITNESS_NET
	snprintf(szLine, sizeof(szLine), "%s W31END t=%llu seq=%u net=%d/%d discrx=%d",
		jkWitTag, (unsigned long long)osGetTime(), jkWitCell.uiSeq,
		(int)jkWitNetSent, (int)jkWitNetFailed, (int)jkWitDiscRx);
#else
	snprintf(szLine, sizeof(szLine), "%s W31END t=%llu seq=%u net=0/0 discrx=0",
		jkWitTag, (unsigned long long)osGetTime(), jkWitCell.uiSeq);
#endif
	JKWitnessEmit(szLine);
#if JK_WITNESS_NET
	JKWitnessNetDown();
#endif
	if (jkWitFile)
	{
		fclose(jkWitFile);
		jkWitFile = NULL;
	}
}

/* ------------------------------------------------------------------ */
/* Entry points.                                            */
/* ------------------------------------------------------------------ */

extern "C" void JKWitnessInit(void)
{
	if (jkWitThread)
	{
		return;	/* idempotent */
	}
	/* Tag from the single source: the digits after the last
	 * 'B' in the build tag ("M5B16" -> "JK/15"; a gate twin
	 * "M5B16G" parses the same 15). */
	{
		const char *pszB = strrchr(g_m4BuildTag, 'B');
		const int iNum = pszB ? atoi(pszB + 1) : 0;
		snprintf(jkWitTag, sizeof(jkWitTag), "JK/%d", iNum);
		snprintf(jkWitFilePath, sizeof(jkWitFilePath), "sdmc:/jka/%s-witness.log", g_m4BuildTag);
		for (char *p = jkWitFilePath + 9; *p; p++)
		{
			*p = (char)tolower((unsigned char)*p);
		}
	}
	memset((void *)&jkWitCell, 0, sizeof(jkWitCell));
	jkWitCell.uiEngT = (unsigned int)osGetTime();
	jkWitCell.uiT = jkWitCell.uiEngT;

	jkWitFile = fopen(jkWitFilePath, "wt");
	/* JK M5B37 LOGQUIET: a 32 KiB buffer, flushed every 3 s (JKWitnessEmit). */
	if (jkWitFile)
	{
		static char s_witBuf[32 * 1024];
		setvbuf(jkWitFile, s_witBuf, _IOFBF, sizeof(s_witBuf));
	}

#if defined(JK_GATE_WITNESS_ERRNO) && JK_WITNESS_NET
	/* M5B14 gate-only synthetic-capture test
	 * (neterr-errno-research.md §7): Azahar cannot
	 * reproduce the calico negative-errno failure (its
	 * socket() succeeds), so three synthetic captures —
	 * -11 (table-band would-block), +13 (positive
	 * discipline), -20013 (deep service band) — are fed
	 * through the REAL capture helper + formatter here,
	 * before the sampler starts (file channel only; the
	 * stream is not up yet). The gate greps the witness
	 * file for errno=11 raw=-11 / errno=13 raw=13 /
	 * soc-internal raw=-20013; the PASS/FAIL line below
	 * verifies the normalisation + parenthetical mapping
	 * in-process. NEVER defined in ship builds. */
	JKWitnessNetErrErrno("errtest", -11);
	JKWitnessNetErrErrno("errtest", 13);
	JKWitnessNetErrErrno("errtest", -20013);
	{
		const int bPass =
			JKWitnessErrnoNorm(-11) == 11
			&& JKWitnessErrnoNorm(13) == 13
			&& JKWitnessErrnoNorm(-20013) == 20013
			&& strcmp(JKWitnessErrnoName(11), "soc-internal") != 0
			&& strcmp(JKWitnessErrnoName(13), "soc-internal") != 0
			&& strcmp(JKWitnessErrnoName(20013), "soc-internal") == 0;
		char szLine[640];
		snprintf(szLine, sizeof(szLine), "%s W31ERRTEST result=%s cases=raw-11,raw+13,raw-20013 (gate-only JK_GATE_WITNESS_ERRNO)",
			jkWitTag, bPass ? "PASS" : "FAIL");
		JKWitnessEmit(szLine);
		HLog("M5B19 WITNESSERRTEST %s", bPass ? "PASS" : "FAIL");
	}
#endif

	/* Core: the boot census first (probe-verified at boot),
	 * own probe as the fallback, ideal core last. */
	int iCore = -2;
	if (g_jkCoreGranted[2] > 0)
	{
		iCore = 2;
	}
	else if (g_jkCoreGranted[1] > 0)
	{
		iCore = 1;
	}
	else if (JKWitnessProbeCore(2))
	{
		iCore = 2;
	}
	else if (JKWitnessProbeCore(1))
	{
		iCore = 1;
	}
	jkWitCore = iCore;

	s32 iPrio = 0x30;
	svcGetThreadPriority(&iPrio, CUR_THREAD_HANDLE);
	jkWitStop = 0;
	jkWitLive = 1;	/* stamps land from here; the sampler's first tick is <= 250 ms out */
	jkWitThread = threadCreate(JKWitnessSamplerFn, NULL, 256 * 1024, iPrio, iCore, false);
	if (!jkWitThread)
	{
		jkWitLive = 0;
		HLog("M5B19 WITNESS sampler threadCreate failed (core=%d) - witness dark this run", iCore);
		if (jkWitFile)
		{
			fclose(jkWitFile);
			jkWitFile = NULL;
		}
		return;
	}
	HLog("M5B19 WITNESS live tag=%s core=%d file=%s", jkWitTag, iCore, jkWitFilePath);
}

/* M5B14: stream-live accessor for the bottom-screen UI's
 * witness dot (bottom-ui A1). Returns the module's own
 * reported state — the same jkWitNetUp the W31NET line
 * prints as stream=on/off. Read-only, no side effects;
 * the UI crossing happens in the frame-loop poll in
 * client code, never from the sampler thread. */
extern "C" int JKWitnessStreamLive(void)
{
#if JK_WITNESS_NET
	return jkWitNetUp ? 1 : 0;
#else
	return 0;
#endif
}

extern "C" void JKWitnessShutdown(void)
{
	if (!jkWitThread)
	{
		return;
	}
	jkWitStop = 1;
	/* M5B14 exit funnel change 4 (exit-funnel-final.md §3
	 * item 5; exit-funnel-impl-spec.md change 4): branch
	 * on the join result. On timeout the sampler is still
	 * running, so threadFree would free a live thread —
	 * instead log a W31 line naming the timeout (the
	 * witness file is still open on this path — the
	 * sampler never closed it — so the line goes through
	 * the same emit path, flush-per-line as usual) and
	 * SKIP threadFree; the handle leaks into process exit,
	 * which is already the R2 shape. On the timeout path
	 * there is no W31END (the sampler never broke its
	 * loop); this line is the receipt that says why. On
	 * success, threadFree exactly as before. */
	{
		const Result rcJoin = threadJoin(jkWitThread, 3000000000LL);	/* 3 s: one tick + END emit is far inside this */
		if (rcJoin != 0)
		{
			char szLine[640];
			snprintf(szLine, sizeof(szLine), "%s W31JOINTIMEOUT join=timeout timeout=3s rc=0x%08lx - threadFree skipped (sampler still running; handle leaks to process exit; no W31END this run)",
				jkWitTag, (unsigned long)rcJoin);
			JKWitnessEmit(szLine);
			HLog("M5B19 WITNESS sampler join TIMEOUT rc=0x%08lx - threadFree skipped", (unsigned long)rcJoin);
		}
		else
		{
			threadFree(jkWitThread);
		}
	}
	jkWitThread = NULL;
	jkWitLive = 0;
}

#else /* !JK_WITNESS — the release strip: empty entry points */

extern "C" void JKWitnessStamp(int) {}
extern "C" void JKWitnessInit(void) {}
extern "C" void JKWitnessShutdown(void) {}
extern "C" int JKWitnessStreamLive(void) { return 0; }
extern "C" void JKWitnessLoadBegin(void) {}
extern "C" void JKWitnessLoadEnd(void) {}

#endif /* JK_WITNESS */
