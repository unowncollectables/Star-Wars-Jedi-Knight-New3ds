/* M4 client-state probe: the boot loop's watchdog needs cls.state and
 * cls.keyCatchers without dragging client.h into the host TU.
 * cls is defined in cl_main.cpp (clientStatic_t cls). */
#include "client/client.h"

int Key_GetCatcher(void); /* cl_keys.cpp */

int M4_CLSState(void) { return (int)cls.state; }
int M4_KeyCatchers(void) { return Key_GetCatcher(); }
