/* The game's movies on the PS Vita (platform.h, Platform_PlayMovie).
 *
 * The PC game's movies (Levels/Demos/*.BVS) are AVI files in Indeo 5, which nothing on the Vita decodes. They are
 * converted once on the PC to H.264 MP4 beside them (vita/README.md: ffmpeg), and played here with the system's
 * hardware decoder, SceAvPlayer:
 *   - the video frames (NV12, in vitaGL's video memory) are shown without a copy: a vitaGL texture is pointed at each
 *     new frame (sceGxmTextureInitLinear), drawn 4:3 in the middle of the 960 x 544 screen with black bars;
 *   - the sound goes to the system's BGM audio port from a thread of its own, beside the game's SDL2 audio;
 *   - Start or Cross skips (the sequence stops; the button is waited out so the game does not see it).
 * Without the .mp4 the movie is skipped, as the other ports do. */
#include <psp2/audioout.h>
#include <psp2/avplayer.h>
#include <psp2/ctrl.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>
#include <vitaGL.h>

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform.h"
#include "../../include/sdw_types.h"

void GlHost_SwapBuffers(); /* src/render/gl/gl_host_vita.cpp: also counts the frames for the freeze detector */

#define MOVIE_SCREEN_WIDTH 960
#define MOVIE_SCREEN_HEIGHT 544

/* ---- SceAvPlayer's memory: its own data from the game's heap; the decoded frames in memory blocks of their own, in
 * video memory (CDRAM), 256 KB aligned and mapped for the GPU, which reads them in place. The hardware decoder writes
 * only to such blocks: pieces of vitaGL's pool (which Vita3K accepted) gave no frame at all on the console. vitaGL
 * leaves MOVIE_CDRAM_RESERVE of the video memory for them (gl_host_vita.cpp). Blocks the player has not freed are
 * freed when the movie ends. */
#define MOVIE_MAX_FRAME_BLOCKS 32
#define MOVIE_BLOCK_ALIGN 0x40000
static struct {
    void *base;
    SceUID block;
    SceSize size;
} s_frameBlocks[MOVIE_MAX_FRAME_BLOCKS];

static void *Movie_Alloc(void *arg, uint32_t alignment, uint32_t size)
{
    (void)arg;
    return memalign(alignment < 16 ? 16 : alignment, size);
}

static void Movie_Free(void *arg, void *ptr)
{
    (void)arg;
    free(ptr);
}

static void *Movie_AllocFrame(void *arg, uint32_t alignment, uint32_t size)
{
    int i;
    (void)arg;
    if (alignment < MOVIE_BLOCK_ALIGN)
        alignment = MOVIE_BLOCK_ALIGN;
    size = (size + alignment - 1) & ~(alignment - 1);
    for (i = 0; i < MOVIE_MAX_FRAME_BLOCKS; i++) {
        if (!s_frameBlocks[i].base) {
            SceKernelAllocMemBlockOpt opt;
            void *base = 0;
            memset(&opt, 0, sizeof(opt));
            opt.size = sizeof(opt);
            opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
            opt.alignment = alignment;
            SceUID block = sceKernelAllocMemBlock("SDW movie frame", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, size, &opt);
            if (block < 0) {
                Platform_Log("SheepD3D: movie: no video memory for a %u KB frame buffer (0x%x)", (unsigned)(size / 1024),
                             (unsigned)block);
                return 0;
            }
            sceKernelGetMemBlockBase(block, &base);
            sceGxmMapMemory(base, size, SCE_GXM_MEMORY_ATTRIB_RW);
            s_frameBlocks[i].base = base;
            s_frameBlocks[i].block = block;
            s_frameBlocks[i].size = size;
            return base;
        }
    }
    Platform_Log("SheepD3D: movie: more than %d frame buffers asked for", MOVIE_MAX_FRAME_BLOCKS);
    return 0;
}

static void Movie_FreeBlock(int i)
{
    glFinish(); /* the GPU may still be reading it */
    sceGxmUnmapMemory(s_frameBlocks[i].base);
    sceKernelFreeMemBlock(s_frameBlocks[i].block);
    s_frameBlocks[i].base = 0;
    s_frameBlocks[i].block = 0;
    s_frameBlocks[i].size = 0;
}

static void Movie_FreeFrame(void *arg, void *ptr)
{
    int i;
    (void)arg;
    for (i = 0; i < MOVIE_MAX_FRAME_BLOCKS; i++)
        if (ptr && s_frameBlocks[i].base == ptr) {
            Movie_FreeBlock(i);
            return;
        }
}

/* the blocks the player kept (a failed movie left them all on the console: 40 MB less video memory for the game) */
static void Movie_FreeLeftBlocks()
{
    int i, left = 0;
    for (i = 0; i < MOVIE_MAX_FRAME_BLOCKS; i++)
        if (s_frameBlocks[i].base) {
            Movie_FreeBlock(i);
            left++;
        }
    if (left)
        Platform_Log("SheepD3D: movie: %d frame buffers left by the player, freed", left);
}

/* ---- the sound: a thread that hands SceAvPlayer's audio frames to the BGM port ---- */
static SceAvPlayerHandle s_player;
static volatile int s_audioRun;

static int Movie_AudioThread(SceSize args, void *argp)
{
    int port = -1, grain = 0, rate = 0, channels = 0;
    (void)args;
    (void)argp;
    while (s_audioRun) {
        SceAvPlayerFrameInfo frame;
        memset(&frame, 0, sizeof(frame));
        if (!sceAvPlayerIsActive(s_player) || !sceAvPlayerGetAudioData(s_player, &frame) || !frame.pData) {
            sceKernelDelayThread(1000);
            continue;
        }
        int frameChannels = frame.details.audio.channelCount ? frame.details.audio.channelCount : 2;
        int frameGrain = (int)(frame.details.audio.size / (2 * frameChannels));
        int frameRate = (int)frame.details.audio.sampleRate;
        if (port < 0) {
            port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, frameGrain, frameRate,
                                       frameChannels == 1 ? SCE_AUDIO_OUT_MODE_MONO : SCE_AUDIO_OUT_MODE_STEREO);
            if (port < 0) {
                Platform_Log("SheepD3D: movie: no audio port (0x%x)", port);
                break;
            }
            int volume[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
            sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH),
                                 volume);
        } else if (frameGrain != grain || frameRate != rate || frameChannels != channels) {
            sceAudioOutSetConfig(port, frameGrain, frameRate,
                                 frameChannels == 1 ? SCE_AUDIO_OUT_MODE_MONO : SCE_AUDIO_OUT_MODE_STEREO);
        }
        grain = frameGrain;
        rate = frameRate;
        channels = frameChannels;
        sceAudioOutOutput(port, frame.pData); /* waits for the port: the sound's own pace */
    }
    if (port >= 0) {
        sceAudioOutOutput(port, 0); /* the last frame played out */
        sceAudioOutReleasePort(port);
    }
    return sceKernelExitThread(0); /* Platform_PlayMovie waits for it, then deletes it */
}

/* ---- the picture: a textured quad, with a shader of its own (vitaGL compiles GLSL ES 1.00) ---- */
static GLuint s_program, s_quad;

static GLuint Movie_Shader(GLenum stage, const char *source)
{
    GLuint shader = glCreateShader(stage);
    GLint ok = 0;
    glShaderSource(shader, 1, &source, 0);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        Platform_Log("SheepD3D: movie: shader does not compile");
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static int Movie_InitDrawing()
{
    static const char vs[] = "attribute vec2 aPos;\n"
                             "attribute vec2 aUv;\n"
                             "varying vec2 vUv;\n"
                             "void main()\n"
                             "{\n"
                             "    gl_Position = vec4(aPos, 0.0, 1.0);\n"
                             "    vUv = aUv;\n"
                             "}\n";
    static const char fs[] = "uniform sampler2D uTex;\n"
                             "varying vec2 vUv;\n"
                             "void main()\n"
                             "{\n"
                             "    gl_FragColor = texture2D(uTex, vUv);\n"
                             "}\n";
    /* the 4:3 frame as tall as the screen, in the middle: x from -w to w in clip space */
    const float w = (MOVIE_SCREEN_HEIGHT * 4.0f / 3.0f) / MOVIE_SCREEN_WIDTH;
    const float quad[] = {-w, 1.0f, 0.0f, 0.0f, -w, -1.0f, 0.0f, 1.0f, w, 1.0f, 1.0f, 0.0f, w, -1.0f, 1.0f, 1.0f};
    GLuint v, f;
    GLint ok = 0;
    if (s_program)
        return 1;
    if (!(v = Movie_Shader(GL_VERTEX_SHADER, vs)) || !(f = Movie_Shader(GL_FRAGMENT_SHADER, fs)))
        return 0;
    s_program = glCreateProgram();
    glAttachShader(s_program, v);
    glAttachShader(s_program, f);
    glBindAttribLocation(s_program, 0, "aPos");
    glBindAttribLocation(s_program, 1, "aUv");
    glLinkProgram(s_program);
    glDeleteShader(v);
    glDeleteShader(f);
    glGetProgramiv(s_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        Platform_Log("SheepD3D: movie: shader program does not link");
        glDeleteProgram(s_program);
        s_program = 0;
        return 0;
    }
    glUseProgram(s_program);
    glUniform1i(glGetUniformLocation(s_program, "uTex"), 0);
    glGenBuffers(1, &s_quad);
    glBindBuffer(GL_ARRAY_BUFFER, s_quad);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    return 1;
}

/* one screen: black, and the frame when there is one. The renderer sets up all of its state at the start of each
 * batch (gl_render_device.cpp, Flush), so nothing here needs putting back. */
static void Movie_Draw(GLuint texture, int haveFrame)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, MOVIE_SCREEN_WIDTH, MOVIE_SCREEN_HEIGHT);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (haveFrame) {
        glUseProgram(s_program);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, s_quad);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)(2 * sizeof(float)));
        glActiveTexture(GL_TEXTURE0);
        glBindSampler(0, 0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    GlHost_SwapBuffers();
}

/* Start or Cross pressed since the last call (a press, not a hold: the one that started the game is not a skip) */
static int Movie_SkipPressed(unsigned *held)
{
    SceCtrlData pad;
    unsigned now, pressed;
    memset(&pad, 0, sizeof(pad));
    sceCtrlPeekBufferPositive(0, &pad, 1);
    now = pad.buttons & (SCE_CTRL_START | SCE_CTRL_CROSS);
    pressed = now & ~*held;
    *held = now;
    return pressed != 0;
}

/* the .mp4 beside the game's .BVS (any case for the extension: the game asks for "Intro0.BVS", the disc has
 * "intro0.BVS", and the Vita's file system ignores the case) */
static void Movie_Mp4Path(const char *path, char *out, size_t size)
{
    char *dot;
    /* SceAvPlayer opens only full paths (ux0:...): the game's ./Levels/... is made one from the game's folder */
    if (!strchr(path, ':')) {
        char base[640];
        if (!Platform_GetBasePath(base, sizeof(base)))
            base[0] = 0;
        while (path[0] == '.' && (path[1] == '/' || path[1] == '\\'))
            path += 2;
        snprintf(out, size, "%s%s", base, path);
    } else {
        snprintf(out, size, "%s", path);
    }
    for (char *p = out; *p; p++)
        if (*p == '\\')
            *p = '/';
    if ((dot = strrchr(out, '.')) != 0 && (size_t)(dot - out) + 5 <= size)
        strcpy(dot, ".mp4");
}

int Platform_PlayMovie(const char *path)
{
    static int s_moduleLoaded;
    char mp4[1024];
    SceAvPlayerInitData init;
    SceUID audioThread;
    GLuint texture = 0;
    int haveFrame = 0, skipped = 0;
    unsigned held = 0;
    FILE *f;

    Movie_Mp4Path(path, mp4, sizeof(mp4));
    if (!(f = fopen(mp4, "rb"))) {
        Platform_Log("SheepD3D: movie: %s is missing: skipped (convert the .BVS movies, vita/README.md)", mp4);
        return 0;
    }
    fclose(f);
    if (!s_moduleLoaded) {
        if (sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER) < 0) {
            Platform_Log("SheepD3D: movie: the AvPlayer module does not load");
            return 0;
        }
        s_moduleLoaded = 1;
    }
    if (!Movie_InitDrawing())
        return 0;

    memset(&init, 0, sizeof(init));
    init.memoryReplacement.allocate = Movie_Alloc;
    init.memoryReplacement.deallocate = Movie_Free;
    init.memoryReplacement.allocateTexture = Movie_AllocFrame;
    init.memoryReplacement.deallocateTexture = Movie_FreeFrame;
    init.basePriority = 0xA0;
    init.numOutputVideoFrameBuffers = 2;
    init.autoStart = SCE_TRUE;
    /* the handle is an address (0x8xxxxxxx: negative as an int); 0 is the failure */
    if (!(s_player = sceAvPlayerInit(&init))) {
        Platform_Log("SheepD3D: movie: sceAvPlayerInit failed");
        return 0;
    }
    if (sceAvPlayerAddSource(s_player, mp4) < 0) {
        Platform_Log("SheepD3D: movie: %s does not open", mp4);
        sceAvPlayerClose(s_player);
        return 0;
    }
    Platform_Log("SheepD3D: movie: playing %s", mp4);

    s_audioRun = 1;
    audioThread = sceKernelCreateThread("SDW movie audio", Movie_AudioThread, 0x10000100, 0x10000, 0, 0, 0);
    if (audioThread >= 0)
        sceKernelStartThread(audioThread, 0, 0);

    /* a texture to point at the decoder's frames: made once in the frames' format, so vitaGL treats it as planar */
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, VGL_YUV420P_NV12_BT601, 640, 480, 0, VGL_YUV420P_NV12_BT601, GL_UNSIGNED_BYTE, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    Movie_SkipPressed(&held); /* what is held now is not a press */
    unsigned screens = 0, frames = 0;
    while (sceAvPlayerIsActive(s_player)) {
        SceAvPlayerFrameInfo frame;
        if (Movie_SkipPressed(&held)) {
            skipped = 1;
            break;
        }
        screens++;
        memset(&frame, 0, sizeof(frame));
        if (sceAvPlayerGetVideoData(s_player, &frame) && frame.pData) {
            if (!frames++)
                Platform_Log("SheepD3D: movie: first frame %ux%u", (unsigned)frame.details.video.width,
                             (unsigned)frame.details.video.height);
            SceGxmTexture *gxm;
            glBindTexture(GL_TEXTURE_2D, texture);
            gxm = vglGetGxmTexture(GL_TEXTURE_2D);
            sceGxmTextureInitLinear(gxm, frame.pData, SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC0,
                                    frame.details.video.width, frame.details.video.height, 0);
            sceGxmTextureSetMinFilter(gxm, SCE_GXM_TEXTURE_FILTER_LINEAR);
            sceGxmTextureSetMagFilter(gxm, SCE_GXM_TEXTURE_FILTER_LINEAR);
            haveFrame = 1;
        }
        Movie_Draw(texture, haveFrame); /* every screen refresh: the decoder keeps the time */
    }

    Platform_Log("SheepD3D: movie: ended after %u screens, %u video frames%s", screens, frames,
                 skipped ? " (skipped)" : "");
    s_audioRun = 0;
    sceAvPlayerStop(s_player);
    if (audioThread >= 0) {
        SceUInt timeout = 1000 * 1000;
        sceKernelWaitThreadEnd(audioThread, 0, &timeout);
        sceKernelDeleteThread(audioThread);
    }
    /* the texture back to memory of vitaGL's own before it is deleted: it must not free the decoder's frame */
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glDeleteTextures(1, &texture);
    Movie_Draw(0, 0); /* a black screen, not the last frame, until the game draws */
    sceAvPlayerClose(s_player);
    s_player = 0;
    Movie_FreeLeftBlocks();
    /* GL keeps an error until it is asked for: one left by the movie's own calls would make the renderer's next
     * texture look failed (and the level after the movie "unable to load") */
    {
        GLenum error, first = glGetError();
        while ((error = glGetError()) != GL_NO_ERROR)
            ;
        if (first != GL_NO_ERROR)
            Platform_Log("SheepD3D: movie: GL error 0x%x left by the movie, cleared", (unsigned)first);
    }

    if (skipped) { /* wait the button out, so that the game does not take it as its own */
        while (held) {
            Movie_SkipPressed(&held);
            Movie_Draw(0, 0);
        }
        Platform_Log("SheepD3D: movie: skipped");
        return -1;
    }
    return 1;
}
