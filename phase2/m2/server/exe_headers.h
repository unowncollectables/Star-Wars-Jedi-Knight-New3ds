/* M2 SHIM — replaces OpenJK's code/server/exe_headers.h (a Windows PCH
 * umbrella pulling in client.h/server.h) in the 3DS harness tree.
 * The rd-vanilla / rd-common sources that include it only need the
 * shared base types. Anything more that a file genuinely needs will
 * surface as a compile error and be added here deliberately. */
#pragma once
#include "qcommon/q_shared.h"
#include "server.h" /* M2 shim: the sv_mapname/sv_mapChecksum externs */
