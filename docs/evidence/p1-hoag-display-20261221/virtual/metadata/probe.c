/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Formatting only. The generated fragments are sealed by check_metadata.py. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "native-virgl-presenter.h"
#include "hoag-virtual.h"

typedef unsigned GLuint, EGLImageKHR;
typedef int GLint;
typedef struct { unsigned width, height; } P1NativeOutputDevice;
#include "types.inc"
#include "rect.inc"

static void imported(NativeState *s, const SkrVirglTexture *source) {
#include "import.inc"
}
static SkrVirtioGpuResult failure(NativeState *s, const char *reason) {
    (void)s;
    (void)reason;
    return SKR_VIRTIO_GPU_ERROR;
}
static SkrVirtioGpuResult frame(NativeState *s, PresentCause cause, int capture) {
    uint64_t produced = UINT64_C(4294967300) + s->owner->frames;
    uint64_t consumed = produced;
#include "frame.inc"
    return SKR_VIRTIO_GPU_OK;
}
static int metadata(NativeState *s, PresentCause cause) {
    NativeCapture *c = s->capture;
    struct timespec confirmed = {.tv_sec=124,.tv_nsec=7654321};
#include "size.inc"
    (void)header;
#include "metadata.inc"
    if (m < 1 || (size_t)m >= sizeof metadata) return 0;
#include "complete.inc"
    return fwrite(metadata, 1, (size_t)m, stdout) == (size_t)m;
}
static int run(P1NativePresenter *out, const char *options, unsigned flags,
               int cropped, PresentCause cause) {
    FILE *log = stdout;
    const char *vendor = "NVIDIA Corporation";
    const char *renderer = "NVIDIA Tegra X1 (rev B) (nvgpu)/integrated";
#include "init.inc"
    s->native = (P1NativeOutputDevice){w,h};
#include "open.inc"
    NativeCapture storage = {.requested={123,987654321},.rgba_bytes=(size_t)w*h*4};
    NativeCapture *c = &storage;
    s->capture = c;
    int signal_request = 1;
    /* Supply a fixed synthetic scalar to the log formatter. No system call. */
#define getpid() 73
#include "configured.inc"
#undef getpid
    if (frame(s,PRESENT_DISABLE,0) != SKR_VIRTIO_GPU_OK) return 0;
    s->scanout.source = (SkrVirglTexture){4,91,2,1,cropped ? 1399u : 1280u,
                                        cropped ? 811u : 720u,flags};
    s->crop = (SkrVirtioGpuRect){cropped ? 57u : 0u,cropped ? 38u : 0u,1280,720};
    if (!valid_rect(&s->scanout.source,s->crop) ||
        p1_hoag_linear(s->crop.x,s->crop.y,s->crop.width,s->crop.height,
                       s->scanout.source.width,s->scanout.source.height) != !cropped) return 0;
    imported(s,&s->scanout.source);
    if (frame(s,PRESENT_SCANOUT,0) != SKR_VIRTIO_GPU_OK) return 0;
#include "request.inc"
    s->cursor.source = (SkrVirglTexture){5,92,2,1,64,64,1};
    imported(s,&s->cursor.source);
    if (frame(s,PRESENT_CURSOR,0) != SKR_VIRTIO_GPU_OK ||
        frame(s,cause,1) != SKR_VIRTIO_GPU_OK) return 0;
    return metadata(s,cause);
}
int main(int argc, char **argv) {
    if (argc != 5 || (strcmp(argv[2],"0") && strcmp(argv[2],"1")) ||
        (strcmp(argv[3],"0") && strcmp(argv[3],"1")) ||
        (strcmp(argv[4],"scanout") && strcmp(argv[4],"flush"))) return 2;
    P1NativePresenter out = {0};
    int ok = run(&out,argv[1],argv[2][0]-'0',argv[3][0]-'0',
                 !strcmp(argv[4],"flush") ? PRESENT_FLUSH : PRESENT_SCANOUT);
    free(out.state);
    return ok ? 0 : 2;
}
