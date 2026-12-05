/* M4 static dispatch helper: the addresses of the statically linked
 * modules' real entry points, resolved by M4_SysLoadFunction /
 * Sys_LoadSPGameDll in sys_3ds.cpp (the M2 seam).
 *   renderer: GetRefAPI (rd-vanilla/tr_init.cpp, extern "C" Q_EXPORT)
 *   jagame:   GetGameAPI (code/game/g_main.cpp), dllEntry
 *             (code/cgame/cg_syscalls.cpp), vmMain
 *             (code/cgame/cg_main.cpp) — all extern "C" Q_EXPORT,
 *             declared with their upstream signatures.
 *             vmMain is the exception in name: the monolith also
 *             links the UI module, whose entry point is likewise
 *             vmMain (ui_main.cpp), so the cgame copy is renamed
 *             cg_vmMain for jagame TUs only (Makefile
 *             GAME_RENAMES) and declared by that name below —
 *             exactly one vmMain answers to the name in the link
 *             (the UI's), and the cgame dispatch here can never
 *             bind to it by accident (m5-plan.md §2.1). */
#include "qcommon/q_shared.h"
#include "../rd-common/tr_public.h"
#include "game/g_public.h" /* game_import_t / game_export_t */

extern "C" refexport_t *GetRefAPI(int apiVersion, refimport_t *refimp);

void *M4_GetRefAPIAddress(void) {
	return (void *)&GetRefAPI;
}

/* --- M5 rung 1: jagame entry points (m5-plan.md §6.2 C7/C8) --- */

extern "C" game_export_t *QDECL GetGameAPI(game_import_t *import);
extern "C" void QDECL dllEntry(intptr_t (QDECL *syscallptr)(intptr_t arg, ...));
/* cgame's vmMain, under its monolith name (see header note). */
extern "C" intptr_t QDECL cg_vmMain(int command, intptr_t arg0, intptr_t arg1, intptr_t arg2,
									intptr_t arg3, intptr_t arg4, intptr_t arg5, intptr_t arg6,
									intptr_t arg7);

void *M4_GetGameAPIAddress(void) {
	return (void *)&GetGameAPI;
}
void *M4_GetDllEntryAddress(void) {
	return (void *)&dllEntry;
}
void *M4_GetVmMainAddress(void) {
	return (void *)&cg_vmMain;
}
