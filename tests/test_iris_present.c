/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/iris_present.h"
static unsigned char base[8*6*4],buf[2][sizeof base],reference[sizeof base];
static unsigned char pix[2*2*4];
static struct exo_iris_scene scene;
static struct exo_iris_present present;
static struct exo_iris_view g={base,sizeof base,32,8,6};
static void check(struct exo_iris_rect d,unsigned success)
{
    unsigned candidate,front=present.front;
    unsigned char prior[sizeof base];memcpy(prior,buf[front],sizeof prior);
    assert(!exo_iris_present_prepare(&present,&scene,&g,d,&candidate));
    assert(candidate==(front^1u)&&present.front==front);
    assert(!memcmp(prior,buf[front],sizeof prior));
    assert(!exo_iris_scene_frame(&scene,&g,reference,sizeof reference,32));
    assert(!memcmp(reference,buf[candidate],sizeof reference));
    assert(exo_iris_present_prepare(&present,&scene,&g,d,&candidate)==-1);
    assert(exo_iris_present_ack(&present,front,1)==-1);
    assert(!exo_iris_present_ack(&present,candidate,success));
    assert(present.front==(success?candidate:front));
}
int main(void)
{
    struct exo_iris_buffer a={buf[0],sizeof buf[0],32},b={buf[1],sizeof buf[1],32};
    struct exo_iris_rect none={0};
    assert(exo_iris_present_init(&present,8,6,a,a)==-1);
    assert(!exo_iris_present_init(&present,8,6,a,b));
    assert(!exo_iris_scene_init(&scene,8,6));
    memset(base,20,sizeof base);memset(pix,128,sizeof pix);
    check(none,1);check(none,1);
    assert(!present.stale[0].w&&!present.stale[1].w);
    struct exo_iris_layer l={{pix,sizeof pix,8,2,2},1,1};
    struct exo_iris_handle h;
    assert(!exo_iris_surface_add(&scene,&l,1,&h));
    check(none,1);
    l.x=5;l.y=3;assert(!exo_iris_surface_update(&scene,h,&l,1,1));
    check(none,1);check(none,1);
    pix[0]=255;check((struct exo_iris_rect){5,3,1,1},1);
    base[0]=99;check((struct exo_iris_rect){0,0,1,1},0);
    check(none,1);check(none,1);
    assert(!exo_iris_surface_update(&scene,h,&l,1,0));check(none,1);
    assert(!exo_iris_surface_remove(&scene,h));check(none,1);
    unsigned candidate;
    assert(exo_iris_present_prepare(&present,&scene,&g,(struct exo_iris_rect){8,0,1,1},&candidate)==-1);
    assert(!present.pending);
    assert(!memcmp(buf[present.front],base,sizeof base));
    /* Deterministic mixed updates; compare every prepared buffer to full
     * composition. Both buffer ages, failed presents and overlapping
     * translucent layers are exercised. */
    struct exo_iris_handle h2;
    l.x=0;l.y=0;assert(!exo_iris_surface_add(&scene,&l,0,&h));
    struct exo_iris_layer l2=l;l2.x=1;assert(!exo_iris_surface_add(&scene,&l2,1,&h2));
    for(unsigned i=0;i<256;++i){
        l.x=i%7;l.y=(i/7)%5;
        assert(!exo_iris_surface_update(&scene,h,&l,(int32_t)(i%3),i%5!=0));
        unsigned x=(i*3)%8,y=(i*5)%6;
        base[(y*8+x)*4]=(unsigned char)i;
        check((struct exo_iris_rect){x,y,1,1},i%11!=0);
    }
    puts("IRIS damage and double buffer equivalence: PASS");return 0;
}
