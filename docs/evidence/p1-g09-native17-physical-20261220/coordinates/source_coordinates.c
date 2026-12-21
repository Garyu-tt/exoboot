/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Test coordinates only. These stubs copy numeric vertex data while alive.
 * No GL library, GPU, display, texture data or frame is used. */
#include "native-presenter-geometry.h"
#include "virtio_gpu_virgl.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { WIDTH=1280, HEIGHT=720, GL_TEXTURE_2D=1, GL_TRIANGLE_STRIP=2,
       GL_FLOAT=3, GL_FALSE=0, VIRGL_RESOURCE_Y_0_TOP=1 };
typedef struct { int opaque; } NativeState;
typedef struct { SkrVirglTexture source; unsigned texture; int opaque; } ImportedImage;
static float attr[2][8];
static int calls;
static void glBindTexture(unsigned target, unsigned texture) {
    calls = (target == GL_TEXTURE_2D && texture == 7) ? 1 : -1;
}
static void glUniform1f(int location, float opacity) {
    calls = (calls == 1 && location == 12 && opacity == 1.0f) ? 2 : -1;
}
static void glVertexAttribPointer(unsigned index, int n, int type, int normalize,
                                  int stride, const float *values) {
    if (index >= 2 || n != 2 || type != GL_FLOAT || normalize || stride ||
        calls != (int)index+2) { calls = -1; return; }
    memcpy(attr[index], values, sizeof attr[index]);
    ++calls;
}
static void glDrawArrays(int mode, int first, int count) {
    calls = (mode == GL_TRIANGLE_STRIP && first == 0 && count == 4 && calls == 4) ? 5 : -1;
}

/* REVIEWED_FUNCTIONS */

/* Shader has gl_Position.w = 1. Sample either half of the same triangle strip. */
static double mix_at(const float *a, double u, double v) {
    if (u+v <= 1) return (1-u-v)*a[0] + u*a[2] + v*a[4];
    return (u+v-1)*a[6] + (1-u)*a[4] + (1-v)*a[2];
}

/* Returns the RGB byte offset associated with each logical coordinate.
 * The array stores indices only. It contains no colour or image data. */
int coordinate_test(unsigned tw, unsigned th, unsigned left, unsigned top, unsigned flags,
                    uint32_t *offsets, size_t count) {
    unsigned fw, fh, rotation;
    NativeState s = {.opaque=12};
    P1PresenterGeometry g;
    ImportedImage image = {.texture=7, .source={.width=tw,.height=th,.flags=flags}};
    SkrVirtioGpuRect source = {left, top, WIDTH, HEIGHT};
    if (!offsets || count != WIDTH*HEIGHT || flags>1 || tw>16384 || th>16384 ||
        !valid_rect(&image.source,source) ||
        !parse_options("720x1280:90",&fw,&fh,&rotation) ||
        fw != HEIGHT || fh != WIDTH || rotation != 90) return 1;
    if (!p1_presenter_geometry(&g,fw,fh,source.width,source.height,rotation) ||
        g.scale != 1.0 || g.offset_x != 0.0 || g.offset_y != 0.0) return 2;
    draw_image(&s,&image,&g,source,0,0,source.width,source.height,1);
    if (calls != 5) return 3;
    for (unsigned y=0; y<HEIGHT; ++y) {
        for (unsigned x=0; x<WIDTH; ++x) {
            double u=(x+.5)/WIDTH, v=(y+.5)/HEIGHT;
            double px=(1+mix_at(attr[0],u,v))*fw/2;
            double py=(1+mix_at(attr[0]+1,u,v))*fh/2; /* GL bottom origin */
            if (fabs(px-(719.5-y))>1e-8 || fabs(py-(1279.5-x))>1e-8) return 4;
            unsigned col=(unsigned)floor(px), row=fh-1-(unsigned)floor(py);
            if (col != 719-y || row != x) return 5;
            double lx,ly;
            if (!p1_presenter_unproject(&g,col+.5,row+.5,&lx,&ly) ||
                lx != x+.5 || ly != y+.5) return 6;
            double sx=mix_at(attr[1],u,v)*tw, sy=mix_at(attr[1]+1,u,v)*th;
            unsigned tx=left+x, ty=flags ? th-1-(top+y) : top+y;
            if (floor(sx) != tx || floor(sy) != ty) return 7;
            offsets[y*WIDTH+x] = (row*fw+col)*3;
        }
    }
    return 0;
}
