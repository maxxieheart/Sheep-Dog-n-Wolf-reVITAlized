/* The game's platform layer (platform.h) on the PS Vita: SceCtrl for the buttons, SceAppUtil for the system's language,
 * vitaGL for the display (src/render/gl/gl_host_vita.cpp); SDL2 for the log, the audio, the .wav files and the
 * threads (src/platform/sdl2/). Modelled on the Nintendo Switch port's platform_switch.cpp.
 *
 * The game lives in ux0:data/sheepdogwolf/: the game's own data (Levels/, Musics/, Voices/, References/, Bonus/ from
 * your copy of the PC game), environment.txt (the settings, below), saves/, and log.txt (log-previous.txt: the run
 * before).
 *
 * environment.txt: NAME=value lines read at start-up into the environment ('#' starts a comment):
 *   SDW_ARGS="--level=3"    command-line flags (options.h), e.g. a level to start in
 *   SDW_PERF_OVERLAY=1      the performance overlay from the start (Select + L + R toggles it)
 *   SDW_SWAP_CROSS=1        Circle is the game's Cross and Cross its Circle (the Japanese layout)
 *   SDW_CPU_MHZ=444         the CPU's speed: 444 (the fastest, the default) or 333 (the system's normal: less battery)
 *   SDW_GPU_MHZ=222         the GPU's speed: 222 (the default), 166 or 111
 *   SDW_WALL_MARGIN=30      Ralph's collision box 30% wider: less of him goes into walls (0 = the original)
 *   SDW_FREEZE_SECONDS=30   the freeze detector: no new frame for that long ends the game with a crash report
 *                           (ux0:data/psp2core-*.psp2dmp) that shows where it was stuck; 0 turns it off */
#include <psp2/apputil.h>
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/system_param.h>
#include <SDL2/SDL.h>
#include <png.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../platform.h"

void PerfOverlay_Toggle(); /* src/render/perf_overlay.h */
void GlHost_Shutdown();    /* src/render/gl/gl_host.h */

int Game_Main(int argc, char **argv); /* src/app/app_main.cpp */

/* The memory the game's malloc has (newlib's heap). The rest of the application's memory goes to vitaGL (textures,
 * vertex buffers, the GPU's framebuffers: gl_host_vita.cpp). The PC game uses about 105 MB in a level. */
extern "C" {
int _newlib_heap_size_user = 160 * 1024 * 1024;
/* the main thread's stack: Windows' 1 MB was the original's, with room to spare */
unsigned int sceUserMainThreadStackSize = 2 * 1024 * 1024;
}

#define VITA_DEFAULT_DIR "ux0:data/sheepdogwolf"
#define VITA_MAX_ARGS 32

static char s_baseDir[512]; /* the game's folder, with no '/' at the end */
static FILE *s_logFile;
static int s_quit;
static unsigned s_pumpedEvents;
static SceCtrlData s_pad;
static int s_overlayCombo;
static int s_swapCross;

/* ---- the log: log.txt in the game's folder, the run before kept as log-previous.txt ---- */
static void Vita_WriteLog(const char *text)
{
    if (s_logFile) {
        fprintf(s_logFile, "%s\n", text);
        fflush(s_logFile);
    }
    /* the system's debug console too: Vita3K shows it in its own log at once (it writes log.txt out only at exit) */
    sceClibPrintf("%s\n", text);
}

static void SDLCALL Vita_SdlLog(void *userdata, int category, SDL_LogPriority priority, const char *message)
{
    (void)userdata;
    (void)category;
    (void)priority;
    Vita_WriteLog(message);
}

static void Vita_OpenLog()
{
    char path[640], previous[640];
    snprintf(path, sizeof(path), "%s/log.txt", s_baseDir);
    snprintf(previous, sizeof(previous), "%s/log-previous.txt", s_baseDir);
    remove(previous);
    rename(path, previous);
    s_logFile = fopen(path, "w");
    SDL_LogSetOutputFunction(Vita_SdlLog, 0);
}

void Platform_Log(const char *fmt, ...)
{
    char text[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    Vita_WriteLog(text);
}

/* ---- the settings: environment.txt ---- */
static void Vita_LoadEnvironment()
{
    char path[640], line[1024];
    FILE *f;
    snprintf(path, sizeof(path), "%s/environment.txt", s_baseDir);
    if (!(f = fopen(path, "r")))
        return;
    while (fgets(line, sizeof(line), f)) {
        char *name = line, *value, *end;
        while (*name == ' ' || *name == '\t')
            name++;
        if (*name == '#' || !(value = strchr(name, '=')))
            continue;
        *value++ = 0;
        for (end = value + strlen(value); end > value && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ');)
            *--end = 0;
        if (*value == '"' && end > value + 1 && end[-1] == '"') { /* SDW_ARGS="--a --b": the quotes go */
            *--end = 0;
            value++;
        }
        for (end = name + strlen(name); end > name && (end[-1] == ' ' || end[-1] == '\t');)
            *--end = 0;
        if (*name)
            setenv(name, value, 1);
    }
    fclose(f);
}

static int Vita_EnvInt(const char *name, int fallback)
{
    const char *value = getenv(name);
    return value && *value ? atoi(value) : fallback;
}

/* ---- the clocks: environment.txt's SDW_CPU_MHZ and SDW_GPU_MHZ (the fastest by default; slower ones save battery
 * if the game keeps its 60 fps, which the performance overlay shows) ---- */
static void Vita_SetClocks()
{
    int cpu = Vita_EnvInt("SDW_CPU_MHZ", 444), gpu = Vita_EnvInt("SDW_GPU_MHZ", 222);
    if (cpu != 333 && cpu != 444)
        cpu = 444; /* the system's normal speed and its fastest */
    if (gpu != 111 && gpu != 166 && gpu != 222)
        gpu = 222;
    scePowerSetArmClockFrequency(cpu);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(gpu);
    scePowerSetGpuXbarClockFrequency(gpu == 222 ? 166 : 111);
    Platform_Log("SheepD3D: clocks: CPU %d MHz, GPU %d MHz asked for; the system reports %d and %d", cpu, gpu,
                 scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency());
}

/* ---- the freeze detector ----
 *
 * A thread that watches the frames shown (gl_host_vita.cpp counts them). When none has been shown for
 * SDW_FREEZE_SECONDS while the game was running, it says so in the log and then stops the application on purpose with
 * an invalid write: the system then writes a crash report with every thread's registers, which
 * vita/tools/crash_where.py turns into the function the game's main thread was stuck in. */
extern "C" volatile unsigned g_vitaFramesShown;

static int Vita_FreezeWatch(SceSize args, void *argp)
{
    int limit = *(int *)argp, still = 0;
    unsigned last = g_vitaFramesShown;
    (void)args;
    for (;;) {
        sceKernelDelayThread(1000 * 1000);
        unsigned now = g_vitaFramesShown;
        if (now != last || now == 0) { /* moving, or not started yet */
            last = now;
            still = 0;
            continue;
        }
        if (++still < limit)
            continue;
        /* freeze.txt with the system's own calls: the stuck thread may hold newlib's lock on log.txt */
        {
            char path[640], note[256];
            int len;
            SceUID fd;
            snprintf(path, sizeof(path), "%s/freeze.txt", s_baseDir);
            len = snprintf(note, sizeof(note),
                           "No frame for %d s (stuck after frame %u): the crash report (ux0:data/psp2core-*.psp2dmp) "
                           "shows where.\n", still, now);
            if ((fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666)) >= 0) {
                sceIoWrite(fd, note, len);
                sceIoClose(fd);
            }
        }
        sceKernelDelayThread(500 * 1000);
        *(volatile int *)0 = 0; /* the crash report, on purpose */
    }
    return 0;
}

static void Vita_StartFreezeWatch()
{
    static int limit;
    SceUID thread;
    limit = Vita_EnvInt("SDW_FREEZE_SECONDS", 30);
    if (limit <= 0)
        return;
    thread = sceKernelCreateThread("SDW freeze watch", Vita_FreezeWatch, 0x10000100, 0x4000, 0, 0, 0);
    if (thread >= 0)
        sceKernelStartThread(thread, sizeof(limit), &limit);
    Platform_Log("SheepD3D: freeze detector on: %d s without a frame", limit);
}

/* ---- the entry point ---- */
int main(int argc, char **argv)
{
    static char extra[1024];
    char *args[VITA_MAX_ARGS];
    char saves[640];
    int count = 0, i, result;

    snprintf(s_baseDir, sizeof(s_baseDir), "%s", VITA_DEFAULT_DIR);
    sceIoMkdir(s_baseDir, 0777);
    chdir(s_baseDir);
    Vita_LoadEnvironment();
    Vita_OpenLog();
    Platform_Log("SheepD3D: PS Vita, folder %s", s_baseDir);
    Vita_SetClocks();

    /* the saves beside the game (save_store.h reads $SDW_SAVE_DIR) */
    snprintf(saves, sizeof(saves), "%s/saves", s_baseDir);
    setenv("SDW_SAVE_DIR", saves, 0);

    s_swapCross = Vita_EnvInt("SDW_SWAP_CROSS", 0);
    if (Vita_EnvInt("SDW_PERF_OVERLAY", 0))
        PerfOverlay_Toggle();

    /* the command line: the controller (there is no keyboard to fall back on), the Vita's screen size, then SDW_ARGS */
    args[count++] = argc > 0 ? argv[0] : (char *)"SheepD3D";
    args[count++] = (char *)"--controller=0";
    args[count++] = (char *)"--width=960";
    args[count++] = (char *)"--height=544";
    if (getenv("SDW_ARGS")) {
        char *p;
        snprintf(extra, sizeof(extra), "%s", getenv("SDW_ARGS"));
        for (p = strtok(extra, " \t"); p && count < VITA_MAX_ARGS - 1; p = strtok(0, " \t"))
            args[count++] = p;
    }
    for (i = 1; i < argc && count < VITA_MAX_ARGS - 1; i++)
        args[count++] = argv[i];
    args[count] = 0;

    Vita_StartFreezeWatch();
    result = Game_Main(count, args);

    Platform_Log("SheepD3D: exit %d", result);
    if (s_logFile)
        fclose(s_logFile);
    s_logFile = 0;
    sceKernelExitProcess(0);
    return result;
}

/* ---- the window: the Vita's screen, 960 x 544 ---- */
int Platform_Init(const char *className, int iconResource)
{
    SceAppUtilInitParam init;
    SceAppUtilBootParam boot;
    (void)className;
    (void)iconResource;
    /* the stream loader's thread (CreateThread, win32_sdl2_compat.cpp) runs the game's code, with its path buffers on
     * the stack: 256 KB, not SDL's small default (Windows gave 1 MB, but the Vita's memory left after vitaGL's pools is
     * 8 MB, and the loader opens one file) */
    SDL_SetHint(SDL_HINT_THREAD_STACK_SIZE, "262144");
    if (SDL_Init(0) < 0) {
        Platform_Log("SheepD3D: SDL_Init: %s", SDL_GetError());
        return 0;
    }
    memset(&init, 0, sizeof(init));
    memset(&boot, 0, sizeof(boot));
    sceAppUtilInit(&init, &boot);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    return 1;
}

void *Platform_CreateWindow(const char *title, int width, int height, unsigned flags)
{
    (void)title;
    (void)width;
    (void)height;
    (void)flags;
    return (void *)1; /* no window: vitaGL draws on the screen (gl_host_vita.cpp) */
}

SDL_Window *Platform_Window()
{
    return 0;
}

void Platform_ShowWindow() {}

void Platform_PumpEvents()
{
    s_pumpedEvents |= Platform_PollEvents();
}

unsigned Platform_PollEvents()
{
    unsigned result = s_pumpedEvents;
    int combo;
    s_pumpedEvents = 0;
    if (s_quit)
        result |= PLATFORM_EVENT_QUIT;
    sceCtrlPeekBufferPositive(0, &s_pad, 1);
    /* Select + L + R: the performance overlay (src/render/perf_overlay.h) */
    combo = (s_pad.buttons & (SCE_CTRL_SELECT | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)) ==
            (SCE_CTRL_SELECT | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER);
    if (combo && !s_overlayCombo)
        PerfOverlay_Toggle();
    s_overlayCombo = combo;
    return result;
}

int Platform_IsActive()
{
    return 1; /* the PS button suspends the whole application: while it runs, it has the screen */
}

void Platform_RequestQuit()
{
    s_quit = 1;
}

void Platform_Shutdown()
{
    GlHost_Shutdown();
    sceAppUtilShutdown();
    SDL_Quit();
}

int Platform_GetBasePath(char *out, int capacity)
{
    if (capacity <= 0)
        return 0;
    return snprintf(out, (size_t)capacity, "%s/", s_baseDir) < capacity;
}

int Platform_EnterBaseDir()
{
    return chdir(s_baseDir) == 0;
}

extern "C" void Sdw_ResolvePath(const char *path, char *out, size_t size); /* crt_posix_compat.cpp */

int Platform_ResolvePath(const char *path, char *out, int capacity)
{
    if (!path || !out || capacity <= 0)
        return 0;
    Sdw_ResolvePath(path, out, (size_t)capacity);
    return strlen(out) + 1 < (size_t)capacity;
}

/* PNGs with libpng's simplified API (SDL2 has no PNG loader) */
unsigned char *Platform_LoadImageRGBA(const char *path, int *width, int *height)
{
    char resolved[1024];
    png_image image;
    unsigned char *pixels;
    if (!Platform_ResolvePath(path, resolved, sizeof(resolved)) || access(resolved, F_OK) != 0)
        return 0; /* most often: no such file, the normal case for a page without an override */
    memset(&image, 0, sizeof(image));
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, resolved)) {
        Platform_Log("SheepD3D: %s: %s", resolved, image.message);
        return 0;
    }
    image.format = PNG_FORMAT_RGBA;
    if (!(pixels = (unsigned char *)malloc(PNG_IMAGE_SIZE(image)))) {
        png_image_free(&image);
        return 0;
    }
    if (!png_image_finish_read(&image, 0, pixels, 0, 0)) {
        Platform_Log("SheepD3D: %s: %s", resolved, image.message);
        free(pixels);
        return 0;
    }
    *width = (int)image.width;
    *height = (int)image.height;
    return pixels;
}

void Platform_FreeImage(unsigned char *pixels)
{
    free(pixels);
}

/* the log only: a system dialog needs vitaGL's frame loop, which an error may have stopped */
void Platform_ShowMessage(const char *title, const char *message, int isError)
{
    Platform_Log("%s%s: %s", isError ? "ERROR: " : "", title ? title : "SheepD3D", message ? message : "");
}

/* the system's language as the Windows language id the game's text and voices are chosen by (9: English) */
unsigned Platform_LanguageId()
{
    int language = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
    sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &language);
    switch (language) {
        case SCE_SYSTEM_PARAM_LANG_FRENCH:
            return 0x0c;
        case SCE_SYSTEM_PARAM_LANG_GERMAN:
            return 0x07;
        case SCE_SYSTEM_PARAM_LANG_DUTCH:
            return 0x13;
        case SCE_SYSTEM_PARAM_LANG_SPANISH:
            return 0x0a;
        case SCE_SYSTEM_PARAM_LANG_ITALIAN:
            return 0x10;
        case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_PT:
        case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR:
            return 0x16;
        default:
            return 9;
    }
}

/* ---- the keyboard and the mouse: none ---- */
void Platform_ReadKeyboard(unsigned char down[256])
{
    memset(down, 0, 256);
}

int Platform_KeyName(unsigned dikCode, char *out, int outSize)
{
    (void)dikCode;
    (void)outSize;
    *out = 0;
    return 0;
}

void Platform_ReadMouse(int *dx, int *dy, int *wheel, unsigned char buttons[4])
{
    *dx = *dy = *wheel = 0;
    memset(buttons, 0, 4);
}

/* ---- the controller: the Vita's own buttons, read as a PlayStation pad ----
 *
 * The game's twelve INPUT_BIND_* slots (platform_sdl.cpp's s_padMapping). The Vita has no L2, R2, L3 or R3: those
 * slots are not pressed (the rear touch pad could stand in for them later). */
static const unsigned s_padMapping[12] = {
    SCE_CTRL_TRIANGLE, /* Triangle */
    SCE_CTRL_CIRCLE,   /* Circle */
    SCE_CTRL_CROSS,    /* Cross */
    SCE_CTRL_SQUARE,   /* Square */
    SCE_CTRL_LTRIGGER, /* L1 */
    SCE_CTRL_RTRIGGER, /* R1 */
    0,                 /* L2 */
    0,                 /* R2 */
    SCE_CTRL_SELECT,   /* Select */
    SCE_CTRL_START,    /* Start */
    0,                 /* L3 */
    0,                 /* R3 */
};

int Platform_JoystickCount()
{
    return 1;
}

int Platform_WaitForJoystick(int index, int timeoutMs)
{
    (void)timeoutMs;
    return index == 0;
}

const char *Platform_JoystickName(int index)
{
    return index == 0 ? "PS Vita" : "";
}

int Platform_OpenJoystick(int index)
{
    return index == 0;
}

void Platform_CloseJoystick() {}

unsigned Platform_ReadJoystickDpad()
{
    unsigned directions = 0;
    if (s_pad.buttons & SCE_CTRL_UP)
        directions |= PLATFORM_DPAD_UP;
    if (s_pad.buttons & SCE_CTRL_RIGHT)
        directions |= PLATFORM_DPAD_RIGHT;
    if (s_pad.buttons & SCE_CTRL_DOWN)
        directions |= PLATFORM_DPAD_DOWN;
    if (s_pad.buttons & SCE_CTRL_LEFT)
        directions |= PLATFORM_DPAD_LEFT;
    return directions;
}

/* a stick's 0..255 (128 the middle) as DirectInput's -65535..65535, with a small dead zone (the Vita's sticks rest a
 * few steps off the middle) */
static int Vita_Axis(unsigned char value)
{
    int centred = (int)value - 128;
    if (centred > -12 && centred < 12)
        return 0;
    return centred * 512;
}

int Platform_ReadJoystick(int axes[5], unsigned char *buttons, int buttonCount)
{
    int i;
    axes[0] = Vita_Axis(s_pad.lx);
    axes[1] = Vita_Axis(s_pad.ly); /* down positive, as DirectInput */
    axes[2] = 0;
    axes[3] = Vita_Axis(s_pad.rx);
    axes[4] = Vita_Axis(s_pad.ry);
    for (i = 0; i < buttonCount; i++) {
        unsigned mask = 0;
        if (i < 12) {
            mask = s_padMapping[i];
            if (s_swapCross && (i == 1 || i == 2))
                mask = i == 1 ? SCE_CTRL_CROSS : SCE_CTRL_CIRCLE;
        }
        buttons[i] = (unsigned char)(mask && (s_pad.buttons & mask) != 0);
    }
    return 1;
}
