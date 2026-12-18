/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef P1_NATIVE_VIRGL_PRESENTER_H
#define P1_NATIVE_VIRGL_PRESENTER_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "virtio_gpu_virgl.h"

typedef struct P1NativePresenter {
    void *state, *display;
    SkrVirglPresenter sink;
    unsigned native_width, native_height, rotation;
    uint64_t frames, producer_frame, consumer_frame;
    int failed;
    /* Successful native swaps, partitioned by the callback that requested
     * them. frames retains the total for existing consumers. A resource
     * presentation is not by itself proof of guest rendering or a desktop;
     * cursor redraws and reset/disable clears never increase resource_frames. */
    uint64_t resource_frames, cursor_frames, clear_frames;
} P1NativePresenter;

/* Explicit native producer geometry, clockwise rotation. Format W x H : R,
 * e.g. "720x1280:90". The display is advertised only after native init passes.
 * The caller keeps this object/log alive until the renderer has released all
 * resources and closed its borrowed EGL provider. Close this owner last.
 * Driver calls require an outer watchdog. No CPU image upload is used. */
int p1_native_presenter_open(P1NativePresenter *, const char *options, FILE *log);
int p1_native_presenter_close(P1NativePresenter *);

/* Qualification only, off by default. Captures the composed back buffer before
 * each swap into caller-owned memory. Enabling this is explicitly logged and
 * must not be used for desktop performance measurements. */
int p1_native_presenter_readback(P1NativePresenter *, unsigned char *, size_t);

#endif
