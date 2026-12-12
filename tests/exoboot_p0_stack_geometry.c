/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_stack_geometry.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
int main(void){
    unsigned cases=0;
    for(unsigned off=0;off<32;off++)for(unsigned n=0;n<=128;n++)
        for(unsigned pos=0;pos<=160;pos++){
            uintptr_t base=0x10000+off,sp=0x10000+pos,top=0x55;
            int want=!(off&15)&&n>=16&&!(n&15)&&!(sp>=base&&sp<=base+n);
            CHECK(exo_p0_stack_top(base,n,sp,&top)==want);
            CHECK(top==(want?base+n:0x55));++cases;
        }
    uintptr_t top=0;
    CHECK(!exo_p0_stack_top(UINTPTR_MAX-15,16,0,&top)&&!top);
    CHECK(!exo_p0_stack_top(0,16,0x1000,&top)&&!top);
    CHECK(!exo_p0_stack_top(0x1000,16,0,NULL));
    printf("Stack geometry: %u cases, 3 edge refusals PASS\n",cases);
    return 0;
}
