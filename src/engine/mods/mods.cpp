/* Data mods (mods.h): sdw-decomp's level patches and replacement files, applied from the game's own code where its
 * Windows mod loader hooks the original exe (sdw-decomp mods/loader/loader.c: Load_WAR, malloc, File_Open, fopen,
 * the level's text bank). The level patches themselves are its levelpatch.c (MIT, LICENSE-sdw-decomp.txt).
 *
 * Models of other levels and a mod's own models (`import <name> from <Level>|mod:<file> <res>`, stage 2 part A): this
 * game keeps a level's links as offsets inside its own .WAR image (sdw_fileptr.h), so a record cannot point into
 * another file as the original's could. Instead every file an import reads is copied whole into the level's image,
 * after the room for new records (Mods_WarRoom sizes it): the imported record's offsets into its file plus where the
 * file starts are then offsets of this image (levelpatch.c import_model), and the copy goes when the level is freed.
 * Load_WarMeshes builds the imported models' meshes from those files (Mods_Import*), with their texture pages added
 * to the level's (PolyBatcher_AddDavPage). Objects of other levels (`new <name> from <Level> <res>`, part B) come with
 * their model, the animations their characters lack here (levelpatch.c fill_anims), the sounds their class's code and
 * those animations play (from that level's .SND: Mods_SoundBank, added by Sound_AddFromBank), and their class's name
 * and help on the map screen when this level has none. Not brought: an item's inventory picture, and what a class
 * finds by export (WAR_IDO_*). `sound <id> from <Level>` is not supported yet (reported in the log). */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "../../include/scenaric_props.h"
#include "../../platform/platform.h"
#include "mods.h"

extern "C" {
#include "levelpatch.h"
}

namespace fs = std::filesystem;

namespace {

const LevelPatchProp kProps[] = {
#include "mod_props.inc"
};

const unsigned short kClassSounds[][2] = {
#include "mod_sounds.inc"
};

const unsigned short kClassExports[][2] = {
#include "mod_exports.inc"
};

/* the room for the named models one object of another level may bring (kClassExports), in the table and the image */
const unsigned kExportsPerObject = 4;

std::string s_gameDir = ".";
std::vector<std::string> s_mods; /* the mods' folder names, in load order */
bool s_scanned;

/* every mod folder, switched on or off (an off one's folder name starts with a dot), for the pause menu's Mods page:
 * its name without the dot */
struct ModEntry {
    std::string name;
    bool on;
    std::string levels; /* the levels it changes, as the game names them ("Level 3", "Levels 0, 3", "Bonus B1") */
};

std::string ModsDir(); /* below */

/* a level folder's name as the game shows it: Lvl-00..04 are Levels 0-4, Lvl-05 B1, Lvl-06..09 Levels 5-8, Lvl-10 B2,
 * Lvl-11..16 Levels 9-14, Lvl-17 Planet X; Scene is the hub; "" for others */
std::string LevelLabel(const std::string &folder, bool *isNumber, int *number)
{
    *isNumber = false;
    if (folder.size() == 6 && (folder.compare(0, 4, "Lvl-") == 0 || folder.compare(0, 4, "lvl-") == 0) &&
        isdigit((unsigned char)folder[4]) && isdigit((unsigned char)folder[5])) {
        int n = (folder[4] - '0') * 10 + (folder[5] - '0');
        if (n == 5)
            return "B1";
        if (n == 10)
            return "B2";
        if (n == 17)
            return "Planet X";
        if (n > 17)
            return "";
        *isNumber = true;
        *number = n <= 4 ? n : n <= 9 ? n - 1 : n - 2;
        return std::to_string(*number);
    }
    if (folder == "Scene")
        return "Hub";
    return "";
}

/* "Level 3", "Levels 0, 3", "Level 3, B1", "Hub"...: the levels a mod's folder has patches or files for */
std::string ModLevels(const std::string &folder)
{
    std::vector<std::pair<int, std::string>> found; /* sort key, label */
    std::error_code ec;
    auto add = [&](const std::string &level) {
        bool isNumber;
        int n = 0;
        std::string label = LevelLabel(level, &isNumber, &n);
        if (label.empty())
            return;
        int key = isNumber ? n : label == "B1" ? 100 : label == "B2" ? 101 : label == "Planet X" ? 102 : 103;
        if (std::find_if(found.begin(), found.end(), [&](const std::pair<int, std::string> &f) { return f.second == label; }) ==
            found.end())
            found.push_back({key, label});
    };
    for (fs::directory_iterator it(fs::path(ModsDir() + "/" + folder + "/levels"), ec), end; !ec && it != end;
         it.increment(ec))
        add(it->path().stem().string());
    for (fs::directory_iterator it(fs::path(ModsDir() + "/" + folder + "/files/Levels"), ec), end; !ec && it != end;
         it.increment(ec))
        add(it->path().filename().string());
    std::sort(found.begin(), found.end());
    std::string out;
    int numbers = 0;
    for (const auto &f : found)
        numbers += f.first < 100;
    for (const auto &f : found)
        out += (out.empty() ? "" : ", ") + f.second;
    if (numbers)
        out = (numbers > 1 ? "Levels " : "Level ") + out;
    return out;
}
std::vector<ModEntry> s_all;

/* forward slashes, for comparing and joining */
std::string Slashes(std::string s)
{
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}

std::string ModsDir() { return Slashes(s_gameDir) + "/Mods"; }

bool Exists(const std::string &p)
{
    std::error_code ec;
    return fs::is_regular_file(fs::path(p), ec);
}

bool NameLess(const std::string &a, const std::string &b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y) { return tolower((unsigned char)x) < tolower((unsigned char)y); });
}

void Scan()
{
    std::error_code ec;
    if (s_scanned)
        return;
    s_scanned = true;
    s_mods.clear();
    s_all.clear();
    for (fs::directory_iterator it(fs::path(ModsDir()), ec), end; !ec && it != end; it.increment(ec)) {
        std::string name = it->path().filename().string();
        std::error_code dec;
        if (name.empty() || !it->is_directory(dec) || name == "." || name == "..")
            continue;
        if (name[0] != '.')
            s_mods.push_back(name);
        if (name.size() > 1 && (name[0] != '.' || name[1] != '.'))
            s_all.push_back({name[0] == '.' ? name.substr(1) : name, name[0] != '.', ModLevels(name)});
    }
    std::sort(s_mods.begin(), s_mods.end(), NameLess);
    std::sort(s_all.begin(), s_all.end(), [](const ModEntry &a, const ModEntry &b) { return NameLess(a.name, b.name); });
    for (const std::string &m : s_mods)
        Platform_Log("SheepD3D: mods: %s", m.c_str());
}

/* path relative to the game's folder ("Levels/Lvl-03/Lvl-03.WAR"), or "" when it is not inside it */
std::string Relative(const char *path)
{
    std::string p = Slashes(path), base = Slashes(s_gameDir);
    while (!base.empty() && base.back() == '/')
        base.pop_back();
    if (base != "." && base.size() < p.size() && p[base.size()] == '/' &&
        std::equal(base.begin(), base.end(), p.begin(),
                   [](char x, char y) { return tolower((unsigned char)x) == tolower((unsigned char)y); }))
        p = p.substr(base.size() + 1);
    else if (p.size() > 1 && p[1] == ':')
        return ""; /* an absolute path elsewhere (a drive or ux0:) */
    while (p.compare(0, 2, "./") == 0)
        p = p.substr(2);
    if (!p.empty() && p[0] == '/')
        return "";
    static const std::string kMods = "mods/";
    if (p.size() >= kMods.size() &&
        std::equal(kMods.begin(), kMods.end(), p.begin(),
                   [](char x, char y) { return x == tolower((unsigned char)y); }))
        return ""; /* a mod's own file */
    return p;
}

std::string ReadText(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    return text;
}

/* the level being loaded: its name ("Lvl-03"), its patches' text in load order, with their mods' names */
std::string s_level;
std::vector<std::pair<std::string, std::string>> s_patches;
unsigned s_created;

/* the folder the levels' folders are in (that of the .WAR being loaded, two up), and the room Mods_WarRoom asked for:
 * for the patches' new records, then for the other files imports read (copied into the image) */
std::string s_levelsDir;
unsigned s_patchRoom, s_imageRoom;

/* while the patches apply: the level's image, and where the next file an import reads goes in it */
unsigned char *s_blob;
unsigned s_imageAt, s_imageEnd;

/* the models imported into the loaded level, for Load_WarMeshes (Mods_Import*), and its resource table */
struct Import {
    unsigned index, res, type;
    std::string war; /* the other file's .WAR (its .DAV next to it) */
};
std::vector<Import> s_imports;
unsigned *s_levelTable;

/* the sounds objects of other levels need, from each level's .SND, for the level's sound bank (Mods_SoundBank) */
struct SoundBank {
    std::string snd;
    std::vector<unsigned short> ids;
};
std::vector<SoundBank> s_sounds;

/* the named models objects of other levels brought (export id, resource index here), for the export table */
std::vector<std::pair<unsigned, unsigned>> s_exports;

/* the export table (type 0x82: {u32 count; records {u32 id | count << 16; u32 offset[count]}}) of a .WAR image whose
 * table is `table` (count entries): whether it has id, and if `offset` is given the first offset it lists */
bool FindExport(const unsigned char *image, unsigned size, const unsigned *table, unsigned count, unsigned id,
                unsigned *offset)
{
    for (unsigned i = 0; i < count; i++) {
        if ((table[i] >> 24) != 0x82)
            continue;
        unsigned at = table[i] & 0xFFFFFF;
        if (at + 4 > size)
            return false;
        unsigned n = *(const unsigned *)(image + at), o = at + 4;
        for (unsigned r = 0; r < n && o + 4 <= size; r++) {
            unsigned head = *(const unsigned *)(image + o), k = head >> 16;
            if ((head & 0xFFFF) == id) {
                if (offset)
                    *offset = k && o + 8 <= size ? *(const unsigned *)(image + o + 4) : 0;
                return true;
            }
            o += 4 + 4 * k;
        }
        return false;
    }
    return false;
}

/* the records of the removed objects the level still needs (KeepNeeded, Mods_IsRemoved) */
std::vector<const unsigned char *> s_removed;

/* what the game's code takes for granted about a class (Mods_NeedsClass):
 *   1  it looks for one in the level (Scenaric_FindByClass, or a pointer set when it was made) and uses it whether or
 *      not there is one: the bees and the automatic doors look for Sam, Sam for the sheep, the jail's key for the jail
 *   2  one of them prepares what the others use (the first ghost draws the maze they all walk)
 *   3  they act as a group of a fixed number */
const struct {
    unsigned short classId;
    unsigned char need;
} kNeeds[] = {
    {CLASSID_SAM, 1},          {CLASSID_SHEEP, 1},        {CLASSID_ROBOT, 1},         {CLASSID_ICECUBE, 1},
    {CLASSID_FROZENRIVER, 1},  {CLASSID_SWIRLSIGN, 1},    {CLASSID_ELMER, 1},         {CLASSID_CANNONBALL, 1},
    {CLASSID_CANONDUMMY, 1},   {CLASSID_HONEYPOT, 1},     {CLASSID_MCARDMANAGER, 1},  {CLASSID_WATCH, 1},
    {CLASSID_JAIL, 1},         {CLASSID_GHOSTCOSTUME, 1}, {CLASSID_HOOVER, 1},        {CLASSID_INFLATABLESHEEP, 1},
    {CLASSID_CHRONOMETER, 1},  {CLASSID_TRAIN, 1},        {CLASSID_FALLINGGATE2, 1},  {CLASSID_TIMEMACHINESPHERE, 1},
    {CLASSID_GHOSTHALO, 1},    {CLASSID_FIREBALL, 1},     {CLASSID_MARVIN, 1},        {CLASSID_GHOST, 2},
    {CLASSID_DANCINGGHOST, 3}, {CLASSID_PRAYINGGHOST, 3},
};

/* `<res> remove` gives an object's record the type 1, and the game then makes no object from it. But many objects name
 * others in their settings (a switch its gate, a mailbox what it delivers) through the export table, cinematics move
 * objects by their resource number, and some look for a class (kNeeds); the game follows all three without looking
 * whether the object is there. So a removed object that is still needed is made after all, but it never enters the world
 * (ScnObject::AddToWorld): it is not drawn, does nothing and is not in the way, like an item still in its parcel. Ralph
 * (class 0) always stays: no level runs without him. */
void KeepNeeded(unsigned char *blob, unsigned size, unsigned *table, unsigned count)
{
    const unsigned kRemoved = 1, kObject = 5; /* levelpatch.c's TYPE_IGNORED and TYPE_SCENARIC */
    auto word = [&](unsigned at) {
        unsigned v;
        memcpy(&v, blob + at, 4);
        return v;
    };
    auto half = [&](unsigned at) { return (unsigned)(blob[at] | blob[at + 1] << 8); };
    auto isObject = [&](unsigned i) { return (table[i] >> 24 & ~0x40u) == kObject; };
    auto offset = [&](unsigned i) { return table[i] & 0xFFFFFF; };
    auto classOf = [&](unsigned i) { return half(offset(i) + 0x0A); };

    std::vector<unsigned> removed;
    std::vector<unsigned> starts = {size}; /* where each piece of the image starts, which is where the one before ends */
    unsigned exports = 0, cines = 0;
    for (unsigned i = 0; i < count; i++) {
        starts.push_back(offset(i));
        if ((table[i] >> 24) == kRemoved)
            removed.push_back(i);
        else if ((table[i] >> 24) == 0x82) /* {u32 count; {u16 id, n; u32 offset[n]}[count]} */
            exports = offset(i);
        else if ((table[i] >> 24) == 0x85) /* {u32 count; {u16 id, tracks; u32 offset}[count]} */
            cines = offset(i);
    }
    if (removed.empty())
        return;
    for (unsigned k = 0; cines && k < word(cines) && cines + 12 + 8 * k <= size; k++)
        starts.push_back(word(cines + 8 + 8 * k));
    std::sort(starts.begin(), starts.end());
    auto end = [&](unsigned at) { return std::min(size, *std::upper_bound(starts.begin(), starts.end() - 1, at)); };

    auto isNeeded = [&](unsigned index) {
        int need = Mods_NeedsClass(classOf(index));
        if (need >= 2)
            return true;
        if (need == 1) { /* is it the last one? */
            unsigned i = 0;
            while (i < count && !(isObject(i) && classOf(i) == classOf(index)))
                i++;
            if (i == count)
                return true;
        }
        std::vector<unsigned> ids; /* the export ids it goes by */
        for (unsigned r = 0, o = exports + 4; exports && r < word(exports) && o + 4 <= size; r++) {
            unsigned n = half(o + 2);
            for (unsigned k = 1; k <= n && o + 4 * k + 4 <= size; k++)
                if (word(o + 4 * k) == offset(index))
                    ids.push_back(half(o));
            o += 4 + 4 * n;
        }
        for (unsigned i = 0; i < count && !ids.empty(); i++) {
            if (!isObject(i))
                continue;
            unsigned props = offset(i) + 0x14, stop = std::min(end(offset(i)), props + 0x100);
            for (unsigned o = props; o + 4 <= stop; o += 4)
                if (std::find(ids.begin(), ids.end(), word(o)) != ids.end())
                    return true;
        }
        for (unsigned k = 0; cines && k < word(cines) && cines + 12 + 8 * k <= size; k++) {
            unsigned o = word(cines + 8 + 8 * k), stop = end(o);
            for (o += 4; o + 4 <= stop; o += 4) /* a track starts u8 1 or 2 (an object), u8, u16 its resource */
                if ((blob[o] == 1 || blob[o] == 2) && half(o + 2) == index)
                    return true;
        }
        return false;
    };
    for (size_t i = 0; i < removed.size();) {
        unsigned index = removed[i];
        bool ralph = classOf(index) == CLASSID_WOLF;
        if (!ralph && !isNeeded(index)) {
            i++;
            continue;
        }
        table[index] = kObject << 24 | offset(index);
        if (ralph)
            Platform_Log("SheepD3D: mods: %s: resource %u is Ralph, he cannot be removed", s_level.c_str(), index);
        else
            s_removed.push_back(blob + offset(index));
        removed.erase(removed.begin() + i);
        i = 0; /* it is made now, so what it names is needed too */
    }
    if (!s_removed.empty())
        Platform_Log("SheepD3D: mods: %s: %u removed object(s) the level still refers to are kept out of the world",
                     s_level.c_str(), (unsigned)s_removed.size());
}

void AddSounds(const std::string &snd, const unsigned short *ids, int n)
{
    if (n <= 0)
        return;
    auto it = std::find_if(s_sounds.begin(), s_sounds.end(), [&](const SoundBank &b) { return b.snd == snd; });
    if (it == s_sounds.end()) {
        s_sounds.push_back({snd, {}});
        it = s_sounds.end() - 1;
    }
    for (int i = 0; i < n; i++)
        if (ids[i] && std::find(it->ids.begin(), it->ids.end(), ids[i]) == it->ids.end())
            it->ids.push_back(ids[i]);
}

/* the whole of a file, or "" */
std::string ReadFile(const std::string &path)
{
    char buf[1024];
    return ReadText(Mods_Redirect(path.c_str(), buf, sizeof(buf)));
}

/* what the previous level's patches allocated, freed when the next one loads (that level has been freed by then) */
unsigned *s_table;
std::vector<void *> s_owned;

/* the loading level's text bank (Mods_ApplyLevel) */
unsigned short *s_listCount;
char ***s_lists;

const char *s_logMod = "";
void PatchLog(const char *fmt, ...)
{
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    Platform_Log("SheepD3D: mods: %s, %s: %s", s_logMod, s_level.c_str(), text);
}

/* the files a patch names for `import` and `new ... from`: a level ("Lvl-11": <levels>/Lvl-11/Lvl-11) or a file of the
 * mod's own folder ("mod:models/crate": Mods/<mod>/models/crate), without the extension; "" when it cannot be one
 * (levelpatch.c checks the names the same way: no "..", no absolute path) */
std::string SourcePath(const std::string &mod, const std::string &name)
{
    if (name.compare(0, 4, "mod:") == 0) {
        std::string file = Slashes(name.substr(4));
        if (file.empty() || file[0] == '/' || file.find("..") != std::string::npos || file.find(':') != std::string::npos)
            return "";
        return ModsDir() + "/" + mod + "/" + file;
    }
    if (name.empty() || name.find_first_of("/\\:.") != std::string::npos)
        return "";
    return s_levelsDir + "/" + name + "/" + name;
}

/* a .WAR's size (as a mod's files/ may replace it), 0 when it is not there */
unsigned WarSize(const std::string &base)
{
    char buf[1024];
    std::error_code ec;
    std::string war = base + ".WAR";
    uintmax_t n = fs::file_size(fs::path(Mods_Redirect(war.c_str(), buf, sizeof(buf))), ec);
    return ec || n > 0x800000 ? 0 : (unsigned)n;
}

/* the other files a patch text reads: the <Level>|mod:<file> of its `import <name> from <src> <res>` and
 * `new <name> from <src> <res>` lines */
std::vector<std::string> PatchSources(const std::string &text)
{
    std::vector<std::string> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? text.size() : end + 1;
        std::vector<std::string> w;
        size_t i = 0;
        while (i < line.size() && w.size() < 5) {
            while (i < line.size() && isspace((unsigned char)line[i]))
                i++;
            size_t j = i;
            while (j < line.size() && !isspace((unsigned char)line[j]))
                j++;
            if (j > i)
                w.push_back(line.substr(i, j - i));
            i = j;
        }
        if (w.size() == 5 && (w[0] == "import" || w[0] == "new") && w[2] == "from")
            out.push_back(w[3]);
        if (w.size() == 5 && w[0] == "new" && w[2] == "from")
            out.push_back("\x01"); /* a marker: an object of another level (its named models need room) */
    }
    return out;
}

/* levelpatch's callbacks: the path of a file a patch names (the mod applying it is s_logMod), and that file's .WAR
 * read into the level's image after the room (the file comment); 0 when it cannot be */
int ResolveSource(const char *name, char *path, unsigned n)
{
    std::string p = SourcePath(s_logMod, name ? name : "");
    if (p.empty() || p.size() >= n)
        return 0;
    memcpy(path, p.c_str(), p.size() + 1);
    return 1;
}

unsigned char *LoadIntoImage(const char *path, unsigned *size)
{
    char buf[1024];
    std::string war = std::string(path) + ".WAR";
    unsigned n = WarSize(path);
    *size = 0;
    if (!s_blob || !n || s_imageAt + n > s_imageEnd) {
        Platform_Log("SheepD3D: mods: %s: %s", war.c_str(), n ? "no room left for it" : "not found");
        return 0;
    }
    FILE *f = fopen(Mods_Redirect(war.c_str(), buf, sizeof(buf)), "rb");
    if (!f)
        return 0;
    unsigned char *at = s_blob + s_imageAt;
    size_t got = fread(at, 1, n, f);
    fclose(f);
    if (got != n)
        return 0;
    s_imageAt = (s_imageAt + n + 3) & ~3u;
    *size = n;
    return at;
}

/* class cls's text list (u8 count, then that many zero-terminated strings) set to list, in the loaded level's text
 * bank (lists[1 + class]); the bank's table grows when the class is past its end. Load_FreeMLT frees the table and
 * lists[0] (the file's block); the lists set here are freed at the next level load. */
void SetClassText(unsigned cls, const unsigned char *list, unsigned length)
{
    static char empty[1];
    if (!s_listCount || !s_lists || !*s_lists || cls >= 0xFFFE)
        return;
    if (*s_listCount <= cls + 1) {
        char **grown = (char **)malloc((cls + 2) * sizeof(char *));
        if (!grown)
            return;
        for (unsigned i = 0; i < cls + 2; i++)
            grown[i] = i < *s_listCount ? (*s_lists)[i] : empty;
        free(*s_lists);
        *s_lists = grown;
        *s_listCount = (unsigned short)(cls + 2);
    }
    char *copy = (char *)malloc(length);
    if (!copy)
        return;
    memcpy(copy, list, length);
    s_owned.push_back(copy);
    (*s_lists)[cls + 1] = copy;
}

/* a single string of class cls's list (a sign's text), over the list it has now: strings between its last and this
 * one are empty */
void SetClassString(unsigned cls, unsigned index, const char *string)
{
    std::vector<std::string> have;
    if (s_listCount && s_lists && *s_lists && cls + 1 < *s_listCount && (*s_lists)[cls + 1]) {
        const char *cur = (*s_lists)[cls + 1];
        unsigned n = (unsigned char)*cur++;
        for (unsigned j = 0; j < n; j++, cur += strlen(cur) + 1)
            have.push_back(cur);
    }
    if (have.size() <= index)
        have.resize(index + 1);
    have[index] = string;
    if (have.size() > 255)
        return;
    std::string list(1, (char)have.size());
    for (const std::string &s : have)
        list.append(s.c_str(), s.size() + 1);
    SetClassText(cls, (const unsigned char *)list.data(), (unsigned)list.size());
}

} // namespace

void Mods_SetGameDir(const char *dir)
{
    s_gameDir = dir && *dir ? dir : ".";
    s_scanned = false;
    s_mods.clear();
    Scan();
}

const char *Mods_Redirect(const char *path, char *buf, size_t size)
{
    Scan();
    if (s_mods.empty() || !path)
        return path;
    std::string rel = Relative(path);
    if (rel.empty())
        return path;
    for (size_t i = s_mods.size(); i-- > 0;) { /* the last mod in load order wins */
        std::string candidate = ModsDir() + "/" + s_mods[i] + "/files/" + rel;
        if (Exists(candidate) && candidate.size() < size) {
            static std::string s_lastLogged;
            if (s_lastLogged != candidate) {
                Platform_Log("SheepD3D: mods: %s: %s", s_mods[i].c_str(), rel.c_str());
                s_lastLogged = candidate;
            }
            memcpy(buf, candidate.c_str(), candidate.size() + 1);
            return buf;
        }
    }
    return path;
}

unsigned Mods_WarRoom(const char *warPath)
{
    unsigned room = 0;
    Scan();
    s_patches.clear();
    s_created = 0;
    std::string name = Slashes(warPath ? warPath : "");
    size_t slash = name.rfind('/');
    if (slash != std::string::npos)
        name = name.substr(slash + 1);
    size_t dot = name.rfind('.');
    if (dot != std::string::npos)
        name = name.substr(0, dot);
    s_level = name;
    std::string dir = Slashes(warPath ? warPath : "");
    for (int up = 0; up < 2; up++) { /* <levels>/<Level>/<Level>.WAR */
        size_t cut = dir.rfind('/');
        dir = cut == std::string::npos ? "." : dir.substr(0, cut);
    }
    s_levelsDir = dir;
    s_imageRoom = 0;
    std::vector<std::string> read; /* each other file once */
    for (const std::string &m : s_mods) {
        std::string text = ReadText(ModsDir() + "/" + m + "/levels/" + name + ".txt");
        if (text.empty())
            continue;
        s_created += (unsigned)levelpatch_count_new(text.c_str());
        room += levelpatch_room(text.c_str());
        s_patches.push_back({m, text});
        for (const std::string &src : PatchSources(text)) {
            if (src == "\x01") { /* room for the named models it may bring */
                s_created += kExportsPerObject;
                room += kExportsPerObject * LEVELPATCH_MAX_IMPORT;
                continue;
            }
            std::string p = SourcePath(m, src);
            if (p.empty() || std::find(read.begin(), read.end(), p) != read.end())
                continue;
            read.push_back(p);
            s_imageRoom += (WarSize(p) + 3) & ~3u;
        }
    }
    s_patchRoom = room;
    return s_created ? room + s_imageRoom + 4 : 0;
}

void Mods_ApplyLevel(unsigned char *blob, unsigned **table, unsigned fileSize, unsigned room,
                     unsigned short *listCount, char ***lists)
{
    static LevelPatchTarget target; /* large: its class and text tables */
    free(s_table); /* the previous level's (freed with it) */
    s_table = 0;
    for (void *p : s_owned)
        free(p);
    s_owned.clear();
    s_imports.clear();
    s_sounds.clear();
    s_exports.clear();
    s_removed.clear();
    s_levelTable = 0;
    s_blob = 0;
    if (s_patches.empty() || !blob || !table || !*table)
        return;
    s_listCount = listCount;
    s_lists = lists;

    memset(&target, 0, sizeof(target));
    target.blob = blob;
    target.table = *table;
    unsigned count = *(unsigned *)(blob + 0x0C);
    target.capacity = count;
    target.resolve = ResolveSource;
    target.load_war = LoadIntoImage;
    if (room && s_created) { /* a longer table, and the room Load_WAR left after the file's bytes for new records */
        s_table = (unsigned *)malloc((count + s_created) * sizeof(unsigned));
        if (s_table) {
            memcpy(s_table, *table, count * sizeof(unsigned));
            *table = s_table;
            target.table = s_table;
            target.capacity = count + s_created;
            target.room_start = (fileSize + 3) & ~3u;
            target.room_size = s_patchRoom - (target.room_start - fileSize);
            target.blob_size = fileSize + room;
            s_blob = blob;
            s_imageAt = (fileSize + s_patchRoom + 3) & ~3u; /* the other files go after the patches' room */
            s_imageEnd = fileSize + room;
        }
    }
    for (const auto &patch : s_patches) {
        s_logMod = patch.first.c_str();
        int applied =
            levelpatch_apply(&target, patch.second.c_str(), kProps, (int)(sizeof(kProps) / sizeof(kProps[0])), PatchLog);
        Platform_Log("SheepD3D: mods: %s, %s: %d change(s) applied", patch.first.c_str(), s_level.c_str(), applied);
    }
    KeepNeeded(blob, fileSize + room, *table, *(unsigned *)(blob + 0x0C));
    /* the named models (exports) the classes brought from other levels need and this level lacks, imported from the
     * level each came from (before the import list below is made, so their meshes are built too) */
    for (int k = 0; k < target.nclasses; k++) {
        const LevelPatchImage *img = 0;
        for (int j = 0; j < target.nimages; j++)
            if (!strcmp(target.images[j].source, target.classes[k].source))
                img = &target.images[j];
        if (!img || img->size < 0x10)
            continue;
        const unsigned *srcTable = (const unsigned *)(img->data + 0x10);
        unsigned srcCount = *(const unsigned *)(img->data + 0x0C);
        if (srcCount > (img->size - 0x10) / 4)
            continue;
        std::string level = target.classes[k].source;
        level = level.substr(level.rfind('/') + 1);
        for (const auto &ce : kClassExports) {
            unsigned offset = 0, index = 0;
            if (ce[0] != target.classes[k].classId ||
                std::find_if(s_exports.begin(), s_exports.end(), [&](const std::pair<unsigned, unsigned> &e) {
                    return e.first == ce[1];
                }) != s_exports.end() ||
                FindExport(blob, fileSize, *table, count, ce[1], 0) ||
                !FindExport(img->data, img->size, srcTable, srcCount, ce[1], &offset) || !offset)
                continue;
            unsigned res = 0;
            while (res < srcCount && (srcTable[res] & 0xFFFFFF) != offset)
                res++;
            if (res == srcCount || ((srcTable[res] >> 24) != 0x43 && (srcTable[res] >> 24) != 0x44))
                continue; /* not a model (a box, a path): not brought */
            s_logMod = "";
            const char *why = levelpatch_import_model(&target, level.c_str(), res, &index);
            if (why)
                Platform_Log("SheepD3D: mods: %s: named model %u (resource %u): %s", level.c_str(), ce[1], res, why);
            else
                s_exports.push_back({ce[1], index});
        }
    }
    s_logMod = "";
    s_levelTable = *table;
    for (int k = 0; k < target.nimports; k++)
        s_imports.push_back({target.imports[k].index, target.imports[k].res, target.imports[k].type,
                             std::string(target.imports[k].source) + ".WAR"});
    s_blob = blob; /* for Mods_ImportDone */

    /* objects of other levels: their sounds (their class's and their model's animations', and those of the
     * characters' animations fill_anims brought), from their level's .SND */
    for (int k = 0; k < target.nobjects; k++)
        for (int j = 0; j < target.nimages; j++)
            if (!strcmp(target.images[j].source, target.objects[k].source)) {
                unsigned short ids[64];
                int n = levelpatch_object_sounds(target.images[j].data, target.images[j].size, target.images[j].data,
                                                 target.images[j].size, target.objects[k].res, kClassSounds,
                                                 (int)(sizeof(kClassSounds) / sizeof(kClassSounds[0])), ids, 64);
                AddSounds(std::string(target.objects[k].source) + ".SND", ids, n);
            }
    for (int k = 0; k < target.nanimsFrom; k++)
        AddSounds(std::string(target.animsFrom[k]) + ".SND", target.animSounds[k], target.nanimSounds[k]);

    /* and their class's name and help on the map screen, from their level's text bank in the language loaded here,
     * when this level has none for it */
    if (target.nclasses) {
        std::string here = ReadFile(s_levelsDir + "/" + s_level + "/" + s_level + ".MLT");
        int block = -1;
        for (unsigned l = 1; block < 0 && s_lists && *s_lists && l < *s_listCount; l++)
            if ((*s_lists)[l] && (unsigned char)(*s_lists)[l][0])
                block = levelpatch_mlt_block((const unsigned char *)here.data(), (unsigned)here.size(), l,
                                             (const unsigned char *)(*s_lists)[l]);
        for (int k = 0; k < target.nclasses; k++) {
            unsigned cls = target.classes[k].classId, length = 0;
            if (s_listCount && s_lists && *s_lists && cls + 1 < *s_listCount && (*s_lists)[cls + 1] &&
                (unsigned char)(*s_lists)[cls + 1][0])
                continue; /* this level has its text */
            std::string there = block < 0 ? "" : ReadFile(std::string(target.classes[k].source) + ".MLT");
            const unsigned char *list = there.empty() ? 0
                                                      : levelpatch_mlt_list((const unsigned char *)there.data(),
                                                                            (unsigned)there.size(), (unsigned)block,
                                                                            cls + 1, &length);
            if (list && length && list[0])
                SetClassText(cls, list, length);
        }
    }

    /* the text the patches give classes and signs, in the level's text bank (loaded before the .WAR) */
    for (int k = 0; k < target.ntexts; k++)
        SetClassText(target.texts[k].classId, (const unsigned char *)target.texts[k].list, target.texts[k].length);
    for (int k = 0; k < target.nstrings; k++)
        SetClassString(target.strings[k].classId, target.strings[k].index, target.strings[k].string);
    s_patches.clear();
    s_listCount = 0;
    s_lists = 0;
}

int Mods_IsRemoved(const void *record)
{
    return !s_removed.empty() && std::find(s_removed.begin(), s_removed.end(), record) != s_removed.end();
}

int Mods_NeedsClass(unsigned classId)
{
    for (const auto &k : kNeeds)
        if (k.classId == classId)
            return k.need;
    return 0;
}

int Mods_ImportCount() { return (int)s_imports.size(); }

int Mods_Import(int i, unsigned *index, unsigned *res, char *warPath, size_t size)
{
    if (i < 0 || i >= (int)s_imports.size() || s_imports[i].war.size() >= size)
        return 0;
    *index = s_imports[i].index;
    *res = s_imports[i].res;
    memcpy(warPath, s_imports[i].war.c_str(), s_imports[i].war.size() + 1);
    return 1;
}

void Mods_ImportDone(int i, int ok)
{
    if (i < 0 || i >= (int)s_imports.size() || !s_levelTable || !s_blob)
        return;
    const Import &im = s_imports[i];
    unsigned *e = &s_levelTable[im.index];
    if (ok) { /* its type there (0x43 / 0x44): a model objects use, with its Mesh built */
        *e = (im.type << 24) | (*e & 0xFFFFFF);
        return;
    }
    /* no model: it and the objects showing it are left out (type 8, which the game skips) */
    Platform_Log("SheepD3D: mods: %s: model %u cannot be built, left out with the objects that show it",
                 im.war.c_str(), im.res);
    unsigned count = *(unsigned *)(s_blob + 0x0C);
    for (unsigned k = 0; k < count; k++) {
        unsigned t = s_levelTable[k] >> 24;
        if ((t & ~0x40u) == 5 && *(unsigned short *)(s_blob + (s_levelTable[k] & 0xFFFFFF)) == im.index)
            s_levelTable[k] = (8u << 24) | (s_levelTable[k] & 0xFFFFFF);
    }
}

int Mods_SoundBank(int i, char *sndPath, size_t size, unsigned short *ids, int max)
{
    if (i < 0 || i >= (int)s_sounds.size() || s_sounds[i].snd.size() >= size)
        return 0;
    memcpy(sndPath, s_sounds[i].snd.c_str(), s_sounds[i].snd.size() + 1);
    int n = 0;
    for (unsigned short id : s_sounds[i].ids)
        if (n < max)
            ids[n++] = id;
    return n ? n : -1;
}

int Mods_Export(int i, unsigned *id, unsigned *index)
{
    if (i < 0 || i >= (int)s_exports.size())
        return 0;
    *id = s_exports[i].first;
    *index = s_exports[i].second;
    return 1;
}

int Mods_Count()
{
    Scan();
    return (int)s_all.size();
}

const char *Mods_Name(int i)
{
    Scan();
    return i >= 0 && i < (int)s_all.size() ? s_all[i].name.c_str() : "";
}

int Mods_IsOn(int i)
{
    Scan();
    return i >= 0 && i < (int)s_all.size() && s_all[i].on;
}

int Mods_SetOn(int i, int on)
{
    Scan();
    if (i < 0 || i >= (int)s_all.size())
        return 0;
    if (s_all[i].on == (on != 0))
        return 1;
    std::string plain = ModsDir() + "/" + s_all[i].name, dotted = ModsDir() + "/." + s_all[i].name;
    std::error_code ec;
    if (on)
        fs::rename(fs::path(dotted), fs::path(plain), ec);
    else
        fs::rename(fs::path(plain), fs::path(dotted), ec);
    if (ec) {
        Platform_Log("SheepD3D: mods: %s cannot be switched %s (%s)", s_all[i].name.c_str(), on ? "on" : "off",
                     ec.message().c_str());
        return 0;
    }
    Platform_Log("SheepD3D: mods: %s switched %s (from the next level on)", s_all[i].name.c_str(), on ? "on" : "off");
    s_scanned = false; /* the mods in use: read again (the Mods page keeps its order: names do not change) */
    Scan();
    return 1;
}

const char *Mods_Levels(int i)
{
    Scan();
    return i >= 0 && i < (int)s_all.size() ? s_all[i].levels.c_str() : "";
}
