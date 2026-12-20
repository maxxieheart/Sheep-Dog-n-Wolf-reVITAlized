/* Rewooled: the PS Vita's trophies (tools/sdw_trophies.py has their names and pictures; its order is the ids here).
 * The game's code tells this file what happened (trophies.h); a trophy earned is given to the system
 * (Platform_TrophyUnlock: the Vita's trophy_vita.cpp, on the PC only the log) and kept in <game>/trophies.txt (one
 * '1' or '0' per trophy), which is read at the start and sent again, so none is lost if the system could not take it
 * then. The platinum (0) comes with all the others. Its own file: it uses the C library's headers. */
#include <cstdio>
#include <cstring>
#include <string>

#include "../platform/platform.h"
#include "trophies.h"

namespace {
const int kCount = 20;
const char *const kNames[kCount] = {
    "Master Sheep Thief", "Welcome to ACME", "First Steal", "Halfway There", "The Last Sheep", "Lost in Space",
    "Secret Passage", "Another Secret", "Against the Clock", "Master of Time", "Bushwhacker",
    "Wolf in Sheep's Clothing", "What's Up, Doc?", "Spooky", "Lift-Off", "Patron of the Arts", "Big Spender",
    "That's All, Folks!", "Outran Gossamer", "Back to School"};
bool s_earned[kCount];
std::string s_file = "trophies.txt";
bool s_loaded;

void Keep()
{
    FILE *f = fopen(s_file.c_str(), "wb");
    if (!f)
        return;
    for (int i = 0; i < kCount; i++)
        fputc(s_earned[i] ? '1' : '0', f);
    fputc('\n', f);
    fclose(f);
}

void Load()
{
    if (s_loaded)
        return;
    s_loaded = true;
    FILE *f = fopen(s_file.c_str(), "rb");
    if (f) {
        for (int i = 0; i < kCount; i++) {
            int c = fgetc(f);
            if (c != '0' && c != '1')
                break;
            s_earned[i] = c == '1';
        }
        fclose(f);
    }
    Platform_TrophyUnlock(-1); /* the Vita's set-up, then the ones earned before, again */
    for (int i = 0; i < kCount; i++)
        if (s_earned[i])
            Platform_TrophyUnlock(i);
}

void Earn(int id)
{
    Load();
    if (id < 0 || id >= kCount || s_earned[id])
        return;
    s_earned[id] = true;
    Platform_Log("SheepD3D: trophy earned: %s", kNames[id]);
    Platform_TrophyUnlock(id);
    bool all = true;
    for (int i = 1; i < kCount; i++)
        all = all && s_earned[i];
    if (all && !s_earned[0]) {
        s_earned[0] = true;
        Platform_Log("SheepD3D: trophy earned: %s", kNames[0]);
        Platform_TrophyUnlock(0);
    }
    Keep();
}
} // namespace

void Trophies_SetGameDir(const char *dir)
{
    s_file = std::string(dir && *dir ? dir : ".") + "/trophies.txt";
    s_loaded = false;
    Load();
}

void Trophies_LevelWon(int scene)
{
    switch (scene) {
        case 0: Earn(TROPHY_TUTORIAL); break;
        case 1: Earn(TROPHY_LEVEL1); break;
        case 8: Earn(TROPHY_LEVEL7); break;   /* the disc's Lvl-08 is the game's Level 7 */
        case 16: Earn(TROPHY_LEVEL14); break; /* Lvl-16: Level 14 */
        case 17: Earn(TROPHY_PLANET_X); break;
        case 5: Earn(TROPHY_B1); break;
        case 10: Earn(TROPHY_B2); break;
    }
}

void Trophies_Clocks(int beaten)
{
    if (beaten >= 5)
        Earn(TROPHY_CLOCKS_5);
    if (beaten >= 16)
        Earn(TROPHY_CLOCKS_ALL);
}

void Trophies_Costume(int modelSet)
{
    switch (modelSet) {
        case 2: Earn(TROPHY_BUSH); break;   /* WMS_BUSH */
        case 3: Earn(TROPHY_SHEEP); break;  /* WMS_SHEEPCOSTUME */
        case 4: Earn(TROPHY_RABBIT); break; /* WMS_RABBITCOSTUME */
        case 5: Earn(TROPHY_GHOST); break;  /* WMS_GHOSTCOSTUME */
    }
}

void Trophies_Rocket() { Earn(TROPHY_ROCKET); }

void Trophies_Bought(int owned, int total)
{
    if (owned >= 1)
        Earn(TROPHY_BOUGHT_ONE);
    if (owned >= total)
        Earn(TROPHY_BOUGHT_ALL);
}

void Trophies_Credits() { Earn(TROPHY_CREDITS); }
void Trophies_LostVoice() {}
void Trophies_Shortcut() {}
void Trophies_Flattened() {}
void Trophies_GossamerBeaten() { Earn(TROPHY_GOSSAMER); }

void Trophies_EnterScene(int scene, int tutorialDone)
{
    if (scene == 0 && tutorialDone)
        Earn(TROPHY_BACK_TO_SCHOOL);
}
