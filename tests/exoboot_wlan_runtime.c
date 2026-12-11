/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/wlan_runtime.h"
static unsigned calls,history[128];
static void cb(void *a,void *b){(void)b;history[calls++]=*(unsigned *)a;}
static void repeat(void *a,void *b)
{
    struct wr_loop *l=a;(void)b;calls++;
    assert(wr_dispatch(l,1)==-1);
    assert(!wr_time(l,l->now+1));
    assert(wr_add(l,0,repeat,l,NULL));
}
struct source {unsigned count,fail;};
static int start(void *v){((struct source *)v)->count++;return 1;}
static enum er_result poll(void *v){struct source *s=v;return s->count==s->fail?ER_ERROR:ER_DONE;}
static int collect(void *v,unsigned char *out){memset(out,((struct source *)v)->count,16);return 1;}
static unsigned evidence(void *v){(void)v;return ER_ALL;}
int main(void)
{
    unsigned cases=0,ids[WR_SLOTS];for(unsigned i=0;i<WR_SLOTS;i++)ids[i]=i;
    for(unsigned n=1;n<=WR_SLOTS;n++){
        struct wr_loop l={0};assert(wr_begin(&l));
        calls=0;
        for(unsigned i=0;i<n;i++)assert(wr_add(&l,100,cb,ids+i,NULL));
        assert(wr_dispatch(&l,64)==0&&wr_time(&l,99)&&wr_dispatch(&l,64)==0);
        assert(wr_time(&l,100)&&wr_dispatch(&l,64)==(int)n&&calls==n);
        for(unsigned i=0;i<n;i++)assert(history[i]==i);
        assert(wr_end(&l));cases++;
    }
    for(unsigned n=1;n<=WR_SLOTS;n++){
        struct wr_loop l={0};assert(wr_begin(&l));calls=0;
        for(unsigned i=0;i<n;i++)assert(wr_add(&l,n-i,cb,ids+i,NULL));
        assert(wr_time(&l,n)&&wr_dispatch(&l,64)==(int)n);
        for(unsigned i=0;i<n;i++)assert(history[i]==n-i-1);
        assert(wr_end(&l));cases++;
    }
    struct wr_loop l={0};assert(wr_begin(&l));
    assert(wr_add(&l,0,repeat,&l,NULL));calls=0;
    assert(wr_dispatch(&l,64)==64&&calls==64);
    assert(wr_cancel(&l,repeat,&l,NULL,(void *)(uintptr_t)1)==1&&wr_end(&l));cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l));
    assert(wr_sample32(&l,UINT32_MAX-9,1)&&wr_sample32(&l,10,1)&&l.now==20);
    assert(!wr_sample32(&l,11+WR_MAX_GAP_US,1)&&l.fault&&!wr_end(&l)&&!wr_begin(&l));cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l));assert(!wr_sample32(&l,0,0)&&l.fault);cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l));assert(wr_time(&l,UINT64_MAX));
    assert(!wr_add(&l,1,cb,ids,NULL)&&l.fault);cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l));
    for(unsigned i=0;i<WR_SLOTS;i++)assert(wr_add(&l,0,cb,ids+i,NULL));
    assert(!wr_add(&l,0,cb,ids,NULL)&&l.fault&&wr_dispatch(&l,1)==-1);
    assert(wr_cancel(&l,cb,(void *)(uintptr_t)1,(void *)(uintptr_t)1,(void *)(uintptr_t)1)==WR_SLOTS&&!wr_end(&l));cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l));
    assert(wr_add(&l,100,cb,ids,NULL)&&wr_add(&l,200,cb,ids,NULL));
    assert(wr_deplete(&l,150,cb,ids,NULL)==0);
    assert(wr_deplete(&l,50,cb,ids,NULL)==1&&wr_time(&l,50));
    calls=0;assert(wr_dispatch(&l,64)==1&&calls==1&&wr_end(&l));cases++;
    const struct er_ops ops={start,poll,collect,evidence};
    for(unsigned n=1;n<=WR_RANDOM_MAX;n++){
        struct source s={0};struct er_provider p={.ops=&ops,.ctx=&s,.budget=1};
        uint8_t b[WR_RANDOM_MAX];memset(b,0xaa,sizeof b);
        assert(wr_entropy(&p,b,n));
        for(unsigned i=0;i<n;i++)assert(b[i]==1+i/16);
        for(unsigned i=n;i<sizeof b;i++)assert(b[i]==0xaa);
        cases++;
        for(unsigned fail=1;fail<=(n+15)/16;fail++){
            s=(struct source){.fail=fail};p=(struct er_provider){.ops=&ops,.ctx=&s,.budget=1};
            memset(b,0xaa,sizeof b);assert(!wr_entropy(&p,b,n));
            for(unsigned i=0;i<sizeof b;i++)assert(b[i]==0xaa);
            assert(p.state==ER_FAULT);cases++;
        }
    }
    l=(struct wr_loop){0};assert(wr_begin(&l)&&wr_time(&l,1));
    assert(!wr_time(&l,0)&&l.fault);cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l)&&wr_time(&l,1));
    assert(!wr_sample32(&l,1,1)&&l.fault);cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l)&&wr_sample32(&l,1,1));
    assert(!wr_time(&l,1)&&l.fault);cases++;
    l=(struct wr_loop){0};assert(wr_begin(&l)&&wr_add(&l,1,cb,ids,NULL));
    assert(!wr_end(&l)&&l.fault);
    assert(wr_cancel(&l,cb,ids,NULL,(void *)(uintptr_t)1)==1&&!wr_end(&l));cases++;
    struct source s={0};struct er_provider provider={.ops=&ops,.ctx=&s,.budget=1};
    uint8_t b[WR_RANDOM_MAX];memset(b,0xaa,sizeof b);
    assert(!wr_entropy(&provider,b,0)&&!wr_entropy(&provider,b,WR_RANDOM_MAX+1)&&!s.count);
    assert(wr_entropy(&provider,b,16));s.count=0;memset(b,0xaa,sizeof b);
    assert(!wr_entropy(&provider,b,16)&&provider.state==ER_FAULT);
    for(unsigned i=0;i<sizeof b;i++)assert(b[i]==0xaa);
    cases++;
    printf("WLAN cooperative runtime: %u cases PASS\n",cases);
}
