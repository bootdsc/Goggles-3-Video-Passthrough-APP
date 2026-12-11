// omxprobe — list OMX components on the Goggles 3 and print a component's port settings.
// Read-only: components are opened and closed in the Loaded state only (no Idle, no
// buffers, no display plane). Uses the standard OpenMAX IL core API from
// /system/lib64/libOmxCore.so with the Khronos headers in ../include (Khronos licence).
//
//   omxprobe                 list components, then probe the two overlay renderers
//   omxprobe NAME [NAME...]  probe the named components
#include <stdio.h>
#include <string.h>
#include "OMX_Core.h"
#include "OMX_Component.h"

#include <stdlib.h>
static unsigned g_ver[4] = {1, 0, 0, 0};   // DJI components accept 1.0.0.0 only (2026-12-10)   // OMXV=maj.min.rev.step overrides
#define INIT(p) do { memset(&(p), 0, sizeof(p)); (p).nSize = sizeof(p); \
    (p).nVersion.s.nVersionMajor = g_ver[0]; (p).nVersion.s.nVersionMinor = g_ver[1]; \
    (p).nVersion.s.nRevision = g_ver[2]; (p).nVersion.s.nStep = g_ver[3]; } while (0)

static OMX_ERRORTYPE on_event(OMX_HANDLETYPE h, OMX_PTR app, OMX_EVENTTYPE e,
                              OMX_U32 d1, OMX_U32 d2, OMX_PTR data) {
    (void)h; (void)app; (void)data;
    printf("  event %d d1=0x%x d2=0x%x\n", (int)e, (unsigned)d1, (unsigned)d2);
    return OMX_ErrorNone;
}
static OMX_ERRORTYPE on_empty(OMX_HANDLETYPE h, OMX_PTR a, OMX_BUFFERHEADERTYPE *b) {
    (void)h; (void)a; (void)b; return OMX_ErrorNone;
}
static OMX_ERRORTYPE on_fill(OMX_HANDLETYPE h, OMX_PTR a, OMX_BUFFERHEADERTYPE *b) {
    (void)h; (void)a; (void)b; return OMX_ErrorNone;
}
static OMX_CALLBACKTYPE cbs = { on_event, on_empty, on_fill };

static void probe(const char *name) {
    OMX_HANDLETYPE h = NULL;
    OMX_ERRORTYPE r = OMX_GetHandle(&h, (OMX_STRING)name, NULL, &cbs);
    printf("== %s: GetHandle 0x%x\n", name, (unsigned)r);
    if (r != OMX_ErrorNone || !h) return;
    OMX_STATETYPE st = OMX_StateInvalid;
    OMX_GetState(h, &st);
    printf("  state %d\n", (int)st);
    for (OMX_U32 port = 0; port < 4; port++) {
        OMX_PARAM_PORTDEFINITIONTYPE d; INIT(d); d.nPortIndex = port;
        r = OMX_GetParameter(h, OMX_IndexParamPortDefinition, &d);
        if (r != OMX_ErrorNone) { printf("  port %u: GetParameter 0x%x\n", (unsigned)port, (unsigned)r); continue; }
        printf("  port %u: dir=%s enabled=%d domain=%d bufs actual=%u min=%u size=%u align=%u contiguous=%d\n",
               (unsigned)port, d.eDir == OMX_DirInput ? "in" : "out", d.bEnabled, d.eDomain,
               (unsigned)d.nBufferCountActual, (unsigned)d.nBufferCountMin, (unsigned)d.nBufferSize,
               (unsigned)d.nBufferAlignment, d.bBuffersContiguous);
        if (d.eDomain == OMX_PortDomainVideo)
            printf("    video %ux%u stride=%d slice=%u fps=%u color=0x%x comp=%d mime=%s\n",
                   (unsigned)d.format.video.nFrameWidth, (unsigned)d.format.video.nFrameHeight,
                   (int)d.format.video.nStride, (unsigned)d.format.video.nSliceHeight,
                   (unsigned)d.format.video.xFramerate, (unsigned)d.format.video.eColorFormat,
                   (int)d.format.video.eCompressionFormat,
                   d.format.video.cMIMEType ? d.format.video.cMIMEType : "-");
        else if (d.eDomain == OMX_PortDomainImage)
            printf("    image %ux%u stride=%d color=0x%x\n",
                   (unsigned)d.format.image.nFrameWidth, (unsigned)d.format.image.nFrameHeight,
                   (int)d.format.image.nStride, (unsigned)d.format.image.eColorFormat);
    }
    r = OMX_FreeHandle(h);
    printf("  FreeHandle 0x%x\n", (unsigned)r);
}

int main(int argc, char **argv) {
    const char *v = getenv("OMXV");
    if (v) sscanf(v, "%u.%u.%u.%u", &g_ver[0], &g_ver[1], &g_ver[2], &g_ver[3]);
    printf("struct version %u.%u.%u.%u, PORTDEFINITION size %zu\n", g_ver[0], g_ver[1], g_ver[2], g_ver[3],
           sizeof(OMX_PARAM_PORTDEFINITIONTYPE));
    OMX_ERRORTYPE r = OMX_Init();
    printf("OMX_Init 0x%x\n", (unsigned)r);
    if (r != OMX_ErrorNone) return 1;
    if (argc < 2 && !getenv("OMXQUIET")) {
        char name[OMX_MAX_STRINGNAME_SIZE];
        for (OMX_U32 i = 0; i < 400; i++) {
            if (OMX_ComponentNameEnum(name, sizeof name, i) != OMX_ErrorNone) break;
            printf("component %u: %s\n", (unsigned)i, name);
        }
        probe("OMX.dji.iv_renderer.yuv.overlay");
        probe("OMX.dji.iv_renderer.rgb.overlay");
    } else {
        for (int i = 1; i < argc; i++) probe(argv[i]);
    }
    OMX_Deinit();
    return 0;
}
