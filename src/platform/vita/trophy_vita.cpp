/* The PS Vita's own trophies (sceNpTrophy) for this homebrew: the pack
 * app0:sce_sys/trophy/NPWR97471_00/TROPHY.TRP (tools/sdw_trophies.py, unencrypted, unsigned) is taken only with
 * Rinnegatamante's NoTrpDrm plugin (ux0:tai/config.txt, *main), which leaves out the signature checks. Without it the
 * context is not made: said once in the log, and nothing else happens.
 *
 * A thread of its own: the context, then the system's trophy set-up dialog (it installs the pack; without it every
 * unlock answers 0x80551612, SETUP_REQUIRED), which the frame loop lets the system draw meanwhile
 * (g_vitaCommonDialogOn, gl_host_vita.cpp); then each unlock is given to the system there (its note in the corner).
 * The game only marks a trophy (Platform_TrophyUnlock). */
#include <psp2/common_dialog.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/np/common.h>
#include <psp2/sysmodule.h>
#include <string.h>

#include "../platform.h"

extern "C" {
/* (the SDK has the stubs, not the header) */
typedef int SceNpTrophyContext;
typedef int SceNpTrophyHandle;
typedef int SceNpTrophyId;
typedef struct {
    SceUChar8 data[160];
} TrophySignature;
int sceNpTrophyInit(void *opt);
int sceNpTrophyCreateContext(SceNpTrophyContext *context, const SceNpCommunicationId *id, const TrophySignature *signature,
                             SceUInt64 options);
int sceNpTrophyCreateHandle(SceNpTrophyHandle *handle);
int sceNpTrophyDestroyHandle(SceNpTrophyHandle handle);
int sceNpTrophyUnlockTrophy(SceNpTrophyContext context, SceNpTrophyHandle handle, SceNpTrophyId id, SceNpTrophyId *platinum);
typedef struct {
    SceUInt32 sdkVersion;
    SceCommonDialogParam commonParam;
    SceNpTrophyContext context;
    SceUInt32 options;
    SceUInt8 reserved[128];
} SceNpTrophySetupDialogParam;
typedef struct {
    SceInt32 result;
    SceUInt8 reserved[128];
} SceNpTrophySetupDialogResult;
int sceNpTrophySetupDialogInit(const SceNpTrophySetupDialogParam *param);
SceCommonDialogStatus sceNpTrophySetupDialogGetStatus(void);
int sceNpTrophySetupDialogGetResult(SceNpTrophySetupDialogResult *result);
int sceNpTrophySetupDialogTerm(void);
}

volatile int g_vitaCommonDialogOn; /* gl_host_vita.cpp: while set, the frame lets the system draw its dialog */

static int SetupDialog(SceNpTrophyContext ctx)
{
    SceNpTrophySetupDialogParam p;
    memset(&p, 0, sizeof p);
    _sceCommonDialogSetMagicNumber(&p.commonParam);
    p.sdkVersion = PSP2_SDK_VERSION;
    p.context = ctx;
    g_vitaCommonDialogOn = 1;
    int r = sceNpTrophySetupDialogInit(&p);
    if (r < 0) {
        g_vitaCommonDialogOn = 0;
        return r;
    }
    while (sceNpTrophySetupDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED)
        sceKernelDelayThread(20000);
    SceNpTrophySetupDialogResult res;
    memset(&res, 0, sizeof res);
    sceNpTrophySetupDialogGetResult(&res);
    sceNpTrophySetupDialogTerm();
    g_vitaCommonDialogOn = 0;
    return res.result;
}

#define COMM_ID "NPWR97471" /* tools/sdw_trophies.py's */
#define TROPHIES 64

static volatile unsigned long long s_pending;
static SceUID s_wake = -1;
static int s_started;

extern "C" volatile unsigned g_vitaFramesShown; /* gl_host_vita.cpp: frames shown so far */

static int TrophyMain(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    /* the set-up dialog needs the screen running (asked at the very start it failed with 0x80020436): wait for the
     * game's first frames */
    while (g_vitaFramesShown < 30)
        sceKernelDelayThread(100000);
    int r = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_TROPHY);
    SceNpTrophyContext ctx = -1;
    if (r >= 0)
        r = sceNpTrophyInit(NULL);
    if (r >= 0) {
        SceNpCommunicationId id;
        TrophySignature sig;
        memset(&id, 0, sizeof id);
        memset(&sig, 0, sizeof sig);
        memcpy(id.data, COMM_ID, 9);
        r = sceNpTrophyCreateContext(&ctx, &id, &sig, 0);
    }
    if (r >= 0)
        Platform_Log("SheepD3D: trophies: set-up dialog 0x%08x", (unsigned)SetupDialog(ctx));
    if (r < 0) {
        Platform_Log("SheepD3D: trophies: off (0x%08x; the NoTrpDrm plugin in ux0:tai/config.txt?)", (unsigned)r);
        return sceKernelExitDeleteThread(0);
    }
    Platform_Log("SheepD3D: trophies: ready (%s)", COMM_ID);
    for (;;) {
        sceKernelWaitSema(s_wake, 1, NULL);
        unsigned long long p = __atomic_exchange_n(&s_pending, 0ull, __ATOMIC_ACQ_REL);
        for (int i = 0; i < TROPHIES; i++) {
            if (!(p >> i & 1))
                continue;
            SceNpTrophyHandle h = -1;
            SceNpTrophyId plat = -1;
            r = sceNpTrophyCreateHandle(&h);
            if (r >= 0)
                r = sceNpTrophyUnlockTrophy(ctx, h, i, &plat);
            if (h >= 0)
                sceNpTrophyDestroyHandle(h);
            if ((unsigned)r == 0x8055160fu) /* (sent again at the start: the system has it already) */
                continue;
            Platform_Log("SheepD3D: trophy %d: 0x%08x%s", i, (unsigned)r, plat >= 0 ? " (and the platinum)" : "");
        }
    }
    return 0;
}

void Platform_TrophyUnlock(int id)
{
    if (id >= TROPHIES)
        return;
    if (!s_started) {
        s_started = 1;
        s_wake = sceKernelCreateSema("sdw_trophy", 0, 0, 64, NULL);
        SceUID t = sceKernelCreateThread("sdw_trophy", TrophyMain, 0x10000100, 0x10000, 0, 0, NULL);
        int r = t >= 0 ? sceKernelStartThread(t, 0, NULL) : t;
        if (s_wake < 0 || r < 0) {
            Platform_Log("SheepD3D: trophies: no thread (0x%08x, 0x%08x)", (unsigned)s_wake, (unsigned)r);
            return;
        }
    }
    if (id < 0)
        return; /* only the set-up */
    __atomic_or_fetch(&s_pending, 1ull << id, __ATOMIC_ACQ_REL);
    if (s_wake >= 0)
        sceKernelSignalSema(s_wake, 1);
}
