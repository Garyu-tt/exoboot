/* SPDX-License-Identifier: MIT */
#ifndef P1_NATIVE_PRESENTER_GEOMETRY_H
#define P1_NATIVE_PRESENTER_GEOMETRY_H
#include <stdint.h>

typedef struct P1PresenterGeometry {
    unsigned frame_width, frame_height, width, height, rotation;
    double scale, offset_x, offset_y;
} P1PresenterGeometry;

/* All logical positions have a top-left origin. Rotation is clockwise in
 * native output pixels and never modifies guest resources. */
int p1_presenter_geometry(P1PresenterGeometry *, unsigned frame_width,
                         unsigned frame_height, unsigned logical_width,
                         unsigned logical_height, unsigned rotation);
void p1_presenter_quad(const P1PresenterGeometry *, double x, double y,
                       double width, double height, float positions[8]);
/* Returns zero in letterboxes/outside the output. Useful for native absolute
 * pointer backends; does not alter standard guest input drivers. */
int p1_presenter_unproject(const P1PresenterGeometry *, double native_x,
                           double native_y, double *logical_x, double *logical_y);
double p1_presenter_signed_position(uint32_t);
#endif
