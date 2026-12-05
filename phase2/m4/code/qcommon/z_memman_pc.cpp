/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// Created 2/3/03 by Brian Osman - split Zone code from common.cpp

#include "q_shared.h"
#include "qcommon.h"

#ifdef DEBUG_ZONE_ALLOCS
#include "sstring.h"
int giZoneSnaphotNum=0;
#define DEBUG_ZONE_ALLOC_OPTIONAL_LABEL_SIZE 256
typedef sstring<DEBUG_ZONE_ALLOC_OPTIONAL_LABEL_SIZE> sDebugString_t;
#endif

static void Z_Details_f(void);

// define a string table of all mem tags...
//
#ifdef TAGDEF	// itu?
#undef TAGDEF
#endif
#define TAGDEF(blah) #blah
static const char *psTagStrings[TAG_COUNT+1]=	// +1 because TAG_COUNT will itself become a string here. Oh well.
{
	#include "tags.h"
};

// This handles zone memory allocation.
// It is a wrapper around malloc with a tag id and a magic number at the start

#define ZONE_MAGIC			0x21436587

// if you change ANYTHING in this structure, be sure to update the tables below using DEF_STATIC...
//
typedef struct zoneHeader_s
{
		int					iMagic;
		memtag_t			eTag;
		int					iSize;
struct	zoneHeader_s		*pNext;
struct	zoneHeader_s		*pPrev;

#ifdef DEBUG_ZONE_ALLOCS
		char				sSrcFileBaseName[MAX_QPATH];
		int					iSrcFileLineNum;
		char				sOptionalLabel[DEBUG_ZONE_ALLOC_OPTIONAL_LABEL_SIZE];
		int					iSnapshotNumber;
#endif

} zoneHeader_t;

typedef struct
{
	int iMagic;

} zoneTail_t;

static inline zoneTail_t *ZoneTailFromHeader(zoneHeader_t *pHeader)
{
	return (zoneTail_t*) ( (char*)pHeader + sizeof(*pHeader) + pHeader->iSize );
}

#ifdef DETAILED_ZONE_DEBUG_CODE
std::map <void*,int> mapAllocatedZones;
#endif


typedef struct zoneStats_s
{
	int		iCount;
	int		iCurrent;
	int		iPeak;

	// I'm keeping these updated on the fly, since it's quicker for cache-pool
	//	purposes rather than recalculating each time...
	//
	int		iSizesPerTag [TAG_COUNT];
	int		iCountsPerTag[TAG_COUNT];

} zoneStats_t;

typedef struct zone_s
{
	zoneStats_t				Stats;
	zoneHeader_t			Header;
} zone_t;

cvar_t	*com_validateZone;

zone_t	TheZone = {};

#include <malloc.h>	/* JK M5 rung 2: mallinfo() at the Z_Malloc failure branch */

/* ------------------------------------------------------------------
 * JK M5 rung 1 — TAG_TEMP_WORKSPACE arena (vendored-file change;
 * this file is a JK-tree vendored copy of upstream z_memman_pc.cpp
 * for exactly this fix, in the cl_cgame.cpp/common.cpp pattern).
 *
 * The conviction (m5-1-impl.md, Gate 1 follow-up): with the JPEG
 * enum-ABI fixed, academy5's load still died on a legitimate
 * 4 MiB TAG_TEMP_WORKSPACE request (a 1024x1024 decode buffer —
 * the buffer IS the image, it escapes as *pic) with the libc heap
 * at arena=92.3 MiB, 70.0 MiB in use, 22.4 MiB free in 8,943
 * blocks (mallinfo at failure): the image-decode traffic (every
 * JPG/TGA decode allocates w*h*4, uploads, frees) churns the one
 * shared arena against the permanent zone/GL allocations until
 * no contiguous 4 MiB exists anywhere. Raising the heap did not
 * help (96 -> 112 MiB, same failure) — the disease is interleave
 * fragmentation, not size.
 *
 * The fix segregates the churn: TAG_TEMP_WORKSPACE allocations
 * (renderer transients only — the image loaders, the resample
 * temp, screenshot/fog/stencil scratch; audited: no long-lived
 * holders, no Z_TagFree(TAG_TEMP_WORKSPACE) call sites) are
 * served from a dedicated 16 MiB arena carved from ONE malloc,
 * with its own address-ordered free list and coalescing. Blocks
 * keep the exact zoneHeader_t/zoneTail_t layout and join the
 * zone list/statistics through the unmodified Z_Malloc tail, so
 * Z_Validate, Z_Details_f and the tag accounting stay truthful;
 * Zone_FreeBlock routes by pointer range. If the arena cannot
 * serve a request (or its backing malloc failed), Z_Malloc falls
 * through to the original libc path with its freeup retries —
 * behaviour is then exactly upstream's.
 *
 * Block geometry: the arena works in totals of
 * sizeof(zoneHeader_t)+iSize+sizeof(zoneTail_t), rounded up to 8.
 * Z_Malloc stamps iSize with the requested payload afterwards;
 * an arena block's carved size can therefore exceed its stamped
 * size by <8 bytes (rounding) or, when a remainder too small to
 * hold a free block (< header+tail) is absorbed, by <32 bytes.
 * Those slivers are stranded inside the arena (never reused,
 * never corrupting: free-list neighbours are located by their
 * own header addresses, and coalescing is best-effort) — a
 * bounded, accounted imperfection, accepted in the design.
 * ------------------------------------------------------------------ */
// JK M5 rung 2 resize: 16 MiB -> 8 MiB. The 16 MiB figure was
// set in rung 1 when a 16 MiB JPEG decode was believed real;
// that request was the libjpeg enum-ABI phantom (the decoder
// upscaled 2x). The real worst decode is 4 MiB, and the arena's
// measured peak payload across two full academy5 loads (diag +
// twin gates) is 4,194,304 bytes both times. 8 MiB keeps ~2x
// headroom over the proven peak, and the 8 MiB returned to the
// main heap is the margin the PNG arena's carve consumed (the
// twin gate died on a 924,207 B TAG_FILESYS alloc with the
// main heap at uordblks 97,084,688 / fordblks 3,533,552).
// Oversize requests still fall back to the libc path, logged.
// JK M5B5 resize: 8 MiB -> 6 MiB (both arenas). The freed 4 MiB
// partly funds the TAG_FILESYS arena below; the M5B5 funding
// note at jkArenaFilesystem carries the arithmetic. 6 MiB is
// 1.43x the workspace arena's proven peak payload (4,194,304 B,
// two full loads) and 1.43x the PNG census worst decode
// (4,194,304 B + its row-pointer array); the PNG arena's
// hardware peak to date is 2,099,200 B (M5B4). Oversize
// requests still fall back to the libc path, logged.
#define JK_TEMP_ARENA_BYTES	(6 * 1024 * 1024)
#define JK_PNG_ARENA_BYTES	(6 * 1024 * 1024)
#define JK_TEMP_FREE_MAGIC	INT_ID('T','F','R','E')

/* JK M5 rung 2 — the rung-1 arena mechanism generalised to a
 * per-tag arena struct, and a second arena for TAG_TEMP_PNG.
 *
 * Why PNG gets one (hardware-verdict-m5-1.md section 3): the M5B1
 * hardware run reached CA_ACTIVE and then died in-game on a
 * 262,144-byte TAG_TEMP_PNG request (a 256x256-class PNG decode
 * buffer out of LoadPNG) with the zone at 21.35 MB live of a
 * 96 MiB heap — the same interleave-fragmentation disease the
 * workspace arena cured for JPEG, one tag over: every PNG decode
 * allocates w*h*4 from the shared libc heap, hands the buffer to
 * R_CreateImage and frees it, churning against the permanent
 * zone/GL allocations for the whole session. Census of Nate's
 * pk3s (1,134 PNGs): the largest decode in the game is
 * 1024x1024 = 4,194,304 B; 551 files sit in the exact 262,144 B
 * class that failed. PNG temp concurrency is one decode at a
 * time (LoadPNG is synchronous; the decoded buffer + its row
 * array are the only simultaneous holders), so an 8 MiB arena
 * holds the worst-case decode (4 MiB + 8 KiB of row pointers)
 * with 2x headroom. If the arena cannot serve a request, the
 * tag falls through to the libc path exactly as before.
 *
 * The diagnostic configuration (JK_PNG_ARENA_DISABLE, rung-2
 * gate twin only) compiles the PNG routing out so the pre-fix
 * behaviour can be re-convicted under the M5PNG / M5ZMALLINFO
 * instrumentation without the fix in the way; shipping builds
 * never define it.
 *
 * Both arenas share the rung-1 discipline verbatim: one backing
 * malloc, address-ordered coalescing free list, zone header/tail
 * layout, zone-list membership and tag accounting through
 * Z_Malloc's unmodified tail, freeing routed by pointer range.
 * Payload live/peak counters per arena back the M5ZARENA stats
 * lines (Z_Details_f and the Z_Malloc failure branch). */
typedef struct JKArena_s
{
	unsigned char *pBase;
	zoneHeader_t  *pFreeList;	/* address-ordered, via pNext */
	int            bTried;
	int            iBytes;
	memtag_t       eTag;
	const char    *psName;
	int            iLivePayload;
	int            iPeakPayload;
} JKArena_t;

static JKArena_t jkArenaWorkspace = { NULL, NULL, 0, JK_TEMP_ARENA_BYTES, TAG_TEMP_WORKSPACE, "workspace", 0, 0 };
static JKArena_t jkArenaPng       = { NULL, NULL, 0, JK_PNG_ARENA_BYTES,  TAG_TEMP_PNG,       "png",       0, 0 };

/* JK M5B5 — third arena: TAG_FILESYS, for LARGE reads only.
 *
 * Why (hardware-verdict-m5-4.md): the menu-first load — the
 * first load ever driven through character creation — died on
 * an 8,153,501-byte TAG_FILESYS Z_Malloc (FS_ReadFile's len+1
 * for maps/yavin1.bsp, via the renderer's whole-BSP read at
 * tr_bsp.cpp) with 18,154,536 B free in 8,022 heap blocks:
 * interleave fragmentation again, aggravated by ~24 MB of
 * created-character residency (MODEL_GLM/GLA) the old +map
 * path never carried. The rung-2 arenas cured this disease
 * for two tags; FILESYS is the third carrier.
 *
 * ROUTING BAND [1 MiB, 10 MiB): the threshold keeps small
 * FILESYS traffic (the bulk of the tag: configs, shaders,
 * sound metadata) on the zone exactly as before. The band top
 * exists because of the morph pin: RE_RegisterModels reads
 * .glm/.gla via FS_ReadFile and then Z_MorphMallocTags the
 * SAME buffer into the model cache, where it lives for the
 * session — a morphed block cannot move, so anything that can
 * be morphed must not be allowed to pin the arena forever.
 * The one session-lifetime giant, _humanoid.gla at
 * 11,802,400 B, sits above the band and stays on the libc
 * heap, where it provably succeeds early. In-band pins are
 * bounded by the pk3 census: the largest .glm anywhere is
 * 1,436,572 B, and per-level .gla pins on the yavin1 path are
 * _humanoid_yavin1.gla (2,178,412 B) — a realistic worst pin
 * set of ~3.7 MB. Reads at or above the band (taspir2.bsp
 * 18.0 MB, yavin2.bsp 14.5 MB, kor1.bsp 12.6 MB, the 10.0-10.5
 * MB .gla pair) fall back to the libc path, logged per call:
 * those levels remain exposed to the original disease — a
 * documented limit of this rung, named in m5-5-impl.md (the
 * structural follow-on is a streamed renderer BSP read; CM
 * already streams its copy).
 *
 * SIZE: 13 MiB as shipped in M5B5 = the fatal transient
 * (8,153,501 B) + the bounded in-band pin set (~3.7 MB) +
 * ~1.1 MB of slack. .roq cinematics are streamed, never
 * FS_ReadFile'd whole, so the 19 MB video files are not in
 * this class; music .mp3 buffers (<= 4,294,940 B in-band)
 * load after the BSP buffer is freed, so they never contend
 * with it inside the arena.
 *
 * FUNDING (M5B5): the process commit is capped (185,384,960
 * of the 186,646,528 B APPMEMALLOC at M5B4 exit — ~1.3 MiB
 * of headroom), so this arena cannot grow the heap. It is
 * funded by the workspace and PNG arenas shrinking 8 -> 6
 * MiB each (see the resize note at their defines; both keep
 * 1.43x headroom over their proven/census peaks) plus the
 * displacement itself: every in-band FILESYS block the arena
 * serves is a block the fragmented general pool no longer
 * has to find room for. Net backing change +9 MiB; at the
 * M5B4 death workload the general pool keeps ~9 MB of
 * fragments for the remaining transient classes.
 *
 * JK M5B6 RESIZE — 13 MiB -> 5 MiB, and the BSP transient
 * leaves this arena entirely (see the BSP slot below).
 * hardware-verdict-m5-5.md: the M5B5 hardware run died on
 * the SAME 8,153,501 B request, one door later — the arena
 * MISSED it (8,031,646 B live, largest hole 1,048,645 B)
 * and the libc fallback failed identically. The sizing
 * assumption was falsified by the arena's own numbers: the
 * live payload peaked at 9,080,267 B against ~3.7 MB of
 * assumed pins, and the death dump's tag arithmetic names
 * the holders — the FILESYS tag total was only 1,240,174 B
 * while the arena held 8,031,646 B, so >= 6.79 MB of the
 * arena's payload had been MORPHED into MODEL_GLM/MODEL_GLA
 * session pins (FS_ReadFile buffers R_MorphMallocTag keeps
 * for the model cache). A free-list arena cannot defend a
 * one-shot 8 MB transient against 8 MB of its own permanent
 * residents; no size fixes that inside the commit. So the
 * transient gets its own buffer (the slot, below) and this
 * arena keeps the class it is actually good at: in-band
 * pins and mid-size transients, first ~5 MB quarantined,
 * the rest spilling to the libc path exactly as they did
 * in every build up to M5B4 (no pin-specific failure is on
 * record for that route; the fatal requests were the BSP
 * transient and, in one gate run, a 1 MiB menu TGA — both
 * classes now have dedicated cover: the slot, and this
 * arena's first-fit while its pinned total is < 5 MiB).
 * The 8,388,608 B freed here part-funds the slot; the
 * balance comes from the commit-neutral room the M5B5
 * verdict measured (main heap in-use 83,253,944 of its
 * 100,663,296 B declared extent at the death instant).
 *
 * Misses and band fallbacks are logged (M5ZARENA lines).
 * M5B6 item 1: EVERY serve and free through this arena is
 * also logged with the arena's live total and largest hole
 * (see JKArena_Alloc's caller and JKArena_Free), so the
 * next run's occupancy is attributable by size class — the
 * M5B5 holders were unnameable because sub-4 MiB serves
 * were never logged. Volume is bounded by the band itself:
 * only reads >= 1 MiB ever reach this arena. */
#define JK_FS_ARENA_BYTES	(5 * 1024 * 1024)
#define JK_FS_ARENA_MIN		(1 * 1024 * 1024)
#define JK_FS_ARENA_MAX		(10 * 1024 * 1024)
static JKArena_t jkArenaFilesystem = { NULL, NULL, 0, JK_FS_ARENA_BYTES, TAG_FILESYS, "filesystem", 0, 0 };

static int JKTempBlockTotal(const zoneHeader_t *p)
{
	return (int)(sizeof(zoneHeader_t) + p->iSize + sizeof(zoneTail_t));
}

/* Free-list walk shared by JKArena_PrintStats and the M5B6
 * per-serve/per-free accounting lines. Any out-param may be
 * NULL. The lists are short (single digits on every measured
 * path), so calling this per serve/free is cheap. */
static void JKArena_Measure(JKArena_t *a, int *pFree, int *pLargest, int *pBlocks)
{
	int iFree = 0, iLargest = 0, iBlocks = 0;
	if (a->pBase)
	{
		for (zoneHeader_t *p = a->pFreeList; p; p = p->pNext)
		{
			const int iTotal = JKTempBlockTotal(p);
			iFree += iTotal;
			if (iTotal > iLargest) iLargest = iTotal;
			iBlocks++;
		}
	}
	if (pFree) *pFree = iFree;
	if (pLargest) *pLargest = iLargest;
	if (pBlocks) *pBlocks = iBlocks;
}

static JKArena_t *JKArena_FromPtr(const void *p)
{
	JKArena_t *arenas[3] = { &jkArenaWorkspace, &jkArenaPng, &jkArenaFilesystem };
	for (int i = 0; i < 3; i++)
	{
		JKArena_t *a = arenas[i];
		if (a->pBase
			&& (const unsigned char *)p >= a->pBase
			&& (const unsigned char *)p <  a->pBase + a->iBytes)
		{
			return a;
		}
	}
	return NULL;
}

static int JKArena_Init(JKArena_t *a)
{
	if (a->bTried)
	{
		return a->pBase != NULL;
	}
	a->bTried = 1;
	a->pBase = (unsigned char *)malloc(a->iBytes);
	if (!a->pBase)
	{
		/* M5B5 gate finding: a lazy init that fails is silent
		 * from the outside -- every later request just reads as
		 * an "arena miss", indistinguishable from a full arena.
		 * Say which world we're in, once. */
		Com_Printf("M5ZARENA %s arena init FAILED (backing %d bytes) - tag stays on the libc path\n", a->psName, a->iBytes);
		return 0;	/* arena disabled: its tag uses the libc path */
	}
	Com_Printf("M5ZARENA %s arena init OK backing=%d\n", a->psName, a->iBytes);
	zoneHeader_t *p = (zoneHeader_t *)a->pBase;
	p->iMagic = JK_TEMP_FREE_MAGIC;
	p->eTag   = a->eTag;
	p->iSize  = a->iBytes - (int)(sizeof(zoneHeader_t) + sizeof(zoneTail_t));
	p->pNext  = NULL;
	p->pPrev  = NULL;
	a->pFreeList = p;
	return 1;
}

/* Carve iRealSize (already header+payload+tail) out of the arena.
 * Returns a header whose payload the caller (Z_Malloc's shared
 * tail) stamps as usual, or NULL if the arena cannot serve it. */
static zoneHeader_t *JKArena_Alloc(JKArena_t *a, int iSize, int iRealSize, qboolean bZeroit)
{
	if (!JKArena_Init(a))
	{
		return NULL;
	}
	const int iNeed = (iRealSize + 7) & ~7;
	zoneHeader_t **ppLink = &a->pFreeList;
	for (zoneHeader_t *p = a->pFreeList; p; p = p->pNext)
	{
		const int iTotal = JKTempBlockTotal(p);
		if (iTotal >= iNeed)
		{
			const int iRem = iTotal - iNeed;
			if (iRem >= (int)(sizeof(zoneHeader_t) + sizeof(zoneTail_t)))
			{
				/* split: remainder stays a free block at this
				 * position in the address-ordered list */
				zoneHeader_t *pRem = (zoneHeader_t *)((char *)p + iNeed);
				pRem->iMagic = JK_TEMP_FREE_MAGIC;
				pRem->eTag   = a->eTag;
				pRem->iSize  = iRem - (int)(sizeof(zoneHeader_t) + sizeof(zoneTail_t));
				pRem->pNext  = p->pNext;
				pRem->pPrev  = NULL;
				*ppLink = pRem;
				p->iSize = iNeed - (int)(sizeof(zoneHeader_t) + sizeof(zoneTail_t));
			}
			else
			{
				/* absorb the sub-header remainder into this block */
				*ppLink = p->pNext;
			}
			p->pNext = NULL;
			p->pPrev = NULL;
			if (bZeroit)
			{
				memset(&p[1], 0, iSize);
			}
			a->iLivePayload += iSize;
			if (a->iLivePayload > a->iPeakPayload)
			{
				a->iPeakPayload = a->iLivePayload;
			}
			return p;
		}
		ppLink = &p->pNext;
	}
	return NULL;
}

/* Return a block (already unlinked from the zone list and
 * stats-adjusted by Zone_FreeBlock) to its arena's free list,
 * coalescing with physically adjacent free blocks. */
static void JKArena_Free(JKArena_t *a, zoneHeader_t *pMemory)
{
	const int iFreedSize = pMemory->iSize;	/* coalescing below may grow iSize */
	a->iLivePayload -= pMemory->iSize;
	pMemory->iMagic = JK_TEMP_FREE_MAGIC;
	pMemory->eTag   = a->eTag;
	/* insert address-ordered */
	zoneHeader_t *pPrev = NULL;
	zoneHeader_t *pNext = a->pFreeList;
	while (pNext && pNext < pMemory)
	{
		pPrev = pNext;
		pNext = pNext->pNext;
	}
	pMemory->pNext = pNext;
	if (pPrev) pPrev->pNext = pMemory; else a->pFreeList = pMemory;
	/* coalesce with the following block if physically adjacent */
	if (pNext && (zoneHeader_t *)((char *)pMemory + JKTempBlockTotal(pMemory)) == pNext)
	{
		pMemory->iSize += JKTempBlockTotal(pNext);
		pMemory->pNext  = pNext->pNext;
	}
	/* coalesce into the preceding block if physically adjacent */
	if (pPrev && (zoneHeader_t *)((char *)pPrev + JKTempBlockTotal(pPrev)) == pMemory)
	{
		pPrev->iSize += JKTempBlockTotal(pMemory);
		pPrev->pNext  = pMemory->pNext;
	}
	if (a == &jkArenaFilesystem)
	{
		/* JK M5B6 item 1: every filesystem-arena free is
		 * accounted like every serve (see the jkArenaFilesystem
		 * note) — size freed + live total + largest hole, all
		 * sampled after the coalesce. */
		int iLargest;
		JKArena_Measure(a, NULL, &iLargest, NULL);
		Com_Printf("M5ZARENA filesystem free size=%d live=%d largest=%d\n",
			iFreedSize, a->iLivePayload, iLargest);
	}
}

/* JK M5B6 — the BSP slot: the structural fix for the
 * whole-BSP read, scoped by hardware-verdict-m5-5.md §10.
 *
 * The read (files.cpp FS_ReadFile -> rd-vanilla/tr_bsp.cpp's
 * RE_LoadWorldMap_Actual, freed via FS_FreeFile at the end of
 * the same function) is one-shot and transient: the renderer
 * parses the file image into its own zone structures and
 * releases the buffer. M5B4 died on it in the general heap;
 * M5B5 died on it one door later when the FILESYS arena —
 * by then holding >= 6.79 MB of morphed model pins among
 * its 8,031,646 B live payload — had no 8 MB hole left. A
 * shared free-list allocator, however dedicated, reproduces
 * the disease for a request of this shape. So this read no
 * longer goes through ANY allocator: it gets a single
 * contiguous buffer owned solely by that read path.
 *
 * CLAIM DISCIPLINE: the slot is claimed only by the
 * renderer's read, never by size alone. tr_bsp.cpp raises
 * the hint (JK_BSP_HintBegin/End) around its FS_ReadFile
 * call; Z_Malloc's TAG_FILESYS route attempts the slot for
 * a hinted request >= JK_BSP_HINT_MIN and consumes the hint
 * either way. Size-only claiming was rejected on the M5B5
 * evidence: _humanoid.gla (11,802,400 B) is a TAG_FILESYS
 * FS_ReadFile that gets MORPHED into a session pin — a
 * size-claimed slot would be seized at boot and held
 * forever, recreating the failure with the roles swapped.
 * CM's cached disk image (TAG_BSP_DISKIMAGE, cm_load.cpp)
 * is likewise NOT routed here: it is a map-lifetime pin
 * with its own lifetime, and it provably was not resident
 * at either death (no BSP_DISKIMAGE line in the dumps).
 *
 * SIZE: fresh census of every .bsp in Nate's pk3 set
 * (assets0-3.pk3, 57 entries, Dec 5 2026): the largest is
 * maps/taspir2.bsp at 18,006,316 B -> the FS_ReadFile
 * request is 18,006,317 B, 18,006,341 B with header+tail.
 * An 18 MiB slot (18,874,368 B) covers ALL 57 maps — the
 * >= 10 MiB libc fallback the M5B5 impl documented for
 * yavin2/kor1/taspir2 disappears entirely for this path.
 * FUNDING: the slot lives inside the declared 96 MiB main
 * heap like the arenas (the commit structure does not
 * move); it is part-funded by the filesystem arena's
 * 13 -> 5 MiB shrink (8,388,608 B) and the balance by the
 * headroom the M5B5 verdict measured (main heap in-use
 * 83,253,944 B of 100,663,296 B declared at the death
 * instant). The backing is taken eagerly in
 * Com_InitZoneMemory, before the filesystem arena's, while
 * the heap is at its youngest.
 *
 * CONCURRENCY: one map loads at a time, so the slot has
 * exactly one legitimate holder. A second hinted request
 * while the slot is held (or one that cannot fit, or a
 * failed backing) falls back LOUDLY to the pre-M5B6 routes
 * — arena if in band, else the libc loop — never silently.
 * The block the slot returns is an ordinary zone block
 * (header/tail, zone-list membership, tag accounting all
 * via Z_Malloc's shared tail), so Z_Label, Z_Validate and
 * the zone dumps treat it normally; Zone_FreeBlock routes
 * it back here by pointer identity instead of free(). */
#define JK_BSP_SLOT_BYTES	(18 * 1024 * 1024)
#define JK_BSP_HINT_MIN		(256 * 1024)

static unsigned char *jkBspSlotBase = NULL;
static int            jkBspSlotTried = 0;
static zoneHeader_t  *jkBspSlotBlock = NULL;	/* non-NULL while a read holds the slot */
static int            jkBspSlotHint = 0;		/* raised by tr_bsp around its FS_ReadFile */
static int            jkBspServes = 0;
static int            jkBspBusyFallbacks = 0;
static int            jkBspOversizeFallbacks = 0;
static int            jkBspPeakPayload = 0;

/* Called by rd-vanilla/tr_bsp.cpp around its whole-BSP
 * FS_ReadFile: the next TAG_FILESYS Z_Malloc of BSP class
 * is the renderer's read and claims the slot. */
void JK_BSP_HintBegin(void) { jkBspSlotHint = 1; }
void JK_BSP_HintEnd(void)   { jkBspSlotHint = 0; }

static int JKBSPSlot_Init(void)
{
	if (jkBspSlotTried)
	{
		return jkBspSlotBase != NULL;
	}
	jkBspSlotTried = 1;
	jkBspSlotBase = (unsigned char *)malloc(JK_BSP_SLOT_BYTES);
	if (!jkBspSlotBase)
	{
		Com_Printf("M5B6 BSPSLOT init FAILED (backing %d bytes) - renderer BSP reads stay on the arena/libc route\n", JK_BSP_SLOT_BYTES);
		return 0;
	}
	Com_Printf("M5B6 BSPSLOT init OK backing=%d\n", JK_BSP_SLOT_BYTES);
	return 1;
}

/* Carve the slot's single zone block for a hinted BSP read.
 * Returns the header (Z_Malloc's shared tail stamps and
 * links it, exactly like an arena block) or NULL — no
 * backing, busy, or oversize — with the reason logged
 * loudly; the caller then falls through to the pre-M5B6
 * routes. */
static zoneHeader_t *JKBSPSlot_Alloc(int iSize, int iRealSize, qboolean bZeroit)
{
	if (!JKBSPSlot_Init())
	{
		return NULL;
	}
	if (jkBspSlotBlock)
	{
		jkBspBusyFallbacks++;
		Com_Printf("M5B6 BSPSLOT busy fallback size=%d (a BSP read already holds the slot) - arena/libc route\n", iSize);
		return NULL;
	}
	const int iNeed = (iRealSize + 7) & ~7;
	if (iNeed > JK_BSP_SLOT_BYTES)
	{
		jkBspOversizeFallbacks++;
		Com_Printf("M5B6 BSPSLOT oversize fallback size=%d (slot %d) - arena/libc route\n", iSize, JK_BSP_SLOT_BYTES);
		return NULL;
	}
	zoneHeader_t *p = (zoneHeader_t *)jkBspSlotBase;
	p->iSize = iSize;
	p->pNext = NULL;
	p->pPrev = NULL;
	if (bZeroit)
	{
		memset(&p[1], 0, iSize);
	}
	jkBspSlotBlock = p;
	jkBspServes++;
	if (iSize > jkBspPeakPayload)
	{
		jkBspPeakPayload = iSize;
	}
	Com_Printf("M5B6 BSPSLOT serve size=%d (renderer BSP read)\n", iSize);
	return p;
}

static int JKBSPSlot_FromPtr(const void *p)
{
	return jkBspSlotBlock != NULL && p == (const void *)jkBspSlotBlock;
}

static void JKBSPSlot_Release(zoneHeader_t *pMemory)
{
	Com_Printf("M5B6 BSPSLOT release size=%d\n", pMemory->iSize);
	jkBspSlotBlock = NULL;
}

/* One M5ZARENA line per arena: free-list state + payload
 * live/peak. Called from Z_Details_f (so every zone dump —
 * including the watchdog's post-load dump — carries the arena
 * state) and from the Z_Malloc failure branch. M5B6 appends
 * the BSP slot's state line. */
static void JKArena_PrintStats(void)
{
	JKArena_t *arenas[3] = { &jkArenaWorkspace, &jkArenaPng, &jkArenaFilesystem };
	for (int i = 0; i < 3; i++)
	{
		JKArena_t *a = arenas[i];
		if (!a->pBase)
		{
			Com_Printf("M5ZARENA %s size=%d not-initialised livepayload=0 peakpayload=0\n", a->psName, a->iBytes);
			continue;
		}
		int iFree = 0, iLargest = 0, iBlocks = 0;
		JKArena_Measure(a, &iFree, &iLargest, &iBlocks);
		Com_Printf("M5ZARENA %s size=%d free=%d largest=%d freeblocks=%d livepayload=%d peakpayload=%d\n",
			a->psName, a->iBytes, iFree, iLargest, iBlocks, a->iLivePayload, a->iPeakPayload);
	}
	if (!jkBspSlotTried)
	{
		Com_Printf("M5B6 BSPSLOT size=%d not-initialised serves=0 busyfallbacks=0 oversizefallbacks=0 peakpayload=0\n", JK_BSP_SLOT_BYTES);
	}
	else if (!jkBspSlotBase)
	{
		Com_Printf("M5B6 BSPSLOT size=%d init-failed serves=%d busyfallbacks=%d oversizefallbacks=%d peakpayload=%d\n",
			JK_BSP_SLOT_BYTES, jkBspServes, jkBspBusyFallbacks, jkBspOversizeFallbacks, jkBspPeakPayload);
	}
	else
	{
		Com_Printf("M5B6 BSPSLOT size=%d state=%s held=%d serves=%d busyfallbacks=%d oversizefallbacks=%d peakpayload=%d\n",
			JK_BSP_SLOT_BYTES, jkBspSlotBlock ? "held" : "free",
			jkBspSlotBlock ? jkBspSlotBlock->iSize : 0,
			jkBspServes, jkBspBusyFallbacks, jkBspOversizeFallbacks, jkBspPeakPayload);
	}
}



// Scans through the linked list of mallocs and makes sure no data has been overwritten

int Z_Validate(void)
{
	int ret=0;
	if(!com_validateZone || !com_validateZone->integer)
	{
		return ret;
	}

	zoneHeader_t *pMemory = TheZone.Header.pNext;
	while (pMemory)
	{
		#ifdef DETAILED_ZONE_DEBUG_CODE
		// this won't happen here, but wtf?
		int& iAllocCount = mapAllocatedZones[pMemory];
		if (iAllocCount <= 0)
		{
			Com_Error(ERR_FATAL, "Z_Validate(): Bad block allocation count!");
			return ret;
		}
		#endif

		if(pMemory->iMagic != ZONE_MAGIC)
		{
			Com_Error(ERR_FATAL, "Z_Validate(): Corrupt zone header!");
			return ret;
		}

		// this block of code is intended to make sure all of the data is paged in
		if (pMemory->eTag != TAG_IMAGE_T
			&& pMemory->eTag != TAG_MODEL_MD3
			&& pMemory->eTag != TAG_MODEL_GLM
			&& pMemory->eTag != TAG_MODEL_GLA )	//don't bother with disk caches as they've already been hit or will be thrown out next
		{
			unsigned char *memstart = (unsigned char *)pMemory;
			int totalSize = pMemory->iSize;
			while (totalSize > 4096)
			{
				memstart += 4096;
				ret += (int)(*memstart); // this fools the optimizer
				totalSize -= 4096;
			}
		}


		if (ZoneTailFromHeader(pMemory)->iMagic != ZONE_MAGIC)
		{
			Com_Error(ERR_FATAL, "Z_Validate(): Corrupt zone tail!");
			return ret;
		}

		pMemory = pMemory->pNext;
	}
	return ret;
}



// static mem blocks to reduce a lot of small zone overhead
//
#pragma pack(push)
#pragma pack(1)
typedef struct
{
	zoneHeader_t	Header;
//	byte mem[0];
	zoneTail_t		Tail;
} StaticZeroMem_t;

typedef struct
{
	zoneHeader_t	Header;
	byte mem[2];
	zoneTail_t		Tail;
} StaticMem_t;
#pragma pack(pop)

const static StaticZeroMem_t gZeroMalloc  =
	{ {ZONE_MAGIC, TAG_STATIC,0,NULL,NULL},{ZONE_MAGIC}};

#ifdef DEBUG_ZONE_ALLOCS
#define DEF_STATIC(_char) {ZONE_MAGIC, TAG_STATIC,2,NULL,NULL, "<static>",0,"",0},{_char,'\0'},{ZONE_MAGIC}
#else
#define DEF_STATIC(_char) {ZONE_MAGIC, TAG_STATIC,2,NULL,NULL			        },{_char,'\0'},{ZONE_MAGIC}
#endif

const static StaticMem_t gEmptyString =
	{ DEF_STATIC('\0') };

const static StaticMem_t gNumberString[] = {
	{ DEF_STATIC('0') },
	{ DEF_STATIC('1') },
	{ DEF_STATIC('2') },
	{ DEF_STATIC('3') },
	{ DEF_STATIC('4') },
	{ DEF_STATIC('5') },
	{ DEF_STATIC('6') },
	{ DEF_STATIC('7') },
	{ DEF_STATIC('8') },
	{ DEF_STATIC('9') },
};

qboolean gbMemFreeupOccured = qfalse;

#ifdef DEBUG_ZONE_ALLOCS
// returns actual filename only, no path
// (copes with either slash-scheme for names)
//
// (normally I'd call another function for this, but this is supposed to be engine-independent,
//	 so a certain amount of re-invention of the wheel is to be expected...)
//
char *_D_Z_Filename_WithoutPath(const char *psFilename)
{
	static char sString[ MAX_QPATH ];

	const char *psCopyPos = psFilename;

	while (*psFilename)
	{
		if (*psFilename == PATH_SEP)
			psCopyPos = psFilename+1;
		psFilename++;
	}

	strcpy(sString,psCopyPos);

	return sString;
}
#endif

#include "../rd-common/tr_public.h"	// sorta hack sorta not
extern refexport_t re;

#ifdef DEBUG_ZONE_ALLOCS
void *_D_Z_Malloc ( int iSize, memtag_t eTag, qboolean bZeroit, const char *psFile, int iLine)
#else
void *Z_Malloc(int iSize, memtag_t eTag, qboolean bZeroit, int /*unusedAlign*/)
#endif
{
	gbMemFreeupOccured = qfalse;

	if (iSize == 0)
	{
		zoneHeader_t *pMemory = (zoneHeader_t *) &gZeroMalloc;
		return &pMemory[1];
	}

	// Add in tracking info and round to a longword...  (ignore longword aligning now we're not using contiguous blocks)
	//
//	int iRealSize = (iSize + sizeof(zoneHeader_t) + sizeof(zoneTail_t) + 3) & 0xfffffffc;
	int iRealSize = (iSize + sizeof(zoneHeader_t) + sizeof(zoneTail_t));

	// Allocate a chunk...
	//
	zoneHeader_t *pMemory = NULL;
	/* JK M5: TAG_TEMP_WORKSPACE and (rung 2) TAG_TEMP_PNG are
	 * served from their own arenas first (see the arena notes
	 * above); NULL falls through to the original libc loop
	 * below, unchanged. JK_PNG_ARENA_DISABLE is the rung-2
	 * diagnostic configuration only: it restores the pre-fix
	 * PNG routing so the failure can be re-convicted under
	 * instrumentation. M5B5 adds the third route: TAG_FILESYS
	 * inside its size band is served from the filesystem
	 * arena (see jkArenaFilesystem). M5B6 adds the zeroth
	 * route, attempted before all of these: a hint-tagged
	 * TAG_FILESYS request (the renderer's whole-BSP read —
	 * tr_bsp raises the hint around its FS_ReadFile) claims
	 * the dedicated BSP slot (see JKBSPSlot_Alloc). The hint
	 * is one-shot: the attempt consumes it, served or not,
	 * so no later allocation can claim the slot by accident. */
	if (eTag == TAG_FILESYS && jkBspSlotHint && iSize >= JK_BSP_HINT_MIN)
	{
		pMemory = JKBSPSlot_Alloc(iSize, iRealSize, bZeroit);
		jkBspSlotHint = 0;
	}
	if (pMemory == NULL && eTag == TAG_TEMP_WORKSPACE)
	{
		pMemory = JKArena_Alloc(&jkArenaWorkspace, iSize, iRealSize, bZeroit);
	}
	else if (eTag == TAG_TEMP_PNG)
	{
#ifndef JK_PNG_ARENA_DISABLE
		pMemory = JKArena_Alloc(&jkArenaPng, iSize, iRealSize, bZeroit);
		if (!pMemory && iSize >= 65536)
		{
			Com_Printf("M5ZARENA png arena miss size=%d - libc fallback\n", iSize);
		}
#endif
	}
	else if (eTag == TAG_FILESYS && pMemory == NULL && iSize >= JK_FS_ARENA_MIN)
	{
		/* JK M5B5: large FILESYS reads are served from their
		 * own arena inside the [MIN, MAX) band (see the
		 * jkArenaFilesystem note). A miss or an out-of-band
		 * size falls through to the libc loop below, logged —
		 * behaviour is then exactly the pre-M5B5 route. (The
		 * pMemory == NULL guard is M5B6's: a BSP-slot serve
		 * above has already satisfied this request.) */
		if (iSize < JK_FS_ARENA_MAX)
		{
			pMemory = JKArena_Alloc(&jkArenaFilesystem, iSize, iRealSize, bZeroit);
			if (!pMemory)
			{
				Com_Printf("M5ZARENA filesystem arena miss size=%d - libc fallback\n", iSize);
			}
			else
			{
				/* JK M5B6 item 1: EVERY filesystem-arena serve
				 * is accounted — size + live total + largest
				 * hole, sampled after the carve — replacing the
				 * M5B5 >= 4 MiB-only serve line (whose blind
				 * spot hid the M5B5 holders). BSP-class reads
				 * no longer pass through here on the happy
				 * path; they log via M5B6 BSPSLOT instead. */
				int iLargest;
				JKArena_Measure(&jkArenaFilesystem, NULL, &iLargest, NULL);
				Com_Printf("M5ZARENA filesystem serve size=%d live=%d largest=%d\n",
					iSize, jkArenaFilesystem.iLivePayload, iLargest);
			}
		}
		else
		{
			Com_Printf("M5ZARENA filesystem band fallback size=%d (>= %d band top) - libc path\n", iSize, JK_FS_ARENA_MAX);
		}
	}
	while (pMemory == NULL)
	{
		if (gbMemFreeupOccured)
		{
			Sys_Sleep(1000);	// sleep for a second, so Windows has a chance to shuffle mem to de-swiss-cheese it
		}

		if (bZeroit) {
			pMemory = (zoneHeader_t *) calloc ( iRealSize, 1 );
		} else {
			pMemory = (zoneHeader_t *) malloc ( iRealSize );
		}
		if (!pMemory)
		{
			// new bit, if we fail to malloc memory, try dumping some of the cached stuff that's non-vital and try again...
			//

			// ditch the BSP cache...
			//
			if (CM_DeleteCachedMap(qfalse))
			{
				gbMemFreeupOccured = qtrue;
				continue;		// we've just ditched a whole load of memory, so try again with the malloc
			}


			// ditch any sounds not used on this level...
			//
			extern qboolean SND_RegisterAudio_LevelLoadEnd(qboolean bDeleteEverythingNotUsedThisLevel);
			if (SND_RegisterAudio_LevelLoadEnd(qtrue))
			{
				gbMemFreeupOccured = qtrue;
				continue;		// we've dropped at least one sound, so try again with the malloc
			}


			// ditch any image_t's (and associated GL texture mem) not used on this level...
			//
			if (re.RegisterImages_LevelLoadEnd())
			{
				gbMemFreeupOccured = qtrue;
				continue;		// we've dropped at least one image, so try again with the malloc
			}


			// ditch the model-binaries cache...  (must be getting desperate here!)
			//
			if (re.RegisterModels_LevelLoadEnd(qtrue))
			{
				gbMemFreeupOccured = qtrue;
				continue;
			}

			// as a last panic measure, dump all the audio memory, but not if we're in the audio loader
			//	(which is annoying, but I'm not sure how to ensure we're not dumping any memory needed by the sound
			//	currently being loaded if that was the case)...
			//
			// note that this keeps querying until it's freed up as many bytes as the requested size, but freeing
			//	several small blocks might not mean that one larger one is satisfiable after freeup, however that'll
			//	just make it go round again and try for freeing up another bunch of blocks until the total is satisfied
			//	again (though this will have freed twice the requested amount in that case), so it'll either work
			//	eventually or not free up enough and drop through to the final ERR_DROP. No worries...
			//
			extern qboolean gbInsideLoadSound;
			extern int SND_FreeOldestSound(void);	// I had to add a void-arg version of this because of link issues, sigh
			if (!gbInsideLoadSound)
			{
				int iBytesFreed = SND_FreeOldestSound();
				if (iBytesFreed)
				{
					int iTheseBytesFreed = 0;
					while ( (iTheseBytesFreed = SND_FreeOldestSound()) != 0)
					{
						iBytesFreed += iTheseBytesFreed;
						if (iBytesFreed >= iRealSize)
							break;	// early opt-out since we've managed to recover enough (mem-contiguity issues aside)
					}
					gbMemFreeupOccured = qtrue;
					continue;
				}
			}

			// sigh, dunno what else to try, I guess we'll have to give up and report this as an out-of-mem error...
			//
			// findlabel:  "recovermem"

			/* JK M5 rung 2: heap + arena snapshot at the failure,
			 * before the zone dump — the witness that convicted
			 * the JPEG branch (mallinfo) and the PNG branch
			 * (arena state), kept permanently: it prints only
			 * when a Z_Malloc is already fatal, so it costs
			 * nothing on any living path. */
			{
				struct mallinfo jkMi = mallinfo();
				Com_Printf("M5ZMALLINFO arena=%d uordblks=%d fordblks=%d ordblks=%d keepcost=%d\n",
					jkMi.arena, jkMi.uordblks, jkMi.fordblks, jkMi.ordblks, jkMi.keepcost);
				JKArena_PrintStats();
			}
			Com_Printf(S_COLOR_RED"Z_Malloc(): Failed to alloc %d bytes (TAG_%s) !!!!!\n", iSize, psTagStrings[eTag]);
			Z_Details_f();
			Com_Error(ERR_FATAL,"(Repeat): Z_Malloc(): Failed to alloc %d bytes (TAG_%s) !!!!!\n", iSize, psTagStrings[eTag]);
			return NULL;
		}
	}


#ifdef DEBUG_ZONE_ALLOCS
	Q_strncpyz(pMemory->sSrcFileBaseName, _D_Z_Filename_WithoutPath(psFile), sizeof(pMemory->sSrcFileBaseName));
	pMemory->iSrcFileLineNum	= iLine;
	pMemory->sOptionalLabel[0]	= '\0';
	pMemory->iSnapshotNumber	= giZoneSnaphotNum;
#endif

	// Link in
	pMemory->iMagic	= ZONE_MAGIC;
	pMemory->eTag	= eTag;
	pMemory->iSize	= iSize;
	pMemory->pNext  = TheZone.Header.pNext;
	TheZone.Header.pNext = pMemory;
	if (pMemory->pNext)
	{
		pMemory->pNext->pPrev = pMemory;
	}
	pMemory->pPrev = &TheZone.Header;
	//
	// add tail...
	//
	ZoneTailFromHeader(pMemory)->iMagic = ZONE_MAGIC;

	// Update stats...
	//
	TheZone.Stats.iCurrent += iSize;
	TheZone.Stats.iCount++;
	TheZone.Stats.iSizesPerTag	[eTag] += iSize;
	TheZone.Stats.iCountsPerTag	[eTag]++;

	if (TheZone.Stats.iCurrent > TheZone.Stats.iPeak)
	{
		TheZone.Stats.iPeak	= TheZone.Stats.iCurrent;
	}

#ifdef DETAILED_ZONE_DEBUG_CODE
	mapAllocatedZones[pMemory]++;
#endif

	Z_Validate();	// check for corruption

	void *pvReturnMem = &pMemory[1];
	return pvReturnMem;
}

// Special wrapper around Z_Malloc for better separation between the main engine
// code and the bundled minizip library.

extern "C" Q_EXPORT void* openjk_minizip_malloc(int size);
extern "C" Q_EXPORT int openjk_minizip_free(void* to_free);

void* openjk_minizip_malloc(int size)
{
    return Z_Malloc(size, TAG_MINIZIP, qfalse);
}

int openjk_minizip_free(void *to_free)
{
    return Z_Free(to_free);
}

// used during model cacheing to save an extra malloc, lets us morph the disk-load buffer then
//	just not fs_freefile() it afterwards.
//
void Z_MorphMallocTag( void *pvAddress, memtag_t eDesiredTag )
{
	zoneHeader_t *pMemory = ((zoneHeader_t *)pvAddress) - 1;

	if (pMemory->iMagic != ZONE_MAGIC)
	{
		Com_Error(ERR_FATAL, "Z_MorphMallocTag(): Not a valid zone header!");
		return;	// won't get here
	}

	// DEC existing tag stats...
	//
//	TheZone.Stats.iCurrent	- unchanged
//	TheZone.Stats.iCount	- unchanged
	TheZone.Stats.iSizesPerTag	[pMemory->eTag] -= pMemory->iSize;
	TheZone.Stats.iCountsPerTag	[pMemory->eTag]--;

	// morph...
	//
	pMemory->eTag = eDesiredTag;

	// INC new tag stats...
	//
//	TheZone.Stats.iCurrent	- unchanged
//	TheZone.Stats.iCount	- unchanged
	TheZone.Stats.iSizesPerTag	[pMemory->eTag] += pMemory->iSize;
	TheZone.Stats.iCountsPerTag	[pMemory->eTag]++;
}


static int Zone_FreeBlock(zoneHeader_t *pMemory)
{
	const int iSize = pMemory->iSize;
	if (pMemory->eTag != TAG_STATIC)	// belt and braces, should never hit this though
	{
		// Update stats...
		//
		TheZone.Stats.iCount--;
		TheZone.Stats.iCurrent -= pMemory->iSize;
		TheZone.Stats.iSizesPerTag	[pMemory->eTag] -= pMemory->iSize;
		TheZone.Stats.iCountsPerTag	[pMemory->eTag]--;

		// Sanity checks...
		//
		assert(pMemory->pPrev->pNext == pMemory);
		assert(!pMemory->pNext || (pMemory->pNext->pPrev == pMemory));

		// Unlink and free...
		//
		pMemory->pPrev->pNext = pMemory->pNext;
		if(pMemory->pNext)
		{
			pMemory->pNext->pPrev = pMemory->pPrev;
		}

		//debugging double frees
		pMemory->iMagic = INT_ID('F','R','E','E');
		/* JK M5: arena blocks return to their own arena
		 * instead of the libc heap (see the arena notes
		 * above); routing is by pointer range, so a block
		 * whose tag was morphed after allocation is still
		 * freed to the allocator that served it. JK M5B6:
		 * the BSP slot's block is tested first (pointer
		 * identity — the slot holds exactly one block) and
		 * returns to the slot. */
		if (JKBSPSlot_FromPtr(pMemory))
		{
			JKBSPSlot_Release(pMemory);
		}
		else if (JKArena_t *pArena = JKArena_FromPtr(pMemory))
		{
			JKArena_Free(pArena, pMemory);
		}
		else
		{
			free (pMemory);
		}


		#ifdef DETAILED_ZONE_DEBUG_CODE
		// this has already been checked for in execution order, but wtf?
		int& iAllocCount = mapAllocatedZones[pMemory];
		if (iAllocCount == 0)
		{
			Com_Error(ERR_FATAL, "Zone_FreeBlock(): Double-freeing block!");
			return -1;
		}
		iAllocCount--;
		#endif
	}
	return iSize;
}

// stats-query function to to see if it's our malloc
// returns block size if so
qboolean Z_IsFromZone(const void *pvAddress, memtag_t eTag)
{
	const zoneHeader_t *pMemory = ((const zoneHeader_t *)pvAddress) - 1;
#if 1	//debugging double free
	if (pMemory->iMagic == INT_ID('F','R','E','E'))
	{
		Com_Printf("Z_IsFromZone(%x): Ptr has been freed already!(%9s)\n",pvAddress,pvAddress);
		return qfalse;
	}
#endif
	if (pMemory->iMagic != ZONE_MAGIC)
	{
		return qfalse;
	}

	//looks like it is from our zone, let's double check the tag

	if (pMemory->eTag != eTag)
	{
		return qfalse;
	}

	return (qboolean)(pMemory->iSize != 0);
}

// stats-query function to ask how big a malloc is...
//
int Z_Size(void *pvAddress)
{
	zoneHeader_t *pMemory = ((zoneHeader_t *)pvAddress) - 1;

	if (pMemory->eTag == TAG_STATIC)
	{
		return 0;	// kind of
	}

	if (pMemory->iMagic != ZONE_MAGIC)
	{
		Com_Error(ERR_FATAL, "Z_Size(): Not a valid zone header!");
		return 0;	// won't get here
	}

	return pMemory->iSize;
}


#ifdef DEBUG_ZONE_ALLOCS
void Z_Label(const void *pvAddress, const char *psLabel)
{
	zoneHeader_t *pMemory = ((zoneHeader_t *)pvAddress) - 1;

	if (pMemory->eTag == TAG_STATIC)
	{
		return;
	}

	if (pMemory->iMagic != ZONE_MAGIC)
	{
		Com_Error(ERR_FATAL, "_D_Z_Label(): Not a valid zone header!");
	}

	Q_strncpyz(	pMemory->sOptionalLabel, psLabel, sizeof(pMemory->sOptionalLabel));
}
#endif



// Frees a block of memory...
//
int Z_Free(void *pvAddress)
{
	if (!TheZone.Stats.iCount)
	{
		//Com_Error(ERR_FATAL, "Z_Free(): Zone has been cleard already!");
		Com_Printf("Z_Free(%x): Zone has been cleard already!\n",pvAddress);
		return -1;
	}

	zoneHeader_t *pMemory = ((zoneHeader_t *)pvAddress) - 1;

#if 1	//debugging double free
	if (pMemory->iMagic == INT_ID('F','R','E','E'))
	{
		Com_Error(ERR_FATAL, "Z_Free(%s): Block already-freed, or not allocated through Z_Malloc!",pvAddress);
		return -1;
	}
#endif

	if (pMemory->eTag == TAG_STATIC)
	{
		return 0;
	}

	#ifdef DETAILED_ZONE_DEBUG_CODE
	//
	// check this error *before* barfing on bad magics...
	//
	int& iAllocCount = mapAllocatedZones[pMemory];
	if (iAllocCount <= 0)
	{
		Com_Error(ERR_FATAL, "Z_Free(): Block already-freed, or not allocated through Z_Malloc!");
		return -1;
	}
	#endif

	if (pMemory->iMagic != ZONE_MAGIC)
	{
		Com_Error(ERR_FATAL, "Z_Free(): Corrupt zone header!");
		return -1;
	}
	if (ZoneTailFromHeader(pMemory)->iMagic != ZONE_MAGIC)
	{
		Com_Error(ERR_FATAL, "Z_Free(): Corrupt zone tail!");
		return -1;
	}

	return Zone_FreeBlock(pMemory);
}


int Z_MemSize(memtag_t eTag)
{
	return TheZone.Stats.iSizesPerTag[eTag];
}

// Frees all blocks with the specified tag...
//
void Z_TagFree(memtag_t eTag)
{
//#ifdef _DEBUG
//	int iZoneBlocks = TheZone.Stats.iCount;
//#endif

	zoneHeader_t *pMemory = TheZone.Header.pNext;
	while (pMemory)
	{
		zoneHeader_t *pNext = pMemory->pNext;
		if ( (eTag == TAG_ALL) || (pMemory->eTag == eTag))
		{
			Zone_FreeBlock(pMemory);
		}
		pMemory = pNext;
	}

// these stupid pragmas don't work here???!?!?!
//
//#ifdef _DEBUG
//#pragma warning( disable : 4189)
//	int iBlocksFreed = iZoneBlocks - TheZone.Stats.iCount;
//#pragma warning( default : 4189)
//#endif
}


#ifdef DEBUG_ZONE_ALLOCS
void *_D_S_Malloc ( int iSize, const char *psFile, int iLine)
{
	return _D_Z_Malloc( iSize, TAG_SMALL, qfalse, psFile, iLine );
}
#else
void *S_Malloc( int iSize )
{
	return Z_Malloc( iSize, TAG_SMALL, qfalse);
}
#endif


#ifdef _DEBUG
static void Z_MemRecoverTest_f(void)
{
	// needs to be in _DEBUG only, not good for final game!
	//
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: zone_memrecovertest max2alloc\n" );
		return;
	}

	int iMaxAlloc = 1024*1024*atoi( Cmd_Argv(1) );
	int iTotalMalloc = 0;
	while (1)
	{
		const int iThisMalloc = 5* (1024 * 1024);
		Z_Malloc(iThisMalloc, TAG_SPECIAL_MEM_TEST, qfalse);	// and lose, just to consume memory
		iTotalMalloc += iThisMalloc;

		if (gbMemFreeupOccured || (iTotalMalloc >= iMaxAlloc) )
			break;
	}

	Z_TagFree(TAG_SPECIAL_MEM_TEST);
}
#endif

// Gives a summary of the zone memory usage

static void Z_Stats_f(void)
{
	Com_Printf("\nThe zone is using %d bytes (%.2fMB) in %d memory blocks\n",
								  TheZone.Stats.iCurrent,
									        (float)TheZone.Stats.iCurrent / 1024.0f / 1024.0f,
													  TheZone.Stats.iCount
				);

	Com_Printf("The zone peaked at %d bytes (%.2fMB)\n",
									TheZone.Stats.iPeak,
									         (float)TheZone.Stats.iPeak / 1024.0f / 1024.0f
				);
}

// Gives a detailed breakdown of the memory blocks in the zone
//
static void Z_Details_f(void)
{

	Com_Printf("---------------------------------------------------------------------------\n");
	Com_Printf("%20s %9s\n","Zone Tag","Bytes");
	Com_Printf("%20s %9s\n","--------","-----");
	for (int i=0; i<TAG_COUNT; i++)
	{
		int iThisCount = TheZone.Stats.iCountsPerTag[i];
		int iThisSize  = TheZone.Stats.iSizesPerTag	[i];

		if (iThisCount)
		{
			// can you believe that using %2.2f as a format specifier doesn't bloody work?
			//	It ignores the left-hand specifier. Sigh, now I've got to do shit like this...
			//
			float	fSize		= (float)(iThisSize) / 1024.0f / 1024.0f;
			int		iSize		= fSize;
			int		iRemainder 	= 100.0f * (fSize - floor(fSize));
			Com_Printf("%20s %9d (%2d.%02dMB) in %6d blocks (%9d Bytes/block)\n",
				psTagStrings[i],
				iThisSize,
				iSize, iRemainder,
				iThisCount, iThisSize / iThisCount);
		}
	}
	Com_Printf("---------------------------------------------------------------------------\n");

	Z_Stats_f();

	/* JK M5 rung 2: arena state rides every zone dump. */
	JKArena_PrintStats();
}

#ifdef DEBUG_ZONE_ALLOCS
typedef std::map <sDebugString_t, int> LabelRefCount_t;	// yet another place where Gil's string class works and MS's doesn't
typedef std::map <sDebugString_t, LabelRefCount_t>	TagBlockLabels_t;

static TagBlockLabels_t AllTagBlockLabels;

static void Z_Snapshot_f(void)
{
	AllTagBlockLabels.clear();

	zoneHeader_t *pMemory = TheZone.Header.pNext;
	while (pMemory)
	{
		AllTagBlockLabels[psTagStrings[pMemory->eTag]][pMemory->sOptionalLabel]++;
		pMemory = pMemory->pNext;
	}

	giZoneSnaphotNum++;
	Com_Printf("Ok.    ( Current snapshot num is now %d )\n",giZoneSnaphotNum);
}

static void Z_TagDebug_f(void)
{
	TagBlockLabels_t AllTagBlockLabels_Local;
	qboolean bSnapShotTestActive = qfalse;

	memtag_t eTag = TAG_ALL;

	const char *psTAGName = Cmd_Argv(1);
	if (psTAGName[0])
	{
		// check optional arg...
		//
		if (!Q_stricmp(psTAGName,"#snap"))
		{
			bSnapShotTestActive = qtrue;

			AllTagBlockLabels_Local = AllTagBlockLabels;	// horrible great STL copy

			psTAGName = Cmd_Argv(2);
		}

		if (psTAGName[0])
		{
			// skip over "tag_" if user supplied it...
			//
			if (!Q_stricmpn(psTAGName,"TAG_",4))
			{
				psTAGName += 4;
			}

			// see if the user specified a valid tag...
			//
			for (int i=0; i<TAG_COUNT; i++)
			{
				if (!Q_stricmp(psTAGName,psTagStrings[i]))
				{
					eTag = (memtag_t) i;
					break;
				}
			}
		}
	}
	else
	{
		Com_Printf("Usage: 'zone_tagdebug [#snap] <tag>', e.g. TAG_GHOUL2, TAG_ALL (careful!)\n");
		return;
	}

	Com_Printf("Dumping debug data for tag \"%s\"...%s\n\n",psTagStrings[eTag], bSnapShotTestActive?"( since snapshot only )":"");

	Com_Printf("%8s"," ");	// to compensate for code further down:   Com_Printf("(%5d) ",iBlocksListed);
	if (eTag == TAG_ALL)
	{
		Com_Printf("%20s ","Zone Tag");
	}
	Com_Printf("%9s\n","Bytes");
	Com_Printf("%8s"," ");
	if (eTag == TAG_ALL)
	{
		Com_Printf("%20s ","--------");
	}
	Com_Printf("%9s\n","-----");


	if (bSnapShotTestActive)
	{
		// dec ref counts in last snapshot for all current blocks (which will make new stuff go negative)
		//
		zoneHeader_t *pMemory = TheZone.Header.pNext;
		while (pMemory)
		{
			if (pMemory->eTag == eTag || eTag == TAG_ALL)
			{
				AllTagBlockLabels_Local[psTagStrings[pMemory->eTag]][pMemory->sOptionalLabel]--;
			}
			pMemory = pMemory->pNext;
		}
	}

	// now dump them out...
	//
	int iBlocksListed = 0;
	int iTotalSize = 0;
	zoneHeader_t *pMemory = TheZone.Header.pNext;
	while (pMemory)
	{
		if (	(pMemory->eTag == eTag	|| eTag == TAG_ALL)
			&&  (!bSnapShotTestActive	|| (pMemory->iSnapshotNumber == giZoneSnaphotNum && AllTagBlockLabels_Local[psTagStrings[pMemory->eTag]][pMemory->sOptionalLabel] <0) )
			)
		{
			float	fSize		= (float)(pMemory->iSize) / 1024.0f / 1024.0f;
			int		iSize		= fSize;
			int		iRemainder 	= 100.0f * (fSize - floor(fSize));

			Com_Printf("(%5d) ",iBlocksListed);

			if (eTag == TAG_ALL)
			{
				Com_Printf("%20s",psTagStrings[pMemory->eTag]);
			}

			Com_Printf(" %9d (%2d.%02dMB) File: \"%s\", Line: %d\n",
						  pMemory->iSize,
 							  iSize,iRemainder,
												pMemory->sSrcFileBaseName,
															pMemory->iSrcFileLineNum
					   );
			if (pMemory->sOptionalLabel[0])
			{
				Com_Printf("( Label: \"%s\" )\n",pMemory->sOptionalLabel);
			}
			iBlocksListed++;
			iTotalSize += pMemory->iSize;

			if (bSnapShotTestActive)
			{
				// bump ref count so we only 1 warning per new string, not for every one sharing that label...
				//
				AllTagBlockLabels_Local[psTagStrings[pMemory->eTag]][pMemory->sOptionalLabel]++;
			}
		}
		pMemory = pMemory->pNext;
	}

	Com_Printf("( %d blocks listed, %d bytes (%.2fMB) total )\n",iBlocksListed, iTotalSize, (float)iTotalSize / 1024.0f / 1024.0f);
}
#endif

// Shuts down the zone memory system and frees up all memory
void Com_ShutdownZoneMemory(void)
{
	Cmd_RemoveCommand("zone_stats");
	Cmd_RemoveCommand("zone_details");

#ifdef _DEBUG
	Cmd_RemoveCommand("zone_memrecovertest");
#endif

#ifdef DEBUG_ZONE_ALLOCS
	Cmd_RemoveCommand("zone_tagdebug");
	Cmd_RemoveCommand("zone_snapshot");
#endif

	if(TheZone.Stats.iCount)
	{
		Com_Printf("Automatically freeing %d blocks making up %d bytes\n", TheZone.Stats.iCount, TheZone.Stats.iCurrent);
		Z_TagFree(TAG_ALL);

		//assert(!TheZone.Stats.iCount);	// These aren't really problematic per se, it's just warning us that we're freeing extra
		//assert(!TheZone.Stats.iCurrent);  // memory that is in the zone manager (but not actively tracked..) so if anything, zone_*
											// commands will just simply be wrong in displaying bytes, but in my tests, it's only off
											// by like 10 bytes / 1 block, which isn't a real problem --eez
		if(TheZone.Stats.iCount < 0) {
			Com_Printf(S_COLOR_YELLOW"WARNING: Freeing %d extra blocks (%d bytes) not tracked by the zone manager\n",
				abs(TheZone.Stats.iCount), abs(TheZone.Stats.iCurrent));
		}
	}
}

// Initialises the zone memory system

void Com_InitZoneMemory( void )
{
	Com_Printf("Initialising zone memory .....\n");

	memset(&TheZone, 0, sizeof(TheZone));
	TheZone.Header.iMagic = ZONE_MAGIC;

	/* M5B5: the filesystem arena's backing is the largest
	 * single malloc the zone layer ever asks for. Left lazy,
	 * its first attempt lands mid-menu-load in a heap that
	 * has already fragmented around the boot's traffic --
	 * the M5B4 disease biting the cure. Take the backing NOW,
	 * while the heap is at its youngest; the lazy path remains
	 * as the fallback if this is ever bypassed. (The workspace
	 * and PNG backings are 6 MiB each and keep their proven
	 * lazy timing from rungs 1-2.)
	 * M5B6: the BSP slot's 18 MiB backing is larger still and
	 * is taken FIRST, ahead of the arena's, for the same
	 * reason — both eager, in size order, at the heap's
	 * youngest moment. */
	JKBSPSlot_Init();
	JKArena_Init(&jkArenaFilesystem);
}

void Com_InitZoneMemoryVars( void)
{
	com_validateZone = Cvar_Get("com_validateZone", "0", 0);

	Cmd_AddCommand("zone_stats",	Z_Stats_f);
	Cmd_AddCommand("zone_details",	Z_Details_f);

#ifdef _DEBUG
	Cmd_AddCommand("zone_memrecovertest", Z_MemRecoverTest_f);
#endif

#ifdef DEBUG_ZONE_ALLOCS
	Cmd_AddCommand("zone_tagdebug",	Z_TagDebug_f);
	Cmd_AddCommand("zone_snapshot",	Z_Snapshot_f);
#endif
}




/*
========================
CopyString

 NOTE:	never write over the memory CopyString returns because
		memory from a memstatic_t might be returned
========================
*/
char *CopyString( const char *in ) {
	char	*out;

	if (!in[0]) {
		return ((char *)&gEmptyString) + sizeof(zoneHeader_t);
	}
	else if (!in[1]) {
		if (in[0] >= '0' && in[0] <= '9') {
			return ((char *)&gNumberString[in[0]-'0']) + sizeof(zoneHeader_t);
		}
	}

	out = (char *) S_Malloc (strlen(in)+1);
	strcpy (out, in);

	Z_Label(out,in);

	return out;
}


/*
===============
Com_TouchMemory

Touch all known used data to make sure it is paged in
===============
*/
void Com_TouchMemory( void ) {
	//int		start, end;
	int		i, j;
	unsigned int		sum;
	//int		totalTouched;

	Z_Validate();

	//start = Sys_Milliseconds();

	sum = 0;
	//totalTouched=0;

	zoneHeader_t *pMemory = TheZone.Header.pNext;
	while (pMemory)
	{
		byte *pMem = (byte *) &pMemory[1];
		j = pMemory->iSize >> 2;
		for (i=0; i<j; i+=64){
			sum += ((unsigned int*)pMem)[i];
		}
		//totalTouched+=pMemory->iSize;
		pMemory = pMemory->pNext;
	}

	//end = Sys_Milliseconds();

	//Com_Printf( "Com_TouchMemory: %i bytes, %i msec\n", totalTouched, end - start );
}


