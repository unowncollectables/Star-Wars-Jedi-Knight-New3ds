/* JK M5B49 LASTWORDS + NEWFALLBACK
 *
 * m5b48.log: the game reached yavin1b, played ~12 s, and the console
 * went back to the HOME menu with no Luma crash screen and no error in
 * the log. That shape is a silent process exit: abort() (a failed
 * assert, std::terminate after an uncaught C++ exception such as
 * std::bad_alloc) ends in _exit, which returns to HOME and leaves the
 * last 2 s of the buffered log unwritten. The same log shows main
 * memory exhausted in play (even 32 KB zone requests borrowed the
 * hunk), and C++ "new" (Ghoul2 and ICARUS containers, used by
 * cutscene scripts and NPC spawns) does NOT go through the zone's
 * recovery chain: a failed new throws, nothing catches it, the game
 * exits.
 *
 * Two parts:
 *  1. NEWFALLBACK: global operator new/delete. new tries malloc first
 *     (unchanged fast path). If malloc fails it asks the zone for the
 *     block (TAG_NEWDEL), so the zone's own recovery runs: borrow idle
 *     arena space, drop cached sounds, the linear last resort. Only
 *     the engine client thread takes that route (the zone is not
 *     thread safe); other threads try linear memory. A zone-served
 *     block carries a marker word just before the pointer, a value a
 *     libc chunk header can never hold (it would be a >1 GB size), so
 *     delete can tell the two apart.
 *  2. LASTWORDS: before any silent exit (abort, terminate, exit) write
 *     one line naming it and flush the log, so the next log says why.
 */
#include <3ds.h>
#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include <string.h>
#include <signal.h>
#include <new>
#include <exception>

#include "harness_log.h"

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"

/* ------------------------------------------------------------------ */
/* client thread identity                                              */
/* ------------------------------------------------------------------ */
static volatile u32 s_jkClientThreadId = 0;

extern "C" void JK_LastWords_MarkClientThread(void)
{
	u32 id = 0;
	svcGetThreadId(&id, CUR_THREAD_HANDLE);
	s_jkClientThreadId = id;
}

static int JK_OnClientThread(void)
{
	u32 id = 0;
	if (!s_jkClientThreadId) return 0;
	svcGetThreadId(&id, CUR_THREAD_HANDLE);
	return id == s_jkClientThreadId;
}

/* ------------------------------------------------------------------ */
/* NEWFALLBACK                                                         */
/* ------------------------------------------------------------------ */
#define JK_NEW_ZONE_MARK   0xFA11BAC5u	/* zone-served new block */
#define JK_NEW_LIN_MARK    0xFA11BAC6u	/* linear-served new block */
#define JK_NEW_HDR         8u		/* keeps 8-byte alignment */

static void JK_DrainDeferred(void);
void JK_ZoneSoftBegin(void);	/* z_memman_pc.cpp (M5B42) */
void JK_ZoneSoftEnd(void);
static volatile int s_jkNewInFallback = 0;
static unsigned s_jkNewZoneServes = 0, s_jkNewLinServes = 0, s_jkNewFails = 0;
static unsigned s_jkNewZoneBytes = 0, s_jkNewLinBytes = 0;

extern u32 __ctru_linear_heap;
extern u32 __ctru_linear_heap_size;

static void *JK_NewFallback(size_t n)
{
	unsigned char *raw = NULL;
	u32 mark = 0;
	if (n > 0x7FFFFFF0u - JK_NEW_HDR) return NULL;

	if (JK_OnClientThread() && !s_jkNewInFallback)
	{
		JK_DrainDeferred();
		s_jkNewInFallback = 1;
		JK_ZoneSoftBegin();	/* a zone miss returns NULL here, so linear memory still gets a try */
		raw = (unsigned char *)Z_Malloc((int)(n + JK_NEW_HDR), TAG_NEWDEL, qfalse);
		JK_ZoneSoftEnd();
		s_jkNewInFallback = 0;
		if (raw) { mark = JK_NEW_ZONE_MARK; s_jkNewZoneServes++; s_jkNewZoneBytes += (unsigned)n; }
	}
	if (!raw && JK_OnClientThread())
	{
		/* Client thread only: libctru's linear allocator has no lock and
		 * the GL layer uses it from this thread. Keep 1 MiB of linear
		 * memory for the GPU's own needs. */
		if (linearSpaceFree() >= n + JK_NEW_HDR + (1u << 20))
			raw = (unsigned char *)linearAlloc(n + JK_NEW_HDR);
		if (raw) { mark = JK_NEW_LIN_MARK; s_jkNewLinServes++; s_jkNewLinBytes += (unsigned)n; }
	}
	if (!raw) { s_jkNewFails++; return NULL; }
	((u32 *)raw)[1] = mark;
	if (s_jkNewZoneServes + s_jkNewLinServes <= 16 || ((s_jkNewZoneServes + s_jkNewLinServes) & 63) == 0)
		HLog("M5B49 NEWFALLBACK served %u bytes from %s (zone serves=%u bytes=%u, linear serves=%u bytes=%u)",
			 (unsigned)n, mark == JK_NEW_ZONE_MARK ? "the zone" : "linear memory",
			 s_jkNewZoneServes, s_jkNewZoneBytes, s_jkNewLinServes, s_jkNewLinBytes);
	return raw + JK_NEW_HDR;
}

static void *JK_NewCore(size_t n)
{
	void *p;
	if (n == 0) n = 1;
	p = malloc(n);
	if (p) return p;
	return JK_NewFallback(n);
}

/* A fallback block deleted on another thread is handed to the client
 * thread, because neither the zone nor the linear allocator is thread
 * safe. The client thread frees them at its next allocation call or at
 * the 10 s census. If the list is ever full the block is kept (a small
 * leak, logged) rather than freed unsafely. */
#define JK_DEFER_MAX 64
static LightLock s_jkDeferLock;
static volatile int s_jkDeferInit = 0;
static void *s_jkDefer[JK_DEFER_MAX];
static int s_jkDeferCount = 0;
static unsigned s_jkDeferLeaks = 0;

static void JK_DeferInit(void)
{
	if (!s_jkDeferInit) { LightLock_Init(&s_jkDeferLock); s_jkDeferInit = 1; }
}

static void JK_FreeFallbackBlock(void *p)
{
	u32 mark = ((u32 *)p)[-1];
	((u32 *)p)[-1] = 0;
	if (mark == JK_NEW_ZONE_MARK) Z_Free((unsigned char *)p - JK_NEW_HDR);
	else linearFree((unsigned char *)p - JK_NEW_HDR);
}

static void JK_DrainDeferred(void)
{
	void *batch[JK_DEFER_MAX];
	int n = 0;
	if (!s_jkDeferInit || !s_jkDeferCount) return;
	LightLock_Lock(&s_jkDeferLock);
	n = s_jkDeferCount;
	memcpy(batch, s_jkDefer, n * sizeof(void *));
	s_jkDeferCount = 0;
	LightLock_Unlock(&s_jkDeferLock);
	for (int i = 0; i < n; i++) JK_FreeFallbackBlock(batch[i]);
}

static void JK_DeleteCore(void *p)
{
	if (!p) return;
	u32 mark = ((u32 *)p)[-1];
	if ((mark == JK_NEW_ZONE_MARK || mark == JK_NEW_LIN_MARK) && !JK_OnClientThread())
	{
		LightLock_Lock(&s_jkDeferLock);
		if (s_jkDeferCount < JK_DEFER_MAX) s_jkDefer[s_jkDeferCount++] = p;
		else s_jkDeferLeaks++;
		LightLock_Unlock(&s_jkDeferLock);
		return;
	}
	if (mark == JK_NEW_ZONE_MARK || mark == JK_NEW_LIN_MARK) JK_DrainDeferred();
	if (mark == JK_NEW_ZONE_MARK)
	{
		((u32 *)p)[-1] = 0;
		Z_Free((unsigned char *)p - JK_NEW_HDR);
		return;
	}
	if (mark == JK_NEW_LIN_MARK)
	{
		((u32 *)p)[-1] = 0;
		linearFree((unsigned char *)p - JK_NEW_HDR);
		return;
	}
	free(p);
}

static void JK_NewOutOfMemory(size_t n)
{
	char line[200];
	snprintf(line, sizeof(line), "M5B49 FATAL C++ allocation of %u bytes failed in main memory, the zone and linear memory (zone serves=%u linear serves=%u)",
			 (unsigned)n, s_jkNewZoneServes, s_jkNewLinServes);
	HLogLastWords(line);
}

void *operator new(size_t n)
{
	void *p = JK_NewCore(n);
	if (!p) { JK_NewOutOfMemory(n); throw std::bad_alloc(); }
	return p;
}
void *operator new[](size_t n)
{
	void *p = JK_NewCore(n);
	if (!p) { JK_NewOutOfMemory(n); throw std::bad_alloc(); }
	return p;
}
void *operator new(size_t n, const std::nothrow_t &) noexcept { return JK_NewCore(n); }
void *operator new[](size_t n, const std::nothrow_t &) noexcept { return JK_NewCore(n); }
void operator delete(void *p) noexcept { JK_DeleteCore(p); }
void operator delete[](void *p) noexcept { JK_DeleteCore(p); }
void operator delete(void *p, size_t) noexcept { JK_DeleteCore(p); }
void operator delete[](void *p, size_t) noexcept { JK_DeleteCore(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { JK_DeleteCore(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { JK_DeleteCore(p); }

/* ------------------------------------------------------------------ */
/* LASTWORDS                                                           */
/* ------------------------------------------------------------------ */
static volatile int s_jkLastWordsDone = 0;

static void JK_LastWords(const char *what)
{
	char line[320];
	if (s_jkLastWordsDone) return;
	s_jkLastWordsDone = 1;
	/* no mallinfo here: it takes the malloc lock, which the dying thread
	 * may hold */
	snprintf(line, sizeof(line), "M5B49 EXIT %s (linear free=%u, new fallback zone=%u linear=%u fails=%u)",
			 what, (unsigned)linearSpaceFree(), s_jkNewZoneServes, s_jkNewLinServes, s_jkNewFails);
	HLogLastWords(line);
}

static void JK_OnAbortSignal(int sig)
{
	(void)sig;
	JK_LastWords("abort() - a failed check or an uncaught error ended the game");
}

static void JK_OnTerminate(void)
{
	const char *kind = "an uncaught C++ exception";
	try {
		std::exception_ptr ep = std::current_exception();
		if (ep) std::rethrow_exception(ep);
	} catch (const std::bad_alloc &) {
		kind = "an uncaught C++ out-of-memory (std::bad_alloc)";
	} catch (const std::exception &e) {
		static char buf[160];
		snprintf(buf, sizeof(buf), "an uncaught C++ exception: %s", e.what());
		kind = buf;
	} catch (...) {
	}
	JK_LastWords(kind);
	abort();
}

static void JK_OnExit(void)
{
	JK_LastWords("exit() called");
}

extern "C" void JK_LastWords_Install(void)
{
	JK_DeferInit();
	signal(SIGABRT, JK_OnAbortSignal);
	std::set_terminate(JK_OnTerminate);
	atexit(JK_OnExit);
	HLog("M5B49 LASTWORDS installed (abort, terminate and exit write a final line); NEWFALLBACK on for C++ allocations");
}

/* Called from a periodic in-game census to keep the counters visible. */
extern "C" void JK_LastWords_Census(const char *when)
{
	JK_DrainDeferred();
	struct mallinfo mi = mallinfo();
	HLog("M5B49 MEM %s: libc free=%u in-use=%u, linear free=%u, new fallback zone=%u (%u B) linear=%u (%u B) fails=%u deferleaks=%u",
		 when, (unsigned)mi.fordblks, (unsigned)mi.uordblks, (unsigned)linearSpaceFree(),
		 s_jkNewZoneServes, s_jkNewZoneBytes, s_jkNewLinServes, s_jkNewLinBytes, s_jkNewFails, s_jkDeferLeaks);
}
