/* SPDX-License-Identifier: MIT */
#ifndef P1_NATIVE_OUTPUT_DEVICE_H
#define P1_NATIVE_OUTPUT_DEVICE_H

/* Native window-system ownership stays in Exoboot. No platform API enters
 * the guest, translator or portable VirtIO implementation. */
typedef struct P1NativeOutputDevice {
    void *display, *surface, *context, *stream;
    unsigned width, height;
    int ready;
} P1NativeOutputDevice;

/* One owner per process. Reuses the unchanged NVIDIA EGLDevice sample and
 * the current native display mode. width/height select the producer surface,
 * not a new mode or an SD configuration. Close also after an open failure. */
int p1_native_output_device_open(P1NativeOutputDevice *, unsigned, unsigned);
void p1_native_output_device_close(P1NativeOutputDevice *);

#endif
