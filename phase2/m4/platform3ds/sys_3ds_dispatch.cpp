/* M4 static dispatch helper: the address of rd-vanilla's real
 * GetRefAPI. The renderer defines it extern "C" Q_EXPORT
 * (rd-vanilla/tr_init.cpp:2033); declare it the same way here. */
#include "qcommon/q_shared.h"
#include "../rd-common/tr_public.h"

extern "C" refexport_t *GetRefAPI(int apiVersion, refimport_t *refimp);

void *M4_GetRefAPIAddress(void) {
	return (void *)&GetRefAPI;
}
