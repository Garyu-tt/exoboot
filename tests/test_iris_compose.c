/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/iris_compose.h"
int main(void)
{
    unsigned char base[64],saved[64],out[72],before[72];
    unsigned char a[8]={200,100,50,255,200,100,50,255};
    unsigned char b[4]={100,200,250,128};
    memset(base,20,sizeof base);memcpy(saved,base,sizeof base);
    memset(out,0xa5,sizeof out);
    struct exo_iris_view g={base,sizeof base,24,5,2};
    struct exo_iris_layer layers[]={
        {{a,sizeof a,8,2,1},1,1},
        {{b,sizeof b,4,1,1},2,1}};
    assert(!exo_iris_frame(&g,layers,2,out,sizeof out,28));
    assert(!memcmp(out,base,20));
    assert(!memcmp(out+28,base+24,4));
    assert(out[32]==200&&out[33]==100&&out[34]==50&&out[35]==20);
    assert(out[36]==150&&out[37]==150&&out[38]==150&&out[39]==20);
    assert(!memcmp(out+40,base+36,8));
    for(unsigned y=0;y<2;++y)
        for(unsigned x=20;x<28;++x)assert(out[y*28+x]==0xa5);
    assert(!memcmp(base,saved,sizeof base));
    memcpy(before,out,sizeof out);
    layers[1].x=5;
    assert(exo_iris_frame(&g,layers,2,out,sizeof out,28)==-1);
    assert(!memcmp(before,out,sizeof out));
    layers[1].x=2;layers[1].view.pixels=out;
    assert(exo_iris_frame(&g,layers,2,out,sizeof out,28)==-1);
    assert(!memcmp(before,out,sizeof out));
    assert(exo_iris_frame(&g,NULL,1,out,sizeof out,28)==-1);
    assert(exo_iris_frame(&g,layers,17,out,sizeof out,28)==-1);
    assert(exo_iris_frame(&g,NULL,0,base,sizeof base,24)==-1);
    assert(!memcmp(base,saved,sizeof base));
    memset(base,99,sizeof base);
    assert(!exo_iris_frame(&g,NULL,0,out,sizeof out,28));
    for(unsigned y=0;y<2;++y)assert(!memcmp(out+y*28,base+y*24,20));
    puts("IRIS independent layered compositor: PASS");return 0;
}
