/* gl_host.h on the PS Vita: vitaGL on the 960 x 544 screen.
 *
 * vitaGL compiles the renderer's shaders when the game starts, with the system's shader compiler, which homebrew has
 * to be given: ur0:data/libshacccg.suprx (extracted from the console with ShaRKF00D). Without it nothing can be drawn,
 * so its absence is said in the log. */
#include <malloc.h>
#include <stdio.h>

#include "gl_api.h"
#include "gl_host.h"
#include "../../platform/platform.h"

#define VITA_SCREEN_WIDTH 960
#define VITA_SCREEN_HEIGHT 544

static int s_ready;

/* frames shown so far: the freeze detector (platform_vita.cpp) watches it */
extern "C" volatile unsigned g_vitaFramesShown;
volatile unsigned g_vitaFramesShown;

/* the memory left, in the log: vitaGL's pools (textures and vertex buffers go there) and the game's own heap */
static void GlHost_LogMemory()
{
    struct mallinfo heap = mallinfo();
    Platform_Log("SheepD3D: memory at frame %u: vitaGL RAM %u KB, video %u KB, phycont %u KB free; game heap %u KB used, "
                 "%u KB free of %u KB",
                 g_vitaFramesShown, (unsigned)(vglMemFree(VGL_MEM_RAM) / 1024),
                 (unsigned)(vglMemFree(VGL_MEM_VRAM) / 1024), (unsigned)(vglMemFree(VGL_MEM_PHYCONT) / 1024),
                 (unsigned)(heap.uordblks / 1024), (unsigned)(heap.fordblks / 1024), (unsigned)(heap.arena / 1024));
}

int GlHost_Init()
{
    FILE *compiler;
    if (s_ready)
        return 1;
    if ((compiler = fopen("ur0:data/libshacccg.suprx", "rb")) != 0)
        fclose(compiler);
    else
        Platform_Log("SheepD3D: GL: ur0:data/libshacccg.suprx is missing: vitaGL cannot compile the shaders "
                     "(extract it with ShaRKF00D)");
    /* vitaGL takes the memory newlib's heap leaves (platform_vita.cpp), keeping 8 MB of it for the system's own
     * allocations; no multisampling (the renderer's MSAA setting is ignored: GL_MAX_SAMPLES is 0 here) */
    /* its result is not success: GL_TRUE means the screen could not be 960 x 544 and a smaller size is used.
     * vglInitExtended's thresholds, except that 24 MB of the video memory (CDRAM) stay outside vitaGL's pools: the
     * movies' hardware decoder needs memory blocks of its own there (src/platform/vita/movie_vita.cpp). The game
     * itself leaves more than 70 MB of vitaGL's video memory unused. 0x8C6000: no common-dialog pool, as
     * vglInitExtended. */
    if (vglInitWithCustomThreshold(0, VITA_SCREEN_WIDTH, VITA_SCREEN_HEIGHT, 8 * 1024 * 1024, 24 * 1024 * 1024, 0,
                                   0x8C6000, SCE_GXM_MULTISAMPLE_NONE))
        Platform_Log("SheepD3D: GL: vitaGL fell back to a smaller screen size");
    Platform_Log("SheepD3D: GL: vitaGL ready, %u KB of RAM and %u KB of video memory free",
                 (unsigned)(vglMemFree(VGL_MEM_RAM) / 1024), (unsigned)(vglMemFree(VGL_MEM_VRAM) / 1024));
    s_ready = 1;
    return 1;
}

void GlHost_Shutdown()
{
    s_ready = 0; /* vitaGL has no shutdown: its memory goes with the application */
}

void GlHost_DisplaySize(u32 *width, u32 *height)
{
    *width = VITA_SCREEN_WIDTH;
    *height = VITA_SCREEN_HEIGHT;
}

void GlHost_DrawableSize(u32 *width, u32 *height)
{
    GlHost_DisplaySize(width, height);
}

void GlHost_SetDisplayCrop(u32 width, u32 height)
{
    (void)width;
    (void)height;
}

extern volatile int g_vitaCommonDialogOn; /* trophy_vita.cpp: the trophy set-up dialog is up */
void GlHost_SwapBuffers()
{
    vglSwapBuffers(g_vitaCommonDialogOn ? GL_TRUE : GL_FALSE); /* GL_TRUE: the system draws its dialog over the frame */
    g_vitaFramesShown = g_vitaFramesShown + 1;
    if (g_vitaFramesShown % 600 == 0) /* every 10 seconds at 60 fps */
        GlHost_LogMemory();
}
