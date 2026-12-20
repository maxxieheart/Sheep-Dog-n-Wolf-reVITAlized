/* Rewooled: SDW_WALL_MARGIN, an optional setting (environment.txt on the PS Vita, an environment variable on the PC)
 * that widens Ralph's collision box by that many percent (0-100, default 0 = the original size), so that he stops
 * further from walls and less of his body goes into them. The levels were made for the original size, so a wider
 * box can make narrow gaps or tight jumps harder. Its own file: <stdlib.h> clashes with the game's sdk/crt.h. */
#include <stdlib.h>
#include "../platform/platform.h"

int Sdw_WallMarginPercent()
{
    static int percent = -1;
    if (percent < 0) {
        const char *value = getenv("SDW_WALL_MARGIN");
        percent = value && *value ? atoi(value) : 0;
        if (percent < 0)
            percent = 0;
        if (percent > 100)
            percent = 100;
        if (percent)
            Platform_Log("SheepD3D: SDW_WALL_MARGIN: Ralph's collision box %d%% wider", percent);
    }
    return percent;
}
