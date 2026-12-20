/* What the OpenGL ES renderer (gl_render_device.cpp) needs from the system it runs on: a GLES 3 context, the screen's
 * size, and showing a frame. One implementation per system:
 *   gl_host_sdl3.cpp   the PC (Windows, Linux): an SDL3 window with an OpenGL ES 3.0 context
 *   (the Switch port's platform_switch.cpp: EGL on the console's window; the PS Vita: vitaGL, to come) */
#ifndef SDW_GL_HOST_H
#define SDW_GL_HOST_H

#include "sdw_types.h"

/* the context, made once and current on this thread; 0 when it cannot be made */
int GlHost_Init();
void GlHost_Shutdown();
/* the picture's size on the screen, in pixels (the frame is scaled into it, keeping its shape) */
void GlHost_DisplaySize(u32 *width, u32 *height);
/* the size of the default framebuffer (framebuffer 0): the display's, or larger where only part of it is shown */
void GlHost_DrawableSize(u32 *width, u32 *height);
/* only the bottom-left width x height of the default framebuffer is shown (the Switch's handheld mode); else nothing */
void GlHost_SetDisplayCrop(u32 width, u32 height);
/* shows the default framebuffer */
void GlHost_SwapBuffers();

#endif
