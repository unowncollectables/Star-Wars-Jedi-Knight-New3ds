/*
 * ri — the M2 harness's refimport_t implementation: everything
 * rd-vanilla asks its host for (logging, memory, cvars, commands,
 * filesystem, window/GL seam, collision PVS), provided by the harness
 * instead of the full OpenJK engine. See ri.cpp for per-service notes.
 *
 * In the retail/OpenJK build these services come from qcommon +
 * files.cpp + the SDL window layer. Here: pk3fs serves the retail
 * archives read-only, the window seam talks to our clean-room GL
 * layer (jkaGL), and engine-only services (sound, cinematics, saved
 * games) are honest no-ops/stubs that log when touched.
 */
#pragma once

#include <setjmp.h>

/* The renderer's fatal path (ri.Error / Com_Error): the renderer is
 * built -fno-exceptions (upstream style), so instead of throwing, the
 * error handler longjmps to the recovery point main arms before
 * running the build. main logs and exits cleanly instead of crashing. */
extern jmp_buf g_riJump;
extern bool g_riJumpArmed;

#include "qcommon/q_shared.h"
#include "tr_types.h"
#include "tr_public.h"

/* Fill every field of ri. Call once, before GetRefAPI. */
void M2_FillRefImport(refimport_t *ri);

/* Pre-create a cvar with a harness-chosen default (the renderer later
 * Cvar_Gets the same name and keeps this value). Used for r_picmip /
 * r_speeds overrides. */
void M2_PreseedCvar(const char *name, const char *value);

/* Set a cvar in the harness store at runtime (e.g. r_speeds off). */
void M2_SetCvar(const char *name, const char *value);

/* PVS data for ri.CM_ClusterPVS: the harness extracts the map's vis
 * lump (post-header block) after loading the BSP and hands it here.
 * Layout mirrors the renderer's own worldData.vis: clusterBytes-wide
 * bitmask rows starting at vis + cluster*clusterBytes. */
void M2_SetVisData(const unsigned char *vis, int numClusters, int clusterBytes);

/* Frame bookkeeping shared between main and the WIN seam. */
void M2_MarkFrameBegun(void);
void M2_PresentIfNeeded(void);
void M2_SetFrameTime(int ms);

/* Total live bytes across all ri.Malloc tags (for the run summary). */
long long M2_MemLiveTotal(void);
