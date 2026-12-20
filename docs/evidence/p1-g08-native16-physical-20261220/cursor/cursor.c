/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Instrument the two draws using numbers only. No GL entry points are linked. */
#include <stdio.h>
#include <stdlib.h>
/* G08_HEADER */
typedef struct { int opaque; unsigned rotation; } Owner;
typedef struct {
    int opaque;
    struct { unsigned width, height; } native;
    Owner *owner;
    ImportedImage scanout, cursor;
    SkrVirtioGpuRect crop;
    SkrVirtioGpuCursor pointer;
} NativeState;
enum { GL_BLEND=4, GL_SCISSOR_TEST, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA };
#define CHECK(expr) do { if (!(expr)) {fprintf(stderr,"failed at %d\n",__LINE__);exit(2);} } while (0)
typedef struct { float a[2][8]; } Draw;
static Draw draws[2];
static unsigned count,scissor,blend;
static void glEnable(unsigned t) {
    CHECK(t==GL_BLEND || t==GL_SCISSOR_TEST);
    if (t==GL_BLEND) blend=1; else scissor=1;
}
static void glDisable(unsigned t) {
    if (t==GL_BLEND) blend=0; else scissor=0;
}
static void glScissor(int x,int y,int w,int h) { CHECK(!x && !y && w==720 && h==1280); }
static void glBlendEquation(unsigned v) { CHECK(v==GL_FUNC_ADD); }
static void glBlendFunc(unsigned a,unsigned b) { CHECK(a==GL_ONE && b==GL_ONE_MINUS_SRC_ALPHA); }
static void glBindTexture(unsigned t,unsigned id) {
    CHECK(count<2 && t==GL_TEXTURE_2D && id==(count?9u:7u));
}
static void glUniform1f(int loc,float v) { CHECK(loc==12 && v==(count?0.0f:1.0f)); }
static void glVertexAttribPointer(unsigned i,int n,int t,int norm,int stride,const float *a) {
    CHECK(i<2 && n==2 && t==GL_FLOAT && !norm && !stride);
    memcpy(draws[count].a[i],a,8*sizeof(float));
}
static void glDrawArrays(int mode,int first,int n) {
    CHECK(mode==GL_TRIANGLE_STRIP && !first && n==4 && blend==count && scissor==count);
    ++count;
}
static int failure(NativeState *s,const char *reason) { (void)s; (void)reason; return 0; }
/* G08_FUNCTIONS */
static int both(NativeState *s) {
    /* PRESENTER_BRANCH */
    return 1;
}
static void center(unsigned draw,double u,double v,double *x,double *y) {
    const float *attr=draws[draw].a[0];
    *x=(1+mix_at(attr,u,v))*360;
    *y=(1-mix_at(attr+1,u,v))*640;
}
static void run(int x,int y,unsigned hx,unsigned hy,unsigned scan_flag,unsigned cursor_flag) {
    Owner owner={0};
    NativeState v={.opaque=12,.owner=&owner,
        .crop={0,0,WIDTH,HEIGHT},
        .pointer={.x=(uint32_t)x,.y=(uint32_t)y,.hot_x=hx,.hot_y=hy,.resource_id=5},
        .scanout={.texture=7,.source={.resource_id=2,.texture_id=1,.width=WIDTH,.height=HEIGHT,.flags=scan_flag}},
        .cursor={.texture=9,.source={.resource_id=5,.texture_id=3,.width=64,.height=64,.flags=cursor_flag}}};
    CHECK(parse_options("720x1280:90",&v.native.width,&v.native.height,&owner.rotation));
    CHECK(owner.rotation==90 && valid_rect(&v.scanout.source,v.crop));
    count=0;
    CHECK(both(&v) && count==2 && !blend && !scissor);
    for (int j=0;j<64;++j) for (int i=0;i<64;++i) {
        double u=(i+.5)/64, w=(j+.5)/64, px,py,fx,fy;
        const int gx=x-(int)hx+i, gy=y-(int)hy+j;
        center(1,u,w,&px,&py);
        CHECK(fabs(px-(719.5-gy))<.0001 && fabs(py-(gx+.5))<.0001);
        CHECK(floor(mix_at(draws[1].a[1],u,w)*64)==i);
        CHECK(floor(mix_at(draws[1].a[1]+1,u,w)*64)==(cursor_flag?63-j:j));
        if (gx>=0 && gx<1280 && gy>=0 && gy<720) {
            double a=(gx+.5)/1280,b=(gy+.5)/720;
            center(0,a,b,&fx,&fy);
            CHECK(fabs(px-fx)<.0001 && fabs(py-fy)<.0001);
            CHECK(floor(mix_at(draws[0].a[1],a,b)*1280)==gx);
            CHECK(floor(mix_at(draws[0].a[1]+1,a,b)*720)==(scan_flag?719-gy:gy));
        } else CHECK(px<0 || px>=720 || py<0 || py>=1280);
    }
}
int main(void) {
    for (unsigned f=0;f<=1;f++) for (unsigned c=0;c<=1;c++) {
        run(640,360,32,32,f,c);
        run(640,360,5,17,f,c);
        run(-1,4,8,7,f,c);
        run(1279,719,0,0,f,c);
    }
    puts("PASS shared projection, texture origin and clip bounds for 16 x 4096 cursor centers");
    return 0;
}
