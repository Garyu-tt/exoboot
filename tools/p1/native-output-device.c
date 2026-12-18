/* SPDX-License-Identifier: MIT */
#include "native-output-device.h"
#include "nvgldemo.h"
#include <errno.h>
#include <stdio.h>

static P1NativeOutputDevice *owner;
static int opened_once;

int p1_native_output_device_open(P1NativeOutputDevice *out, unsigned w, unsigned h) {
    if (!out || owner || opened_once || out->ready || !w || !h || w > 4096 || h > 4096) {
        errno = EINVAL;
        return 0;
    }
    *out = (P1NativeOutputDevice){0};
    owner = out;
    opened_once = 1;
    char name[] = "exoboot-native-presenter";
    char current[] = "-currentmode", size[] = "-windowsize";
    char width[16], height[16];
    snprintf(width, sizeof width, "%u", w);
    snprintf(height, sizeof height, "%u", h);
    /* -currentmode must be the first option for the original 2019 parser. */
    char *args[] = {name, current, size, width, height, NULL};
    int count = 5;
    if (!eglBindAPI(EGL_OPENGL_ES_API) ||
        !NvGlDemoInitialize(&count, args, name, 2, 0, 0)) return 0;
    if (demoState.display == EGL_NO_DISPLAY || demoState.surface == EGL_NO_SURFACE ||
        demoState.context == EGL_NO_CONTEXT || demoState.stream == EGL_NO_STREAM_KHR ||
        demoState.width != (int)w || demoState.height != (int)h) {
        errno = EINVAL;
        return 0;
    }
    out->display = demoState.display;
    out->surface = demoState.surface;
    out->context = demoState.context;
    out->stream = demoState.stream;
    out->width = w;
    out->height = h;
    out->ready = 1;
    return 1;
}

void p1_native_output_device_close(P1NativeOutputDevice *out) {
    if (!out || owner != out) return;
    (void)eglBindAPI(EGL_OPENGL_ES_API);
    NvGlDemoShutdown();
    *out = (P1NativeOutputDevice){0};
    owner = NULL;
}
