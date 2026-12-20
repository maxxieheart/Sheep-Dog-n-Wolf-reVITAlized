/* Rewooled: the pause menu's Gallery lists (pause_menu.cpp): the music tracks (the files of Musics/), and the voice
 * lines no clip of the game's bank names (Voices/English's files that MusicVoice.BSV does not list: cut lines, second
 * takes, voice-only parts of cutscenes; the game can never play them). Read once, in name order. Its own file: the
 * C++ library's headers clash with the game's own (sdk/crt.h). */
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

extern char g_musicsPath[]; /* draw2d.cpp: <game>/Musics/ */
int StreamPlayer_ClipCount();
const char *StreamPlayer_ClipName(int i);

namespace {
std::vector<std::string> s_music, s_voices;
bool s_read;

std::string Lower(std::string s)
{
    for (char &c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

bool NameLess(const std::string &a, const std::string &b) { return Lower(a) < Lower(b); }

std::vector<std::string> Files(const std::string &dir, const char *ext)
{
    std::vector<std::string> out;
    std::error_code ec;
    for (fs::directory_iterator it(fs::path(dir), ec), end; !ec && it != end; it.increment(ec)) {
        std::string name = it->path().filename().string();
        if (it->is_regular_file(ec) && Lower(it->path().extension().string()) == ext)
            out.push_back(name);
    }
    std::sort(out.begin(), out.end(), NameLess);
    return out;
}

void Read()
{
    if (s_read && StreamPlayer_ClipCount() > 0)
        return;
    s_read = true;
    std::string musics = g_musicsPath, game = musics;
    while (!game.empty() && (game.back() == '/' || game.back() == '\\'))
        game.pop_back();
    size_t cut = game.find_last_of("/\\");
    game = cut == std::string::npos ? "." : game.substr(0, cut);
    s_music = Files(musics, ".wav");
    std::vector<std::string> bank;
    for (int i = 0; i < StreamPlayer_ClipCount(); i++)
        bank.push_back(Lower(StreamPlayer_ClipName(i)));
    s_voices.clear();
    for (const std::string &f : Files(game + "/Voices/English", ".wav"))
        if (std::find(bank.begin(), bank.end(), Lower(f)) == bank.end())
            s_voices.push_back(f);
}
} // namespace

int Gallery_MusicCount() { Read(); return (int)s_music.size(); }
const char *Gallery_Music(int i) { Read(); return i >= 0 && i < (int)s_music.size() ? s_music[i].c_str() : ""; }
int Gallery_VoiceCount() { Read(); return (int)s_voices.size(); }
const char *Gallery_Voice(int i) { Read(); return i >= 0 && i < (int)s_voices.size() ? s_voices[i].c_str() : ""; }
