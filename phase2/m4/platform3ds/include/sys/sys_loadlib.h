/* M4 PATCH: 3DS variant of shared/sys/sys_loadlib.h.
 * Upstream's non-DEDICATED branch routes through SDL_LoadObject /
 * SDL_LoadFunction; there is no SDL (and no dynamic loading at all)
 * on this target. All three DLL seams are static-link dispatch,
 * implemented in platform3ds/sys_3ds.cpp:
 *   Sys_LoadLibrary(name)  -> fake handle for known module names
 *   M4_SysLoadFunction(h, fn) -> real entry points (GetRefAPI, ...)
 * This header shadows the upstream one via include-path order
 * (platform3ds/include precedes $(OJ)/shared). */
#pragma once

#include "qcommon/q_shared.h" /* qboolean, for the Sys_LoadDll decl below */

void *M4_SysLoadLibrary(const char *name);
void  M4_SysUnloadLibrary(void *handle);
void *M4_SysLoadFunction(void *handle, const char *fn);

#define Sys_LoadLibrary(f)		M4_SysLoadLibrary(f)
#define Sys_UnloadLibrary(h)	M4_SysUnloadLibrary(h)
#define Sys_LoadFunction(h, fn)	M4_SysLoadFunction(h, fn)
#define Sys_LibraryError()		"static dispatch (3DS): no such module/symbol"

void *Sys_LoadDll(const char *name, qboolean useSystemLib);
