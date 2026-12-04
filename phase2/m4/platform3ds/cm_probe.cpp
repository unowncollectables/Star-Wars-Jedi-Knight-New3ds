/* M5 rung 0 — collision-only probe.
 *
 * Runs after Com_Init and before the client's Com_Frame loop.  It uses
 * the real client's CM loader and real filesystem/pk3 path to load two
 * BSP collision models, records their checksums, elapsed time, inline
 * model counts and entity-string sizes, and asks the zone allocator for
 * its current/peak accounting after each load.
 *
 * This is deliberately not a map load: it does not call SV_SpawnServer,
 * does not execute the `map` command, does not initialise game/cgame,
 * and has no savegame contact of any kind.
 */
#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"   /* Cbuf_AddText / Cbuf_Execute */
#include "qcommon/cm_public.h" /* CM_LoadMap and CM query API */

#include "../source/harness_log.h"
#include "m4_platform.h"

static void StackMark(const char *where) {
	volatile char spMark;
	HLog("STACK %s sp ~0x%08x (worker thread, 1 MiB stack)", where, (unsigned)(uintptr_t)&spMark);
}

static void ZoneDetails(const char *label) {
	HLog("M5 CMZONE peak after CM load %s: zone_details follows", label);
	Cbuf_AddText("zone_details\n");
	Cbuf_Execute();
}

static void LoadCollisionMap(const char *label, const char *path) {
	int checksum = 0;
	const u64 t0 = osGetTime();
	CM_LoadMap(path, qfalse, &checksum, qfalse);
	const u64 elapsed = osGetTime() - t0;

	const char *entityString = CM_EntityString();
	const size_t entityBytes = entityString ? strlen(entityString) : 0;
	HLog("M5 CM %s checksum=%i ms=%llu cmodels=%i entities=%u bytes",
		 label, checksum, (unsigned long long)elapsed,
		 CM_NumInlineModels(), (unsigned)entityBytes);

	/* Cheap in-place sanity: origin must resolve through the loaded
	 * collision model without taking the renderer or game path. */
	vec3_t origin = { 0.0f, 0.0f, 0.0f };
	const int leaf = CM_PointLeafnum(origin);
	HLog("M5 CM %s sanity pointContents=%i leaf=%i cluster=%i",
		 label, CM_PointContents(origin, 0), leaf, CM_LeafCluster(leaf));

	ZoneDetails(label);
}

void M5_CMProbe(void) {
	StackMark("before M5 CM probe");
	LoadCollisionMap("t1_inter", "maps/t1_inter.bsp");
	CM_ClearMap();
	HLog("M5 CM clear after t1_inter: CM_ClearMap complete");
	LoadCollisionMap("academy5", "maps/academy5.bsp");
	StackMark("after M5 CM probe");
}
