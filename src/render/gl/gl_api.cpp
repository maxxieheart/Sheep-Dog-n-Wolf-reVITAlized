/* The OpenGL ES 3.0 function pointers (gl_api.h), on systems whose GL library does not export them (SDW_GL_LOADER). */
#ifdef SDW_GL_LOADER
#include "gl_api.h"
#include "../../platform/platform.h"

#define SDW_GL_DEFINE(type, name) type sdw_##name;
SDW_GL_FUNCTIONS(SDW_GL_DEFINE)
#undef SDW_GL_DEFINE

int GlApi_Load(void *(*getProc)(const char *name))
{
    int ok = 1;
#define SDW_GL_LOAD(type, name)                                          \
    if (!(sdw_##name = (type)getProc(#name))) {                          \
        Platform_Log("SheepD3D: GL: the driver has no %s", #name);       \
        ok = 0;                                                          \
    }
    SDW_GL_FUNCTIONS(SDW_GL_LOAD)
#undef SDW_GL_LOAD
    return ok;
}
#endif
