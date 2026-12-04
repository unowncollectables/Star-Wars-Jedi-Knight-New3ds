/* M2 SHIM — replaces OpenJK's code/server/server.h in the 3DS harness
 * tree. The renderer files that include it (tr_WorldEffects.cpp,
 * tr_ghoul2.cpp, G2_misc.cpp) need only these server-owned cvar
 * externs; both are DEFINED in the renderer's own tr_init.cpp
 * (upstream declares them in the real server.h). */
#pragma once
#include "qcommon/q_shared.h"
extern cvar_t *sv_mapname;
extern cvar_t *sv_mapChecksum;
