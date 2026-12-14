/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/remote/linux_direct15_graph.h"
static void record(uint32_t *p,uint32_t n,uint32_t tick)
{
    memset(p,0,LD15_LIVE_WORDS*4u);
    p[0]=2*n;p[1]=0x3156504c;p[2]=1;p[3]=44;p[4]=1;
    p[5]=tick;p[7]=1000;p[8]=0x31504653;p[9]=1;p[10]=136;
    p[12]=n;p[14]=100*n;p[16]=10*n;p[18]=8*n;
    p[20]=8*n;p[22]=2*n;p[24]=2*n;p[26]=128*n;
    p[30]=2*n;p[32]=8*n;p[34]=1;p[36]=64;p[38]=1;p[40]=64;
    p[43]=linux_direct14_crc32c(p,43);
}
int main(void)
{
    struct ld15_live_ring r={0};
    struct ld15_graph g;
    uint32_t p[44];uint64_t value;
    assert(!ld15_graph_build(&g,&r));
    assert(!ld15_graph_muldiv(UINT64_MAX,2,1,&value));
    assert(!ld15_graph_muldiv(1,1,0,&value));
    for(unsigned n=1;n<=1000;n++){
        record(p,n,n*1000u);
        assert(ld15_live_push(&r,p,p)==1);
        assert(ld15_graph_build(&g,&r));
        assert(g.count==r.count&&g.points[0].x==0&&g.points[0].valid==12);
        if(n>1){
            assert(g.points[g.count-1].x==1000);
            assert(g.points[g.count-1].value[0]==100);
            assert(g.points[g.count-1].value[1]==8000);
            assert(g.points[g.count-1].valid==15);
        }
    }
    memset(&r,0,sizeof r);
    record(p,1,1000);assert(ld15_live_push(&r,p,p)==1);
    record(p,2,1250);assert(ld15_live_push(&r,p,p)==1);
    record(p,3,2000);assert(ld15_live_push(&r,p,p)==1);
    assert(ld15_graph_build(&g,&r));
    assert(g.duration_ms==1000&&g.points[1].x==250&&g.points[1].value[0]==400);
    assert(g.points[2].value[0]==133&&g.max[0]==400);
    r.records[1][5]=1000;r.records[1][43]=linux_direct14_crc32c(r.records[1],43);
    assert(!ld15_graph_build(&g,&r)&&!g.count);
    puts("PASS: 1000 wrapped histories, unequal intervals, missing first rate, overflow and regression");
}
