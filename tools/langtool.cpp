/* langtool: the launcher's disc installer and Language Export as commands, without its window (a PC tool).
 *
 *   langtool install <disc .bin> <out folder>     the PSX (or PC) release installed from a disc image, as the
 *                                                  launcher's Install does: XA voices and music decoded to WAV, levels
 *                                                  copied, sound banks converted (src/launcher/xa_extract.h)
 *   langtool list <game folder or disc image>     the languages its text has, numbered
 *   langtool export <source> <n> <out folder> <name> [voices] [textures]
 *                                                  language n written as a language pack (src/launcher/langexport.h)
 * Exit status: 0 done, 1 failed (the reason on stderr), 2 usage. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../src/launcher/langexport.h"
#include "../src/launcher/xa_extract.h"

static void Log(const char *text) { fprintf(stderr, "%s\n", text); }

int main(int argc, char **argv)
{
    if (argc >= 4 && !strcmp(argv[1], "install")) {
        ExtractionSettings s;
        s.binPath = argv[2];
        s.outputDir = argv[3];
        s.log = [](const std::string &line) { fprintf(stderr, "%s\n", line.c_str()); };
        bool ok = extractXaAudio(&s);
        if (!ok)
            fprintf(stderr, "install failed: %s\n", s.errorMessage().c_str());
        else
            fprintf(stderr, "installed %d files\n", (int)s.filesWritten);
        return ok ? 0 : 1;
    }
    if (argc >= 3 && (!strcmp(argv[1], "list") || !strcmp(argv[1], "export"))) {
        char error[512] = "";
        Export_SetLog(Log);
        if (!Export_OpenSource(argv[2], error, sizeof(error))) {
            fprintf(stderr, "cannot read %s: %s\n", argv[2], error);
            return 1;
        }
        if (!strcmp(argv[1], "list")) {
            for (s32 i = 0; i < Export_Count(); i++)
                printf("%d %s\n", (int)i, Export_NameUtf8(i));
            return 0;
        }
        if (argc < 6)
            return 2;
        bool voices = false, textures = false;
        for (int i = 6; i < argc; i++) {
            voices |= !strcmp(argv[i], "voices");
            textures |= !strcmp(argv[i], "textures");
        }
        if (!Export_Language(atoi(argv[3]), argv[4], argv[5], voices, textures, error, sizeof(error))) {
            fprintf(stderr, "export failed: %s\n", error);
            return 1;
        }
        fprintf(stderr, "wrote %s\n", argv[4]);
        return 0;
    }
    fprintf(stderr, "usage: langtool install <disc.bin> <out> | list <source> | export <source> <n> <out> <name> "
                    "[voices] [textures]\n");
    return 2;
}
