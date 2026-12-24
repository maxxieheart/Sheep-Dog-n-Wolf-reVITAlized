/* Data mods: sdw-decomp's mod format (its MODDING.md), without code. A mod is a folder Mods/<Name>/ in the game's
 * folder (on the PS Vita: ux0:data/sheepdogwolf/Mods/<Name>/) holding any of:
 *   levels/<Level>.txt   a level patch: moves, adds, removes and changes the level's objects, and the text of
 *                        classes and signs, when the level loads (levelpatch.c lists the lines)
 *   files/<path>         files used instead of the game's own at the same path (files/Levels/Lvl-03/Lvl-03.DAV)
 * Mods apply in the order of their folders' names; for a file several mods have, the last one wins. Mods made with
 * sdw-decomp's level editor work as they are, with models of other levels and a mod's own models (`import`; its
 * tools/make_model.py makes them from .obj files), except objects and sounds of other levels (`new <name> from <Level>
 * <res>`, `sound <id> from <Level>`: reported in the log, not applied) and code (.dll). */
#ifndef SDW_MODS_H
#define SDW_MODS_H

#include <stddef.h>

/* the game's folder (App_GetExeDir's), whose Mods folder holds the mods; before any other call */
void Mods_SetGameDir(const char *dir);

/* the pause menu's Mods page: every mod folder (an off one's name starts with a dot), in name order; its name (without
 * the dot), whether it is on, and switching it (its folder renamed; the level being played keeps what it loaded, the
 * next level loaded uses the new choice). Mods_SetOn: 1 if done. */
int Mods_Count();
const char *Mods_Name(int i);
int Mods_IsOn(int i);
int Mods_SetOn(int i, int on);
/* the levels mod i changes, as the game names them ("Level 3", "Levels 0, 3", "B1", "Hub"), "" if none is known */
const char *Mods_Levels(int i);

/* path itself, or the same file of the last mod that has one under files/ (written into buf). For files opened to
 * be read only. */
const char *Mods_Redirect(const char *path, char *buf, size_t size);

/* Load_WAR: the extra bytes the level's patches need in its image for their new objects (0: none), before it is
 * allocated; then, once the level is loaded and relocated, the patches applied to it: blob and *table are the
 * WarFile's (the table may be replaced by a longer one), fileSize the .WAR's size, room what Mods_WarRoom said, and
 * listCount / lists the level's text bank (g_pDav->strings, loaded before the .WAR; 0 if there is none). Kept free of
 * the game's headers: they define a FILE of their own. */
unsigned Mods_WarRoom(const char *warPath);
void Mods_ApplyLevel(unsigned char *blob, unsigned **table, unsigned fileSize, unsigned room,
                     unsigned short *listCount, char ***lists);

/* whether the object made from this record is one a level patch removed: a removed object the level still refers to is
 * made all the same (the game follows such links without looking), but it never enters the world
 * (ScnObject::AddToWorld). */
int Mods_IsRemoved(const void *record);
/* whether the game cannot do without the objects of a class (kNeeds in mods.cpp): 0 no; 1 it needs one of them; 2 all
 * of them made; 3 all of them made and found. Scenaric_FindByClass finds a removed one if there is no other (1, 2), or
 * always (3). */
int Mods_NeedsClass(unsigned classId);

/* Load_WarMeshes: the models the level's patches imported (Mods_ApplyLevel), to build their meshes from their own
 * files: import i's resource index in this level, its resource number in its file, and that file's .WAR path (its
 * .DAV beside it); 0 past the last. Then Mods_ImportDone(i, ok): its type set to the model's, or (not ok) it and the
 * objects that show it left out. */
int Mods_ImportCount();
int Mods_Import(int i, unsigned *index, unsigned *res, char *warPath, size_t size);
void Mods_ImportDone(int i, int ok);

/* the sounds objects of other levels need (`new <name> from <Level> <res>`): bank i's .SND path and up to `max` of its
 * sound ids (the number; 0 past the last bank, -1 for a bank with none), to add those this level's bank lacks (Sound_AddFromBank) */
int Mods_SoundBank(int i, char *sndPath, size_t size, unsigned short *ids, int max);

/* the named models (exports, WAR_IDO_*) objects of other levels brought: export i's id and its resource index here
 * (an imported model); 0 past the last. Added to the level's export table once it is installed (Res_AddExport). */
int Mods_Export(int i, unsigned *id, unsigned *index);

#endif
