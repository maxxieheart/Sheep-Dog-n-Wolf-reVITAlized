/* The OpenGL ES 3.0 functions the GL renderer (gl_render_device.cpp) calls.
 *
 * Where the system's library exports them (the Switch's Mesa, vitaGL) they are called directly. Where it does not
 * (Windows' opengl32.dll stops at OpenGL 1.1) SDW_GL_LOADER is defined: each name becomes a pointer that
 * GlApi_Load fills from the context (SDL_GL_GetProcAddress) once the context exists. */
#ifndef SDW_GL_API_H
#define SDW_GL_API_H

#ifdef SDW_GL_LOADER

#define GL_GLES_PROTOTYPES 0 /* the declarations below instead of the header's */
#include <GLES3/gl3.h>       /* Khronos' header, in src/render/gl/khronos/ */

#define SDW_GL_FUNCTIONS(X) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) \
    X(PFNGLBINDBUFFERPROC, glBindBuffer) \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) \
    X(PFNGLBINDSAMPLERPROC, glBindSampler) \
    X(PFNGLBINDTEXTUREPROC, glBindTexture) \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLBLENDFUNCPROC, glBlendFunc) \
    X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
    X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
    X(PFNGLCLEARPROC, glClear) \
    X(PFNGLCLEARCOLORPROC, glClearColor) \
    X(PFNGLCLEARDEPTHFPROC, glClearDepthf) \
    X(PFNGLCOLORMASKPROC, glColorMask) \
    X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLCREATESHADERPROC, glCreateShader) \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) \
    X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) \
    X(PFNGLDELETESAMPLERSPROC, glDeleteSamplers) \
    X(PFNGLDELETESHADERPROC, glDeleteShader) \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures) \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
    X(PFNGLDEPTHFUNCPROC, glDepthFunc) \
    X(PFNGLDEPTHMASKPROC, glDepthMask) \
    X(PFNGLDISABLEPROC, glDisable) \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays) \
    X(PFNGLENABLEPROC, glEnable) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) \
    X(PFNGLGENSAMPLERSPROC, glGenSamplers) \
    X(PFNGLGENTEXTURESPROC, glGenTextures) \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
    X(PFNGLGETERRORPROC, glGetError) \
    X(PFNGLGETINTEGERVPROC, glGetIntegerv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETSTRINGPROC, glGetString) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei) \
    X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage) \
    X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) \
    X(PFNGLSAMPLERPARAMETERIPROC, glSamplerParameteri) \
    X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLTEXSTORAGE2DPROC, glTexStorage2D) \
    X(PFNGLTEXSUBIMAGE2DPROC, glTexSubImage2D) \
    X(PFNGLUNIFORM1IPROC, glUniform1i) \
    X(PFNGLUNIFORM2FPROC, glUniform2f) \
    X(PFNGLUNIFORM4FVPROC, glUniform4fv) \
    X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
    X(PFNGLVIEWPORTPROC, glViewport)

#define SDW_GL_DECLARE(type, name) extern type sdw_##name;
SDW_GL_FUNCTIONS(SDW_GL_DECLARE)
#undef SDW_GL_DECLARE

#define glActiveTexture sdw_glActiveTexture
#define glAttachShader sdw_glAttachShader
#define glBindBuffer sdw_glBindBuffer
#define glBindFramebuffer sdw_glBindFramebuffer
#define glBindRenderbuffer sdw_glBindRenderbuffer
#define glBindSampler sdw_glBindSampler
#define glBindTexture sdw_glBindTexture
#define glBindVertexArray sdw_glBindVertexArray
#define glBlendFunc sdw_glBlendFunc
#define glBlitFramebuffer sdw_glBlitFramebuffer
#define glBufferData sdw_glBufferData
#define glBufferSubData sdw_glBufferSubData
#define glCheckFramebufferStatus sdw_glCheckFramebufferStatus
#define glClear sdw_glClear
#define glClearColor sdw_glClearColor
#define glClearDepthf sdw_glClearDepthf
#define glColorMask sdw_glColorMask
#define glCompileShader sdw_glCompileShader
#define glCreateProgram sdw_glCreateProgram
#define glCreateShader sdw_glCreateShader
#define glDeleteBuffers sdw_glDeleteBuffers
#define glDeleteFramebuffers sdw_glDeleteFramebuffers
#define glDeleteProgram sdw_glDeleteProgram
#define glDeleteRenderbuffers sdw_glDeleteRenderbuffers
#define glDeleteSamplers sdw_glDeleteSamplers
#define glDeleteShader sdw_glDeleteShader
#define glDeleteTextures sdw_glDeleteTextures
#define glDeleteVertexArrays sdw_glDeleteVertexArrays
#define glDepthFunc sdw_glDepthFunc
#define glDepthMask sdw_glDepthMask
#define glDisable sdw_glDisable
#define glDrawArrays sdw_glDrawArrays
#define glEnable sdw_glEnable
#define glEnableVertexAttribArray sdw_glEnableVertexAttribArray
#define glFramebufferRenderbuffer sdw_glFramebufferRenderbuffer
#define glFramebufferTexture2D sdw_glFramebufferTexture2D
#define glGenBuffers sdw_glGenBuffers
#define glGenFramebuffers sdw_glGenFramebuffers
#define glGenRenderbuffers sdw_glGenRenderbuffers
#define glGenSamplers sdw_glGenSamplers
#define glGenTextures sdw_glGenTextures
#define glGenVertexArrays sdw_glGenVertexArrays
#define glGetError sdw_glGetError
#define glGetIntegerv sdw_glGetIntegerv
#define glGetProgramInfoLog sdw_glGetProgramInfoLog
#define glGetProgramiv sdw_glGetProgramiv
#define glGetShaderInfoLog sdw_glGetShaderInfoLog
#define glGetShaderiv sdw_glGetShaderiv
#define glGetString sdw_glGetString
#define glGetUniformLocation sdw_glGetUniformLocation
#define glLinkProgram sdw_glLinkProgram
#define glPixelStorei sdw_glPixelStorei
#define glRenderbufferStorage sdw_glRenderbufferStorage
#define glRenderbufferStorageMultisample sdw_glRenderbufferStorageMultisample
#define glSamplerParameteri sdw_glSamplerParameteri
#define glShaderSource sdw_glShaderSource
#define glTexStorage2D sdw_glTexStorage2D
#define glTexSubImage2D sdw_glTexSubImage2D
#define glUniform1i sdw_glUniform1i
#define glUniform2f sdw_glUniform2f
#define glUniform4fv sdw_glUniform4fv
#define glUseProgram sdw_glUseProgram
#define glVertexAttribPointer sdw_glVertexAttribPointer
#define glViewport sdw_glViewport

/* fills the pointers with getProc (the GL context must be current); 0 when one is missing */
int GlApi_Load(void *(*getProc)(const char *name));

#elif defined(__vita__)

/* The PS Vita: vitaGL (Rinnegatamante/vitaGL), OpenGL ES 2 with most of ES 3's framebuffer and sampler calls. What the
 * renderer uses that vitaGL lacks is made here from what it has. */
#include <vitaGL.h>

#ifndef GL_MAX_SAMPLES
#define GL_MAX_SAMPLES 0x8D57 /* not a vitaGL query: GlApi_GetIntegerv answers it */
#endif
#ifndef GL_RGB565
#define GL_RGB565 0x8D62
#endif

/* anti-aliasing is the whole screen's on the Vita (vglInitExtended), not a framebuffer's: no multisampled targets */
static inline void GlApi_GetIntegerv(GLenum name, GLint *value)
{
    if (name == GL_MAX_SAMPLES)
        *value = 0;
    else
        glGetIntegerv(name, value);
}
#define glGetIntegerv GlApi_GetIntegerv

static inline void glRenderbufferStorageMultisample(GLenum target, GLsizei samples, GLenum format, GLsizei width,
                                                    GLsizei height)
{
    (void)samples; /* never more than 1 here: GL_MAX_SAMPLES is 0 */
    glRenderbufferStorage(target, format, width, height);
}

/* ES 3's immutable storage as an ES 2 glTexImage2D with no texels: the format and type that go with the size */
static inline void glTexStorage2D(GLenum target, GLsizei levels, GLenum internal, GLsizei width, GLsizei height)
{
    GLenum format = GL_RGBA, type = GL_UNSIGNED_BYTE;
    (void)levels; /* always 1: the game has no mipmaps */
    switch (internal) {
        case GL_RGBA4:
            type = GL_UNSIGNED_SHORT_4_4_4_4;
            break;
        case GL_RGB5_A1:
            type = GL_UNSIGNED_SHORT_5_5_5_1;
            break;
        case GL_RGB565:
            format = GL_RGB;
            type = GL_UNSIGNED_SHORT_5_6_5;
            break;
        default: /* GL_RGBA8 */
            break;
    }
    glTexImage2D(target, 0, format, width, height, 0, format, type, 0);
}

#else

#include <GLES3/gl3.h>

#endif

#endif
