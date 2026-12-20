/* gl_host.h on the PC: an OpenGL ES 3.0 context on the game's SDL3 window (platform_sdl.cpp makes the window with
 * PLATFORM_WINDOW_OPENGL). On Windows the functions are loaded from the driver (SDW_GL_LOADER, gl_api.h). */
#include <SDL3/SDL.h>

#include "gl_api.h"
#include "gl_host.h"
#include "../../platform/platform.h"

static SDL_GLContext s_context;

#define GLHOST_FRAMEBUFFER_SRGB 0x8DB9 /* GL_FRAMEBUFFER_SRGB_EXT (EXT_sRGB_write_control) */

/* The finished frame must reach the window as it is. Some drivers (AMD's OpenGL ES on Windows) give the window an sRGB
 * framebuffer even when asked for a plain one, and then encode every pixel blitted into it, which makes the picture
 * pale. The log says which it is; where the driver lets it be switched off (EXT_sRGB_write_control), it is. */
static void GlHost_NoSrgbEncoding()
{
    /* Khronos' type: it has the system's calling convention (__stdcall on 32-bit Windows) */
    PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC getParam =
        (PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC)SDL_GL_GetProcAddress("glGetFramebufferAttachmentParameteriv");
    GLint encoding = 0;
    int controllable = SDL_GL_ExtensionSupported("GL_EXT_sRGB_write_control");

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (getParam)
        getParam(GL_FRAMEBUFFER, GL_BACK, GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING, &encoding);
    if (controllable)
        glDisable(GLHOST_FRAMEBUFFER_SRGB);
    while (glGetError() != GL_NO_ERROR) /* a query the driver rejected: the frame log reports later errors only */
        ;
    Platform_Log("SheepD3D: GL: window framebuffer %s, sRGB write control %s",
                 encoding == GL_SRGB ? "sRGB" : (encoding == GL_LINEAR ? "linear" : "unknown"),
                 controllable ? "available (encoding off)" : "not available");
}

int GlHost_Init()
{
    SDL_Window *window = Platform_Window();
    if (s_context)
        return 1;
    if (!window) {
        Platform_Log("SheepD3D: GL: no window");
        return 0;
    }
    if (!(s_context = SDL_GL_CreateContext(window))) {
        Platform_Log("SheepD3D: GL: no OpenGL ES 3.0 context: %s", SDL_GetError());
        return 0;
    }
    SDL_GL_MakeCurrent(window, s_context);
#ifdef SDW_GL_LOADER
    if (!GlApi_Load((void *(*)(const char *))SDL_GL_GetProcAddress)) {
        GlHost_Shutdown();
        return 0;
    }
#endif
    SDL_GL_SetSwapInterval(1); /* in step with the screen, as the SDL3 backend */
    GlHost_NoSrgbEncoding();
    return 1;
}

void GlHost_Shutdown()
{
    if (s_context)
        SDL_GL_DestroyContext(s_context);
    s_context = 0;
}

void GlHost_DisplaySize(u32 *width, u32 *height)
{
    int w = 0, h = 0;
    SDL_Window *window = Platform_Window();
    if (window)
        SDL_GetWindowSizeInPixels(window, &w, &h);
    *width = w > 0 ? (u32)w : 1;
    *height = h > 0 ? (u32)h : 1;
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

void GlHost_SwapBuffers()
{
    SDL_GL_SwapWindow(Platform_Window());
}
