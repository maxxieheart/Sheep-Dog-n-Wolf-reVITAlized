// The basic types.
#ifndef SDW_TYPES_H
#define SDW_TYPES_H
#include <stddef.h>
/* The Win32 stand-in headers keep the SDK's declaration spelling; the annotations mean nothing elsewhere. */
#ifndef _MSC_VER
#define __declspec(attribute)
#define __stdcall
#define __cdecl
#define __forceinline inline
#endif
typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;
typedef void (*fnptr)(void);
/* Pointer-sized integers, for numbers that travel in a pointer (message arguments) and pointers that travel in an
 * integer. uptr is size_t so that allocation functions can take it. */
typedef ptrdiff_t sptr;
typedef size_t uptr;
#ifdef __cplusplus
static_assert(sizeof(sptr) == sizeof(void *) && sizeof(uptr) == sizeof(void *), "pointer-sized integers");
#endif
/* DirectDraw's DDSURFACEDESC2 (it holds a pointer: 0x88 bytes on 64-bit, the original's 0x7C on 32-bit), kept as raw
 * bytes by D3DDeviceInfo.modes and Texture.desc (src/sdk/ddraw.h checks the size) */
typedef struct SdwDdsd2Bytes { u8 bytes[sizeof(void *) == 8 ? 0x88 : 0x7C]; } SdwDdsd2Bytes;
typedef struct Vec3s { s16 x, y, z; } Vec3s;                 // vertical axis points DOWN
typedef struct Box { u32 flags; s16 min[3]; s16 max[3];          // zone / trigger / model box as stored in WAR files
#if defined(__cplusplus) && defined(SDW_MEMBERS_Box)
    SDW_MEMBERS_Box                                                 // member functions only
#endif
} Box;
/* the size of a buffer holding a path to the game's data. The original only built short relative paths (".\\Levels\\..."),
 * in buffers of 64 to 260 bytes; a game folder chosen in the launcher (--game-dir) is a full path, so every buffer a
 * data path goes through has this size. */
#define SDW_PATH_MAX 1024

#endif
