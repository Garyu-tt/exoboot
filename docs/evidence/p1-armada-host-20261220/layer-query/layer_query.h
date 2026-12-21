/* SPDX-License-Identifier: MIT */
#ifndef P1_LAYER_QUERY_H
#define P1_LAYER_QUERY_H
#include <stdint.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

/* Zero in an ID field denotes unknown. A present property may itself be zero. */
enum P1Property {
    P1_CONNECTOR_CRTC, P1_ACTIVE, P1_PLANE_CRTC, P1_FB, P1_TYPE,
    P1_SRC_X, P1_SRC_Y, P1_SRC_W, P1_SRC_H,
    P1_CRTC_X, P1_CRTC_Y, P1_CRTC_W, P1_CRTC_H,
    P1_ROTATION, P1_NPROPS
};
enum P1Scope { P1_UNKNOWN, P1_CRTC_LAYER, P1_PLANE_LAYER };
enum P1Attachment { P1_UNMEASURED, P1_INACTIVE, P1_ROUTED };
struct P1Layer {
    uint32_t connector, crtc, candidate_plane;
    uint32_t surface_width, surface_height, mode_width, mode_height;
    uint32_t stream_state;
    enum P1Scope scope;
    enum P1Attachment routed;
    uint32_t present;
    uint64_t value[P1_NPROPS];
    /* Rotation, converted via advertised enum names. Zero means unknown. */
    uint32_t transform;
};
#define P1_PRESENT(index) (UINT32_C(1) << (index))
/* Call under sole display ownership with the current producer identity.
 * Return 1 for two consistent observations, possibly incomplete. */
int p1_layer_query(EGLDisplay display, EGLStreamKHR stream, EGLSurface surface,
                   PFNEGLQUERYSTREAMKHRPROC query_stream, struct P1Layer *result);
#endif
