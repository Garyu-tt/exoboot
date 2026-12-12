/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/storage/sd_strict_io.h"
struct lab {unsigned calls,checks,faults,at,mode;uint32_t next;uint8_t *p;int valid;};
static int valid(void *ctx){struct lab *l=ctx;l->checks++;return l->valid;}
static int transfer(void *ctx,uint32_t sector,uint32_t n,void *buf,uint32_t w,uint32_t *done)
{
    struct lab *l=ctx;(void)w;
    assert(sector==l->next&&buf==l->p&&n);
    l->calls++;l->next+=n;l->p+=(size_t)n*512;
    *done=n;
    if(l->calls==l->at){
        if(l->mode==0)return 1;
        if(l->mode==1)*done=0;
        if(l->mode==2)*done=n-1;
        if(l->mode==3)*done=n+1;
        if(l->mode==4)l->valid=0;
    }
    return 0;
}
static void fault(void *ctx){struct lab *l=ctx;l->faults++;l->valid=0;}
static const struct sd_strict_ops ops={valid,transfer,fault};
int main(void)
{
    unsigned cases=0;uint8_t buf[32*512];
    for(unsigned w=0;w<2;w++)
    for(unsigned n=1;n<=32;n++)
    for(unsigned limit=1;limit<=8;limit++){
        unsigned chunks=(n+limit-1)/limit;
        for(unsigned at=0;at<=chunks;at++)
        for(unsigned mode=0;mode<5;mode++){
            struct lab l={.at=at,.mode=mode,.next=7,.p=buf,.valid=1};
            assert(sd_strict_io(&ops,&l,7,n,64,limit,buf,w)==(at!=0));
            assert(l.calls==(at?at:chunks)&&l.faults==(at!=0));
            assert(l.checks==2*l.calls);cases++;
        }
    }
    struct lab l={.p=buf};
    assert(sd_strict_io(&ops,&l,0,1,64,8,buf,0)&&!l.calls&&l.faults==1);cases++;
    l=(struct lab){.p=buf,.valid=1};
    assert(sd_strict_io(&ops,&l,63,2,64,8,buf,0));
    assert(sd_strict_io(&ops,&l,0,0,64,8,buf,0));
    assert(sd_strict_io(&ops,&l,0,1,64,0,buf,0));
    assert(sd_strict_io(&ops,&l,0,1,64,8,NULL,0));
    assert(sd_strict_io(&ops,&l,0,1,64,8,buf,2));
    assert(!l.calls&&!l.checks&&!l.faults);cases++;
    printf("Strict SD transfer: %u cases PASS\n",cases);
}
