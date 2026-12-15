/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/iris_scene.h"
int main(void)
{
    struct exo_iris_scene s;
    unsigned char base[48]={0},out[48],old[48];
    unsigned char a[4]={10,20,30,255},b[4]={90,80,70,255};
    struct exo_iris_view g={base,sizeof base,16,4,3};
    struct exo_iris_layer la={{a,4,4,1,1},1,1},lb={{b,4,4,1,1},1,1};
    struct exo_iris_handle h1,h2,h3,handles[EXO_IRIS_MAX_LAYERS];
    assert(exo_iris_scene_init(&s,0,3)==-1);
    assert(!exo_iris_scene_init(&s,4,3));
    assert(!exo_iris_surface_add(&s,&la,2,&h1));
    assert(!exo_iris_surface_add(&s,&lb,1,&h2));
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&out[20]==10);
    assert(!exo_iris_surface_update(&s,h2,&lb,3,1));
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&out[20]==90);
    assert(!exo_iris_surface_update(&s,h2,&lb,2,1));
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&out[20]==90);
    assert(!exo_iris_surface_update(&s,h2,&lb,3,0));
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&out[20]==10);
    lb.x=3;lb.y=2;
    assert(!exo_iris_surface_update(&s,h2,&lb,3,1));
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&out[20]==10&&out[44]==90);
    memcpy(old,out,sizeof out);
    lb.x=4;assert(exo_iris_surface_update(&s,h2,&lb,3,1)==-1);
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&!memcmp(out,old,sizeof out));
    assert(!exo_iris_surface_remove(&s,h1));
    assert(exo_iris_surface_remove(&s,h1)==-1);
    assert(!exo_iris_surface_add(&s,&la,0,&h3));
    assert(h3.slot==h1.slot&&h3.generation!=h1.generation);
    assert(exo_iris_surface_update(&s,h1,&la,0,0)==-1);
    exo_iris_scene_clear(&s);
    assert(exo_iris_surface_remove(&s,h3)==-1);
    for(unsigned i=0;i<EXO_IRIS_MAX_LAYERS;++i)
        assert(!exo_iris_surface_add(&s,&la,(int32_t)i,&handles[i]));
    assert(exo_iris_surface_add(&s,&la,0,&h1)==-1);
    exo_iris_scene_clear(&s);
    memset(base,42,sizeof base);
    assert(!exo_iris_scene_frame(&s,&g,out,sizeof out,16)&&!memcmp(base,out,sizeof out));
    memcpy(old,out,sizeof old);
    assert(exo_iris_scene_frame(&s,&g,out,47,16)==-1&&!memcmp(out,old,sizeof out));
    s.epoch=UINT64_MAX;assert(exo_iris_surface_add(&s,&la,0,&h1)==-1);
    puts("IRIS surface lifecycle and ordered scene: PASS");return 0;
}
