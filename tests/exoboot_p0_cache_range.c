/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_cache_range.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
int main(void){
    unsigned cases=0;
    for(unsigned shift=0;shift<16;shift++){
        uintptr_t line=(uintptr_t)4<<shift;
        for(unsigned off=0;off<64;off++)
            for(unsigned n=1;n<=129;n++){
                uintptr_t a=0x100000+off;
                struct p0_cache_range r;
                CHECK(p0_cache_range(a,n,shift,&r));
                CHECK(r.step==line&&r.first==a/line*line&&r.last==(a+n-1)/line*line);
                CHECK(p0_cache_range(UINTPTR_MAX-n+1,n,shift,&r));
                CHECK(r.last==UINTPTR_MAX-(line-1)&&r.first==(UINTPTR_MAX-n+1)/line*line);
                cases+=2;
            }
    }
    struct p0_cache_range r={1,2,3};
    CHECK(!p0_cache_range(0,0,4,&r));
    CHECK(!p0_cache_range(UINTPTR_MAX,2,4,&r));
    CHECK(!p0_cache_range(0,1,16,&r));
    CHECK(r.first==1&&r.last==2&&r.step==3);
    printf("Cache ranges: %u normal/top-of-address-space cases and 3 refusals PASS\n",cases);
    return 0;
}
