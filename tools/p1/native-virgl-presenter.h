/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef P1_NATIVE_VIRGL_PRESENTER_H
#define P1_NATIVE_VIRGL_PRESENTER_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "virtio_gpu_virgl.h"

typedef enum P1NativeCaptureStatus {
    P1_CAPTURE_OFF, P1_CAPTURE_WAITING, P1_CAPTURE_ARMED,
    P1_CAPTURE_COMPLETE, P1_CAPTURE_FAILED
} P1NativeCaptureStatus;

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
    P1NativeCaptureStatus capture_status;
    int capture_error;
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

/* Optional one-shot evidence on this live presenter. Configure outside any
 * callback with a caller-owned 0700 directory fd. Storage/partial files are
 * reserved now, without reading pixels. The fd is duplicated, not borrowed.
 * signal_request=1 installs SIGUSR2 only if unowned/unblocked; its handler
 * merely sets a flag. Otherwise call request() on the serialized owner thread.
 * The next successful RESOURCE callback after the request publishes frame.ppm
 * and frame.json without overwrite. Clear/cursor callbacks never consume it.
 * Only the final JSON plus COMPLETE/log confirms publication. Partial files
 * are not evidence. One accepted configuration per presenter; no rearming.
 * Requires the existing outer driver watchdog. Readback is synchronous and
 * must not be used for performance measurement or physical-panel claims. */
int p1_native_presenter_capture_configure(P1NativePresenter *, int directory_fd,
                                          int signal_request);
int p1_native_presenter_capture_request(P1NativePresenter *);

#endif
