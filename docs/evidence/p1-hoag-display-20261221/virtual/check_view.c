/* SPDX-License-Identifier: GPL-3.0-or-later */
/* CPU simulation of the patched draw calls. No displayed pixels. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "native-output-device.h"
#include "nvgldemo.h"
#include "hoag-virtual.h"
#include "cpu.inc"

#define CHECK(e) do { if (!(e)) { \
    fprintf(stderr, "FAIL line %d %s\n", __LINE__, #e); exit(1); } } while (0)

DummyState demoState;
static int mismatch, opens, shutdowns;
int eglBindAPI(int api) { return api == EGL_OPENGL_ES_API; }
int NvGlDemoInitialize(int *count, char **args, const char *name, int v, int a, int b) {
    static char token[4];
    CHECK(++opens==1 && *count==5 && name==args[0] && args[5]==NULL);
    CHECK(!strcmp(args[1],"-currentmode") && !strcmp(args[2],"-windowsize"));
    CHECK(!strcmp(args[3],"720") && !strcmp(args[4],"1280") && v==2 && !a && !b);
    demoState=(DummyState){token,token+1,token+2,token+3,
                           mismatch ? 1280 : 720, mismatch ? 720 : 1280};
    return 1;
}
void NvGlDemoShutdown(void) { ++shutdowns; }

typedef int GLsizei;
enum { GL_SCISSOR_TEST=10, GL_BLEND, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA,
       GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER, GL_LINEAR, GL_NEAREST };
static int enabled, scissor, viewport, filter_count, expected_filter;
static int clip[4];
static void glEnable(int what) { enabled |= 1 << what; }
static void glDisable(int what) { enabled &= ~(1 << what); }
static void glViewport(int x, int y, GLsizei w, GLsizei h) {
    CHECK(x==0 && y==0 && w==720 && h==1280);
    ++viewport;
}
static void glScissor(int x, int y, int w, int h) {
    CHECK(enabled == (1 << GL_SCISSOR_TEST));
    CHECK(x==clip[0] && y==clip[1] && w==clip[2] && h==clip[3]);
    ++scissor;
}
static void glBlendEquation(int op) { CHECK(op==GL_FUNC_ADD); }
static void glBlendFunc(int a, int b) { CHECK(a==GL_ONE && b==GL_ONE_MINUS_SRC_ALPHA); }
static void glTexParameteri(int target, int name, int filter) {
    CHECK(target==GL_TEXTURE_2D && calls==1);
    CHECK(name==(filter_count%2 ? GL_TEXTURE_MAG_FILTER : GL_TEXTURE_MIN_FILTER));
    CHECK(filter==(bound==8 ? GL_LINEAR : expected_filter));
    ++filter_count;
}
static int failure(NativeState *s, const char *why) { (void)s; (void)why; return 0; }

#include "resource.inc"
static int draw(NativeState *s) {
    calls=0; bound=0; scissor=0; viewport=0; filter_count=0;
#include "viewport.inc"
#include "draw.inc"
    return calls==5 && enabled==0 && viewport==1 && scissor==(s->cursor.texture!=0) &&
           filter_count==(s->cursor.texture ? 4 : 2);
}
static void advertise(Owner *out) {
#include "mode.inc"
}

static unsigned long anchors, cursor, inverse_points;
static P1PresenterGeometry g;
static void check_point(int x, int y, unsigned u, unsigned v, unsigned w,
                        unsigned h, unsigned tx, unsigned ty, unsigned tw,
                        unsigned th, unsigned flag, int flip) {
    double a=(u+.5)/w, b=(v+.5)/h;
    double px=(1+mix_at(attr[0],a,b))*360.;
    double py=(1-mix_at(attr[0]+1,a,b))*640.;
    CHECK(fabs(px-(x+.5)*9./16.)<.0001);
    CHECK(fabs(py-(flip ? 719.5-y : y+.5)*16./9.)<.0001);
    CHECK(floor(mix_at(attr[1],a,b)*tw)==tx+u);
    CHECK(floor(mix_at(attr[1]+1,a,b)*th)==(flag ? th-1-ty-v : ty+v));
    double lx,ly;
    int visible=x>=0 && y>=0 && x<WIDTH && y<HEIGHT;
    CHECK(p1_hoag_inverse(&g,flip,px,py,&lx,&ly)==visible);
    if (visible) CHECK(fabs(lx-x-.5)<.0001 && fabs(ly-y-.5)<.0001);
}

static void test_resource(NativeState *s, unsigned flag, int crop) {
    unsigned tx=crop ? 57 : 0, ty=crop ? 38 : 0;
    unsigned tw=crop ? 1399 : WIDTH, th=crop ? 811 : HEIGHT;
    s->scanout=(ImportedImage){.texture=7,.source={.width=tw,.height=th,.flags=flag}};
    s->crop=(SkrVirtioGpuRect){tx,ty,WIDTH,HEIGHT};
    s->cursor=(ImportedImage){0};
    expected_filter=crop ? GL_NEAREST : GL_LINEAR;
    CHECK(valid_rect(&s->scanout.source,s->crop));
    CHECK(draw(s) && bound==7);
    for (unsigned y=0;y<HEIGHT;++y) for (unsigned x=0;x<WIDTH;++x) {
        check_point((int)x,(int)y,x,y,WIDTH,HEIGHT,tx,ty,tw,th,flag,s->flip_y);
        ++anchors;
    }
    const int poses[][4]={{0,0,0,0},{1216,0,0,0},{0,656,0,0},{1279,719,63,63},
        {640,360,32,32},{-1,45,0,0},{0,0,63,63},{1279,719,0,0},{1280,720,0,0},{-66,-1,0,0}};
    s->cursor=(ImportedImage){.texture=8,.source={.width=64,.height=64,.flags=flag}};
    clip[0]=clip[1]=0; clip[2]=720; clip[3]=1280;
    for (size_t i=0;i<sizeof poses/sizeof *poses;++i) {
        const int *p=poses[i];
        s->pointer=(SkrVirtioGpuCursor){.x=(uint32_t)p[0],.y=(uint32_t)p[1],
                                       .hot_x=(uint32_t)p[2],.hot_y=(uint32_t)p[3]};
        CHECK(draw(s) && bound==8);
        CHECK(fabs((attr[0][2]-attr[0][0])*360.-36.)<.0001);
        CHECK(fabs(fabs(attr[0][1]-attr[0][5])*640.-1024./9.)<.0001);
        for (int j=0;j<64;++j) for (int k=0;k<64;++k) {
            check_point(p[0]-p[2]+k,p[1]-p[3]+j,(unsigned)k,(unsigned)j,
                        64,64,0,0,64,64,flag,s->flip_y);
            ++cursor;
        }
    }
}

static void test_inverse(int flip) {
    double u,v;
    for (unsigned y=0;y<1280;++y) for (unsigned x=0;x<720;++x) {
        CHECK(p1_hoag_inverse(&g,flip,x+.5,y+.5,&u,&v));
        CHECK(fabs(u-(2*x+1)*8./9.)<1e-10);
        CHECK(fabs(v-(flip ? 2559-2*y : 2*y+1)*9./32.)<1e-10);
        ++inverse_points;
    }
    CHECK(!p1_hoag_inverse(&g,flip,720.,0.,&u,&v));
    CHECK(!p1_hoag_inverse(&g,flip,0.,1280.,&u,&v));
    CHECK(!p1_hoag_inverse(&g,flip,NAN,1.,&u,&v));
    CHECK(p1_hoag_inverse(&g,flip,0.,0.,&u,&v));
}

/* One-dimensional ideal filter footprint. No GL precision claim. */
static void coverage(void) {
    int linear[1280]={0}, nearest[1280]={0}, count=0;
    for (int i=0;i<720;++i) {
        int n=(2*i+1)*1280, den=1440;
        nearest[n/den]=1;
        int left=(n-den/2)/den;
        linear[left]=1;
        if ((n-den/2)%den && left+1<1280) linear[left+1]=1;
    }
    for (int x=0;x<1280;++x) { CHECK(linear[x]); count+=nearest[x]; }
    CHECK(count==720);
}

int main(int argc, char **argv) {
    CHECK(argc==2);
    Owner owner={0};
    int flip;
    mismatch=!strcmp(argv[1],"bad-size");
    CHECK(mismatch || !strcmp(argv[1],"wide") || !strcmp(argv[1],"wide-y"));
    CHECK(p1_hoag_options(!strcmp(argv[1],"wide-y") ? "720x1280:0:wide-y" :
                           "720x1280:0:wide",&flip));
    CHECK(flip==(!strcmp(argv[1],"wide-y")));
    const char *invalid[]={NULL,"","720x1280:0","720x1280:90","1280x720:0","720x1280:270:wide",
                           "1280x720:0:wide","720x1280:0:wide-y ","720x1280:0:wide:wide"};
    for (size_t i=0;i<sizeof invalid/sizeof *invalid;++i) CHECK(!p1_hoag_options(invalid[i],&flip));
    NativeState s={.opaque=12,.owner=&owner,.flip_y=flip};
    int ok=p1_native_output_device_open(&s.native,P1_LCD_W,P1_LCD_H);
    if (mismatch) {
        CHECK(!ok && errno==EINVAL && !s.native.ready && opens==1);
        p1_native_output_device_close(&s.native);
        CHECK(shutdowns==1);
        puts("PASS rejected returned 1280x720 surface");
        return 0;
    }
    CHECK(ok && s.native.ready && s.native.width==720 && s.native.height==1280);
    advertise(&owner);
    CHECK(owner.sink.displays[0].width==1280 && owner.sink.displays[0].height==720);
    CHECK(!p1_hoag_view(&g,1280,720,1280,720,0) && !p1_hoag_view(&g,720,1280,1280,720,90));
    CHECK(!p1_hoag_view(&g,720,1280,0,720,0));
    CHECK(p1_hoag_view(&g,720,1280,WIDTH,HEIGHT,0) && g.scale==1);
    test_inverse(flip);
    coverage();
    for (unsigned f=0;f<2;++f) for (int crop=0;crop<2;++crop) test_resource(&s,f,crop);
    /* 4:3 and 2:1 alternate scanouts should leave symmetric side or top bars. */
    s.scanout.source.width=s.crop.width=960; s.scanout.source.height=s.crop.height=720;
    s.crop.x=s.crop.y=0; expected_filter=GL_LINEAR;
    clip[0]=90; clip[1]=0; clip[2]=540; clip[3]=1280;
    CHECK(draw(&s));
    s.scanout.source.width=s.crop.width=1440;
    clip[0]=0; clip[1]=71; clip[2]=720; clip[3]=1138;
    CHECK(draw(&s));
    /* Pixel centers exactly on a near/far edge are distinct. */
    s.scanout.source.width=s.crop.width=1264;
    clip[0]=4; clip[1]=0; clip[2]=711; clip[3]=1280;
    CHECK(draw(&s) && p1_hoag_view(&g,720,1280,1264,720,0));
    double u,v;
    for (int col=0;col<720;++col)
        CHECK(p1_hoag_inverse(&g,flip,col+.5,640.,&u,&v)==(col>=4 && col<715));
    s.scanout.source.width=s.crop.width=4096;
    s.scanout.source.height=s.crop.height=2259;
    clip[0]=0; clip[1]=flip ? 12 : 13; clip[2]=720; clip[3]=1255;
    CHECK(draw(&s) && p1_hoag_view(&g,720,1280,4096,2259,0));
    for (int row=0;row<1280;++row)
        CHECK(p1_hoag_inverse(&g,flip,360.,1279.5-row,&u,&v)==
              (row>=clip[1] && row<clip[1]+clip[3]));
    p1_native_output_device_close(&s.native);
    CHECK(shutdowns==1 && !s.native.ready);
    CHECK(anchors==3686400 && cursor==163840 && inverse_points==921600);
    printf("PASS mode=%s viewport=720x1280 view=1280x720 Y=0,1 crop=0,1 edges=2000 "
           "mapped=%lu cursor=%lu inverse=%lu linear_columns=1280 nearest_columns=720\n",
           argv[1],anchors,cursor,inverse_points);
    return 0;
}
