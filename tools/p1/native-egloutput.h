/* SPDX-License-Identifier: MIT
 * Optional native output for the P1 qualification probe. This is host code.
 * The unchanged NVIDIA nvgldemo EGLDevice backend owns display and stream.
 */
#ifndef P1_NATIVE_EGLOUTPUT_H
#define P1_NATIVE_EGLOUTPUT_H
#include <stddef.h>
#include <stdint.h>
typedef struct P1NativeOutput {
    void *display;
    unsigned width, height;
    int ready;
} P1NativeOutput;
typedef struct P1NativeOutputFrame {
    const unsigned char *pixels;
    size_t bytes;
    uint64_t producer_frame, consumer_frame;
    unsigned mismatched_pixels;
    int swapped, counters_valid;
} P1NativeOutputFrame;
int p1_native_output_open(P1NativeOutput *);
/* Import an existing GPU image. expected is used only for readback validation,
 * never uploaded or used as the source of the displayed frame. */
int p1_native_output_present(P1NativeOutput *, uintptr_t image,
                            const unsigned char *expected,
                            unsigned source_width, unsigned source_height,
                            P1NativeOutputFrame *);
int p1_native_output_close(P1NativeOutput *);
#endif

