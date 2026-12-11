/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/storage/sd_ready.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned r=0;r<65536;r++){
        unsigned state=(r>>9)&15,ready=(r>>8)&1;
        int bad=(r&0xe000)||(r&0x88);
        assert(sd_r1_ready(r)==(state==4&&ready&&!bad));cases++;
    }
    for(unsigned bit=16;bit<32;bit++){
        assert(!sd_r1_ready(UINT32_C(0x900)|(UINT32_C(1)<<bit)));cases++;
    }
    printf("SD R1 readiness: %u cases PASS\n",cases);
}
