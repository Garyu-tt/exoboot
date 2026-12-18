/* SPDX-License-Identifier: MIT */
#include "native-presenter-geometry.h"
#include <math.h>
#include <stddef.h>

int p1_presenter_geometry(P1PresenterGeometry *g, unsigned fw, unsigned fh,
                         unsigned w, unsigned h, unsigned rotation) {
    if (!g || !fw || !fh || !w || !h || fw > 4096 || fh > 4096 ||
        w > 16384 || h > 16384 ||
        (rotation != 0 && rotation != 90 && rotation != 180 && rotation != 270)) return 0;
    unsigned rw = rotation == 90 || rotation == 270 ? h : w;
    unsigned rh = rotation == 90 || rotation == 270 ? w : h;
    double scale = fmin((double)fw / rw, (double)fh / rh);
    *g = (P1PresenterGeometry){fw, fh, w, h, rotation, scale,
        ((double)fw - rw * scale) * 0.5, ((double)fh - rh * scale) * 0.5};
    return 1;
}

static void project(const P1PresenterGeometry *g, double x, double y, float *p) {
    double rx = x, ry = y;
    if (g->rotation == 90) { rx = g->height - y; ry = x; }
    else if (g->rotation == 180) { rx = g->width - x; ry = g->height - y; }
    else if (g->rotation == 270) { rx = y; ry = g->width - x; }
    p[0] = (float)(2 * (g->offset_x + rx * g->scale) / g->frame_width - 1);
    p[1] = (float)(1 - 2 * (g->offset_y + ry * g->scale) / g->frame_height);
}

void p1_presenter_quad(const P1PresenterGeometry *g, double x, double y,
                       double w, double h, float p[8]) {
    project(g, x, y, p);
    project(g, x + w, y, p + 2);
    project(g, x, y + h, p + 4);
    project(g, x + w, y + h, p + 6);
}

int p1_presenter_unproject(const P1PresenterGeometry *g, double x, double y,
                           double *lx, double *ly) {
    if (!g || !lx || !ly || !isfinite(x) || !isfinite(y) || g->scale <= 0) return 0;
    double rx = (x - g->offset_x) / g->scale;
    double ry = (y - g->offset_y) / g->scale;
    double a = rx, b = ry;
    if (g->rotation == 90) { a = ry; b = g->height - rx; }
    else if (g->rotation == 180) { a = g->width - rx; b = g->height - ry; }
    else if (g->rotation == 270) { a = g->width - ry; b = rx; }
    if (a < 0 || a >= g->width || b < 0 || b >= g->height) return 0;
    *lx = a; *ly = b;
    return 1;
}

double p1_presenter_signed_position(uint32_t value) {
    return value <= INT32_MAX ? (double)value : (double)value - 4294967296.0;
}
