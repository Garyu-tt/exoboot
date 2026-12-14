/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/remote/linux_direct15_live.h"
static void record(uint32_t *p,uint32_t n)
{
    memset(p,0,LD15_LIVE_WORDS*4u);
    p[0]=2*n;p[1]=0x3156504c;p[2]=1;p[3]=44;p[4]=1;
    p[5]=n*1000;p[7]=1000;p[8]=0x31504653;p[9]=1;p[10]=136;
    p[12]=n;p[14]=100*n;p[16]=10*n;p[18]=8*n;
    p[20]=8*n;p[22]=2*n;p[24]=2*n;p[26]=128*n;
    p[30]=2*n;p[32]=8*n;p[34]=1;p[36]=64;p[38]=1;p[40]=64;
    p[43]=linux_direct14_crc32c(p,43);
}
int main(void)
{
    struct ld15_live_ring r={0};
    uint32_t p[44],b[44];
    assert(ld15_live_due(&r,UINT32_MAX-100));
    assert(!ld15_live_due(&r,100));
    assert(ld15_live_due(&r,149));
    for(unsigned n=1;n<=1000;n++){
        record(p,n);
        assert(ld15_live_push(&r,p,p)==1);
        assert(ld15_live_push(&r,p,p)==0);
        assert(ld15_live_at(&r,r.count-1)[0]==2*n);
        assert(ld15_live_at(&r,0)[0]==2*(n>32?n-31:1));
    }
    assert(r.count==32&&r.overwritten==968&&r.duplicates==1000);
    record(p,1001);
    for(unsigned i=0;i<44;i++)for(unsigned bit=0;bit<32;bit++){
        memcpy(b,p,sizeof b);b[i]^=UINT32_C(1)<<bit;
        assert(ld15_live_push(&r,p,b)==-1);
        assert(ld15_live_push(&r,b,b)==-1);
    }
    record(b,999);assert(ld15_live_push(&r,b,b)==-1);
    memcpy(b,p,sizeof b);b[14]=1;b[43]=linux_direct14_crc32c(b,43);
    assert(ld15_live_push(&r,b,b)==-1);
    assert(ld15_live_push(&r,p,p)==1);
    assert(r.count==32&&r.overwritten==969&&r.rejected==2818);
    assert(!ld15_live_at(&r,32));
    puts("PASS: 1001 records, 1000 duplicates, 2818 rejections, ring wrap and timer wrap");
    return 0;
}
