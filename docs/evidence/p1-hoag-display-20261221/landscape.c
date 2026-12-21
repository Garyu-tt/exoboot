/* SPDX-License-Identifier: GPL-3.0-or-later */
/* CPU tests. All raster coordinates here refer to pixel centers. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "native-output-device.h"
#include "nvgldemo.h"
#include "reviewed.inc"

#define CHECK(e) do { if (!(e)) { \
    fprintf(stderr, "FAIL line %d %s\n", __LINE__, #e); exit(1); } } while (0)

DummyState demoState;
static int mismatch, missing, initializations, shutdowns;
int eglBindAPI(int api) { return api == EGL_OPENGL_ES_API; }
int NvGlDemoInitialize(int *count, char **args, const char *name, int v, int a, int b) {
    static char objects[4];
    CHECK(++initializations==1 && *count==5 && name==args[0] && args[5]==NULL);
    CHECK(strcmp(args[1],"-currentmode")==0 && strcmp(args[2],"-windowsize")==0);
    CHECK(strcmp(args[3],"1280")==0 && strcmp(args[4],"720")==0);
    CHECK(v==2 && !a && !b);
    demoState=(DummyState){objects,objects+1,objects+2,missing ? NULL : objects+3,
                           mismatch ? 720 : 1280, mismatch ? 1280 : 720};
    return 1;
}
void NvGlDemoShutdown(void) { ++shutdowns; }

typedef int GLsizei;
enum { GL_SCISSOR_TEST=10, GL_BLEND, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA };
static int enabled, scissor, viewport;
static void glEnable(int what) { enabled |= 1 << what; }
static void glDisable(int what) { enabled &= ~(1 << what); }
static void glViewport(int x, int y, GLsizei w, GLsizei h) {
    CHECK(x==0 && y==0 && w==WIDTH && h==HEIGHT);
    ++viewport;
}
static void glScissor(int x, int y, int w, int h) {
    CHECK(enabled == (1 << GL_SCISSOR_TEST));
    CHECK(x==0 && y==0 && w==WIDTH && h==HEIGHT);
    ++scissor;
}
static void glBlendEquation(int op) { CHECK(op == GL_FUNC_ADD); }
static void glBlendFunc(int a, int b) { CHECK(a == GL_ONE && b == GL_ONE_MINUS_SRC_ALPHA); }
static int failure(NativeState *s, const char *why) { (void)s; (void)why; return 0; }

static int draw(NativeState *s) {
    calls=0; bound=0; scissor=0; viewport=0;
#include "viewport.inc"
#include "draw.inc"
    return calls==5 && enabled==0 && viewport==1 && scissor==(s->cursor.texture!=0);
}
static void advertise(Owner *out, unsigned w, unsigned h, unsigned rotation) {
#include "mode.inc"
}

static P1PresenterGeometry g;
static unsigned long samples, cursor_samples;

static void point(int x, int y, unsigned u, unsigned v, unsigned w, unsigned h, unsigned flags) {
    double a=(u+.5)/w, b=(v+.5)/h;
    double px=(1+mix_at(attr[0],a,b))*WIDTH/2;
    double py=(1+mix_at(attr[0]+1,a,b))*HEIGHT/2;
    CHECK(fabs(px-(x+.5))<.0001 && fabs(py-(HEIGHT-.5-y))<.0001);
    int col=(int)floor(px), row=HEIGHT-1-(int)floor(py);
    CHECK(col==x && row==y);
    CHECK(floor(mix_at(attr[1],a,b)*w)==u);
    CHECK(floor(mix_at(attr[1]+1,a,b)*h)==(flags ? h-1-v : v));
    double lx,ly;
    int visible=x>=0 && y>=0 && x<WIDTH && y<HEIGHT;
    CHECK(p1_presenter_unproject(&g,col+.5,row+.5,&lx,&ly)==visible);
    if (visible) CHECK(lx==x+.5 && ly==y+.5);
}

static void scanout(NativeState *s, unsigned flag) {
    s->scanout=(ImportedImage){.texture=7,.source={.width=WIDTH,.height=HEIGHT,.flags=flag}};
    s->cursor=(ImportedImage){0};
    CHECK(valid_rect(&s->scanout.source,s->crop));
    CHECK(draw(s) && bound==7);
    for (unsigned y=0;y<HEIGHT;++y) for (unsigned x=0;x<WIDTH;++x) {
        point((int)x,(int)y,x,y,WIDTH,HEIGHT,flag);
        ++samples;
    }
    /* Distinct ordered points. The asymmetric marker is a coordinate fixture. */
    const unsigned marks[][2]={{0,0},{1279,0},{0,719},{1279,719},{40,40},{465,40},{40,52}};
    for (unsigned i=0;i<sizeof marks/sizeof marks[0];++i) {
        unsigned x=marks[i][0],y=marks[i][1];
        point((int)x,(int)y,x,y,WIDTH,HEIGHT,flag);
    }
    CHECK(!valid_rect(&s->scanout.source,(SkrVirtioGpuRect){1,0,WIDTH,HEIGHT}));
    CHECK(!valid_rect(&s->scanout.source,(SkrVirtioGpuRect){0,1,WIDTH,HEIGHT}));
}

static void cursor(NativeState *s, unsigned flag) {
    /* Pointer x, y, hotspot x, y, visible texels. */
    const int poses[][5]={{0,0,0,0,4096},{1216,0,0,0,4096},{0,656,0,0,4096},
                          {1279,719,63,63,4096},{640,360,32,32,4096},
                          {0,0,32,32,1024},{1279,719,0,0,1},{-5,-3,7,9,2704},
                          {-64,0,0,0,0},{1280,720,0,0,0}};
    s->cursor=(ImportedImage){.texture=8,.source={.width=64,.height=64,.flags=flag}};
    for (unsigned i=0;i<sizeof poses/sizeof poses[0];++i) {
        const int *p=poses[i];
        s->pointer=(SkrVirtioGpuCursor){.x=(uint32_t)p[0],.y=(uint32_t)p[1],
                                       .hot_x=(uint32_t)p[2],.hot_y=(uint32_t)p[3]};
        CHECK(draw(s) && bound==8);
        CHECK(fabs((attr[0][2]-attr[0][0])*WIDTH/2-64)<.0001);
        CHECK(fabs((attr[0][1]-attr[0][5])*HEIGHT/2-64)<.0001);
        int visible=0;
        for (int j=0;j<64;++j) for (int k=0;k<64;++k) {
            int x=p[0]-p[2]+k, y=p[1]-p[3]+j;
            point(x,y,(unsigned)k,(unsigned)j,64,64,flag);
            visible+=(x>=0 && y>=0 && x<WIDTH && y<HEIGHT);
            ++cursor_samples;
        }
        CHECK(visible==p[4]);
    }
}

int main(int argc, char **argv) {
    Owner owner={0};
    unsigned w,h,r;
    CHECK((90+270)%360==0);
    CHECK(parse_options("720x1280:0",&w,&h,&r));
    advertise(&owner,w,h,r);
    CHECK(owner.sink.displays[0].width==720 && owner.sink.displays[0].height==1280);
    CHECK(p1_presenter_geometry(&g,w,h,WIDTH,HEIGHT,r) && g.scale==9./16 && g.offset_y==437.5);
    CHECK(parse_options("1280x720:0",&w,&h,&r) && w==WIDTH && h==HEIGHT && r==0);
    owner.rotation=r;
    mismatch=argc==2 && strcmp(argv[1],"mismatch")==0;
    missing=argc==2 && strcmp(argv[1],"missing-stream")==0;
    CHECK(argc==1 || mismatch || missing);
    NativeState s={.opaque=12,.owner=&owner,.crop={0,0,WIDTH,HEIGHT}};
    int ok=p1_native_output_device_open(&s.native,w,h);
    if (mismatch || missing) {
        CHECK(!ok && errno==EINVAL && !s.native.ready && initializations==1);
        p1_native_output_device_close(&s.native);
        CHECK(shutdowns==1);
        printf("PASS rejected %s\n",argv[1]);
        return 0;
    }
    CHECK(ok && s.native.ready && s.native.width==w && s.native.height==h);
    CHECK(s.native.stream==demoState.stream && s.native.surface==demoState.surface);
    advertise(&owner,w,h,r);
    CHECK(owner.sink.displays[0].width==WIDTH && owner.sink.displays[0].height==HEIGHT);
    CHECK(p1_presenter_geometry(&g,w,h,WIDTH,HEIGHT,r));
    CHECK(g.scale==1 && g.offset_x==0 && g.offset_y==0);
    for (unsigned flag=0;flag<2;++flag) {
        scanout(&s,flag);
        cursor(&s,flag);
    }
    p1_native_output_device_close(&s.native);
    CHECK(shutdowns==1 && !s.native.ready);
    CHECK(samples==1843200 && cursor_samples==81920);
    printf("PASS producer=1280x720 guest=1280x720 rotation=0 scale=1 offset=0,0 "
           "Y=0,1 scanout=%lu marker_anchors=14 cursor=64x64 cursor_points=%lu\n",
           samples,cursor_samples);
    return 0;
}
