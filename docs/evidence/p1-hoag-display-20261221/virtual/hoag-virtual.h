/* SPDX-License-Identifier: MIT */
#ifndef P1_HOAG_VIRTUAL_H
#define P1_HOAG_VIRTUAL_H
#include "native-presenter-geometry.h"
#include <math.h>
#include <string.h>

/* This experimental presenter is a separate build. Only the normalized
 * virtual coordinates change. Keep the current mode, owner and viewport. */
enum { P1_LCD_W = 720, P1_LCD_H = 1280, P1_VIEW_W = 1280, P1_VIEW_H = 720 };

static inline int p1_hoag_options(const char *text, int *flip_y) {
    if (!text || !flip_y) return 0;
    if (!strcmp(text, "720x1280:0:wide")) *flip_y = 0;
    else if (!strcmp(text, "720x1280:0:wide-y")) *flip_y = 1;
    else return 0;
    return 1;
}

static inline int p1_hoag_view(P1PresenterGeometry *g, unsigned fw, unsigned fh,
                               unsigned w, unsigned h, unsigned rotation) {
    if (fw != P1_LCD_W || fh != P1_LCD_H || rotation) return 0;
    return p1_presenter_geometry(g, P1_VIEW_W, P1_VIEW_H, w, h, 0);
}

static inline int p1_hoag_linear(unsigned x, unsigned y, unsigned w, unsigned h,
                                 unsigned tw, unsigned th) {
    return !x && !y && w && h && w == tw && h == th;
}

/* Both the cursor and the resource pass here. Clip space is normalized.
 * Leave the texture's Y origin, hotspot and crop in resource coordinates. */
static inline void p1_hoag_quad(const P1PresenterGeometry *g, int flip_y,
                               double x, double y, double w, double h, float p[8]) {
    p1_presenter_quad(g, x, y, w, h, p);
    if (flip_y)
        for (int i = 1; i < 8; i += 2) p[i] = -p[i];
}

/* Round each half-open edge independently. Convert a top-first interval
 * to GL scissor rows after rounding. Reflection reverses this conversion. */
static inline void p1_hoag_clip(const P1PresenterGeometry *g, int flip_y, int *x, int *y,
                               int *w, int *h) {
    double left = fmax(0., g->offset_x * P1_LCD_W / P1_VIEW_W);
    double top = fmax(0., g->offset_y * P1_LCD_H / P1_VIEW_H);
    *x = (int)ceil(left - .5);
    int first = (int)ceil(top - .5);
    int end = (int)ceil(P1_LCD_H - top - .5);
    *y = flip_y ? first : P1_LCD_H - end;
    *w = (int)ceil(P1_LCD_W - left - .5) - *x;
    *h = end - first;
}

/* Continuous inverse for tests or a future absolute pointer adapter.
 * Existing guest input and evdev routing are unchanged. */
static inline int p1_hoag_inverse(const P1PresenterGeometry *g, int flip_y,
                                  double x, double y, double *u, double *v) {
    if (!(x >= 0 && x < P1_LCD_W && y >= 0 && y < P1_LCD_H)) return 0;
    double vx = x * P1_VIEW_W / P1_LCD_W;
    double vy = (flip_y ? P1_LCD_H - y : y) * P1_VIEW_H / P1_LCD_H;
    if (flip_y && y == 0) vy = nextafter((double)P1_VIEW_H, 0.);
    return p1_presenter_unproject(g, vx, vy, u, v);
}
#endif
