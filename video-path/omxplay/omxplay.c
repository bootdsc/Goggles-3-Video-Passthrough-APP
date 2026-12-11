// omxplay — first-light player for the Goggles 3: shows an NV12 still on one eye through
// DJI's own renderer component (OMX.dji.iv_renderer.yuv.liveview), from our own process.
// Standard OpenMAX IL client; DJI components used by name. Struct version must be 1.0.0.0.
//
//   omxplay FILE.nv12 W H [eye=0] [seconds=10] [fps=60]
//
// eye: 0 = left, 1 = right (OMX_IndexParamActiveStream, as DJI's pipe builder sets "index").
// Safety: every wait has a timeout; a watchdog alarm exits the process if anything hangs
// (the display layer is released when the process exits). Frame data stays in RAM.
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "OMX_Core.h"
#include "OMX_Component.h"

#define INIT(p) do { memset(&(p), 0, sizeof(p)); (p).nSize = sizeof(p); \
    (p).nVersion.s.nVersionMajor = 1; (p).nVersion.s.nVersionMinor = 0; \
    (p).nVersion.s.nRevision = 0; (p).nVersion.s.nStep = 0; } while (0)
#define MAXBUF 16

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int g_state_done = -1;            // last state reached via CmdComplete
static int g_error;
static OMX_BUFFERHEADERTYPE *g_free[MAXBUF];
static int g_nfree;
static unsigned long g_done;

static OMX_ERRORTYPE on_event(OMX_HANDLETYPE h, OMX_PTR app, OMX_EVENTTYPE e,
                              OMX_U32 d1, OMX_U32 d2, OMX_PTR data) {
    (void)h; (void)app; (void)data;
    pthread_mutex_lock(&mu);
    if (e == OMX_EventCmdComplete && d1 == OMX_CommandStateSet) g_state_done = (int)d2;
    if (e == OMX_EventError) { g_error = (int)d1; }
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mu);
    printf("event %d d1=0x%x d2=0x%x\n", (int)e, (unsigned)d1, (unsigned)d2);
    fflush(stdout);
    return OMX_ErrorNone;
}
static OMX_ERRORTYPE on_empty(OMX_HANDLETYPE h, OMX_PTR a, OMX_BUFFERHEADERTYPE *b) {
    (void)h; (void)a;
    pthread_mutex_lock(&mu);
    if (g_nfree < MAXBUF) g_free[g_nfree++] = b;
    g_done++;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mu);
    return OMX_ErrorNone;
}
static OMX_ERRORTYPE on_fill(OMX_HANDLETYPE h, OMX_PTR a, OMX_BUFFERHEADERTYPE *b) {
    (void)h; (void)a; (void)b; return OMX_ErrorNone;
}
static OMX_CALLBACKTYPE cbs = { on_event, on_empty, on_fill };

static int wait_state(int st, int ms) {
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += ms / 1000; t.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (t.tv_nsec >= 1000000000L) { t.tv_sec++; t.tv_nsec -= 1000000000L; }
    pthread_mutex_lock(&mu);
    while (g_state_done != st && !g_error)
        if (pthread_cond_timedwait(&cv, &mu, &t)) break;
    int ok = (g_state_done == st);
    pthread_mutex_unlock(&mu);
    printf("wait state %d: %s (error 0x%x)\n", st, ok ? "ok" : "TIMEOUT/ERROR", g_error);
    return ok;
}

// DJI's hardware layer must be initialised in our process before the renderer starts
// (the renderer registers the display device, which needs the HAL's lock; without this it
// crashed in init() on a null device handle). Same one-entry table the UI's
// libdisp_eng.so passes: {device path, attach, detach}, terminated by a null path.
typedef struct { const char *path; void *attach; void *detach; } hal_entry_t;
extern int duss_hal_initialize(hal_entry_t *table);
extern int duss_hal_attach_disp(void);
extern int duss_hal_detach_disp(void);
static hal_entry_t g_hal_table[] = {
    { "/dev/dji_display", (void *)duss_hal_attach_disp, (void *)duss_hal_detach_disp },
    { 0, 0, 0 },
};

static void on_alarm(int s) { (void)s; const char m[] = "watchdog: exiting\n"; write(1, m, sizeof m - 1); _exit(3); }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: omxplay FILE.nv12 W H [eye] [seconds] [fps]\n"); return 2; }
    const char *path = argv[1];
    int w = atoi(argv[2]), h = atoi(argv[3]);
    int eye = argc > 4 ? atoi(argv[4]) : 0;
    int secs = argc > 5 ? atoi(argv[5]) : 10;
    int fps = argc > 6 ? atoi(argv[6]) : 60;
    setvbuf(stdout, NULL, _IONBF, 0);   // keep output even if a DJI library crashes us
    signal(SIGALRM, on_alarm);
    alarm(secs + 25);
    printf("duss_hal_initialize %d\n", duss_hal_initialize(g_hal_table));

    size_t fsz = (size_t)w * h * 3 / 2;
    unsigned char *img = malloc(fsz);
    FILE *f = fopen(path, "rb");
    if (!f || fread(img, 1, fsz, f) != fsz) { fprintf(stderr, "cannot read %zu bytes from %s\n", fsz, path); return 1; }
    fclose(f);

    OMX_ERRORTYPE r = OMX_Init();
    printf("OMX_Init 0x%x\n", (unsigned)r);
    OMX_HANDLETYPE hd = NULL;
    r = OMX_GetHandle(&hd, (OMX_STRING)"OMX.dji.iv_renderer.yuv.liveview", NULL, &cbs);
    printf("GetHandle 0x%x\n", (unsigned)r);
    if (r || !hd) return 1;

    OMX_PARAM_U32TYPE as; INIT(as); as.nPortIndex = 0; as.nU32 = (OMX_U32)eye;
    r = OMX_SetParameter(hd, OMX_IndexParamActiveStream, &as);
    printf("set eye %d (ActiveStream) 0x%x\n", eye, (unsigned)r);

    OMX_PARAM_PORTDEFINITIONTYPE pd; INIT(pd); pd.nPortIndex = 0;
    OMX_GetParameter(hd, OMX_IndexParamPortDefinition, &pd);
    pd.format.video.nFrameWidth = w; pd.format.video.nFrameHeight = h;
    pd.format.video.nStride = w; pd.format.video.nSliceHeight = h;
    pd.format.video.eColorFormat = OMX_COLOR_FormatYUV420SemiPlanar;
    pd.format.video.xFramerate = (OMX_U32)fps << 16;
    r = OMX_SetParameter(hd, OMX_IndexParamPortDefinition, &pd);
    INIT(pd); pd.nPortIndex = 0; OMX_GetParameter(hd, OMX_IndexParamPortDefinition, &pd);
    printf("port: set 0x%x -> %ux%u stride %d slice %u bufs %u size %u\n", (unsigned)r,
           (unsigned)pd.format.video.nFrameWidth, (unsigned)pd.format.video.nFrameHeight,
           (int)pd.format.video.nStride, (unsigned)pd.format.video.nSliceHeight,
           (unsigned)pd.nBufferCountActual, (unsigned)pd.nBufferSize);
    int nb = pd.nBufferCountActual > MAXBUF ? MAXBUF : (int)pd.nBufferCountActual;
    OMX_BUFFERHEADERTYPE *bufs[MAXBUF] = {0};

    r = OMX_SendCommand(hd, OMX_CommandStateSet, OMX_StateIdle, NULL);
    printf("-> Idle 0x%x\n", (unsigned)r);
    int nalloc = 0;
    for (int i = 0; i < nb; i++) {
        r = OMX_AllocateBuffer(hd, &bufs[i], 0, NULL, pd.nBufferSize);
        printf("AllocateBuffer %d: 0x%x %p\n", i, (unsigned)r, r ? NULL : (void *)bufs[i]->pBuffer);
        if (r) break;
        nalloc++;
    }
    int ok = (nalloc == nb) && wait_state(OMX_StateIdle, 5000);
    if (ok) {
        r = OMX_SendCommand(hd, OMX_CommandStateSet, OMX_StateExecuting, NULL);
        printf("-> Executing 0x%x\n", (unsigned)r);
        ok = wait_state(OMX_StateExecuting, 5000);
    }
    if (ok) {
        pthread_mutex_lock(&mu);
        for (int i = 0; i < nb; i++) g_free[g_nfree++] = bufs[i];
        pthread_mutex_unlock(&mu);
        long period_us = 1000000L / (fps > 0 ? fps : 60);
        long frames = (long)secs * fps, sent = 0;
        struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
        while (sent < frames && !g_error) {
            OMX_BUFFERHEADERTYPE *b = NULL;
            pthread_mutex_lock(&mu);
            if (g_nfree > 0) b = g_free[--g_nfree];
            pthread_mutex_unlock(&mu);
            if (!b) {
                struct timespec nw; clock_gettime(CLOCK_MONOTONIC, &nw);
                if (nw.tv_sec - t0.tv_sec > secs + 2) { printf("no buffers returned: stopping\n"); break; }
                usleep(1000); continue;
            }
            size_t n = fsz < b->nAllocLen ? fsz : b->nAllocLen;
            memcpy(b->pBuffer, img, n);
            b->nOffset = 0; b->nFilledLen = (OMX_U32)n; b->nFlags = 0;
            b->nTimeStamp = (OMX_TICKS)(sent * period_us);
            r = OMX_EmptyThisBuffer(hd, b);
            if (r) { printf("EmptyThisBuffer 0x%x at frame %ld\n", (unsigned)r, sent); break; }
            sent++;
            struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
            long el = (now.tv_sec - t0.tv_sec) * 1000000L + (now.tv_nsec - t0.tv_nsec) / 1000;
            long due = sent * period_us;
            if (due > el) usleep((useconds_t)(due - el));
        }
        printf("sent %ld frames, returned %lu\n", sent, g_done);
        r = OMX_SendCommand(hd, OMX_CommandStateSet, OMX_StateIdle, NULL);
        printf("-> Idle 0x%x\n", (unsigned)r);
        wait_state(OMX_StateIdle, 5000);
    }
    r = OMX_SendCommand(hd, OMX_CommandStateSet, OMX_StateLoaded, NULL);
    printf("-> Loaded 0x%x\n", (unsigned)r);
    for (int i = 0; i < nalloc; i++) OMX_FreeBuffer(hd, 0, bufs[i]);
    wait_state(OMX_StateLoaded, 5000);
    r = OMX_FreeHandle(hd);
    printf("FreeHandle 0x%x\n", (unsigned)r);
    OMX_Deinit();
    return ok ? 0 : 1;
}
