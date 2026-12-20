/* Rewooled: the trophies (trophies.cpp): what the game's code reports, and the ids (tools/sdw_trophies.py's order). */
#ifndef SDW_TROPHIES_H
#define SDW_TROPHIES_H

enum {
    TROPHY_PLATINUM, TROPHY_TUTORIAL, TROPHY_LEVEL1, TROPHY_LEVEL7, TROPHY_LEVEL14, TROPHY_PLANET_X, TROPHY_B1, TROPHY_B2,
    TROPHY_CLOCKS_5, TROPHY_CLOCKS_ALL, TROPHY_BUSH, TROPHY_SHEEP, TROPHY_RABBIT, TROPHY_GHOST, TROPHY_ROCKET,
    TROPHY_BOUGHT_ONE, TROPHY_BOUGHT_ALL, TROPHY_CREDITS, TROPHY_GOSSAMER, TROPHY_BACK_TO_SCHOOL
};

void Trophies_SetGameDir(const char *dir);        /* at the start: where trophies.txt is; earned ones sent again */
void Trophies_LevelWon(int scene);                /* a level finished with success (its scene: the disc's Lvl-NN) */
void Trophies_Clocks(int beaten);                 /* a bonus clock beaten: how many are now */
void Trophies_Costume(int modelSet);              /* Ralph's model set changed (WolfModelSet) */
void Trophies_Rocket();                           /* Ralph rides a rocket */
void Trophies_Bought(int owned, int total);       /* something bought in the bonus shop: how many of how many owned */
void Trophies_Credits();                          /* the credits movie plays */
void Trophies_LostVoice();                        /* (no longer a trophy: the Gallery is left out) */
void Trophies_Shortcut();                         /* (no longer a trophy) */
void Trophies_Flattened();                        /* (no longer a trophy) */
void Trophies_GossamerBeaten();                   /* Gossamer beaten at the end of Level 10 (gossamer_boss.cpp) */
void Trophies_EnterScene(int scene, int tutorialDone); /* a scene is loaded (Progress::GotoScene) */

#endif
