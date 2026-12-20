/* Trophies where the system has none (the PC): an earned trophy is only said in the log (src/engine/trophies.cpp keeps
 * the list). The PS Vita's are src/platform/vita/trophy_vita.cpp. */
#ifndef __vita__
#include "platform.h"

void Platform_TrophyUnlock(int id)
{
    if (id >= 0)
        Platform_Log("SheepD3D: trophy %d earned", id);
}
#endif
