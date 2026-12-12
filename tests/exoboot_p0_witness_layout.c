/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/p0_witness_layout.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
int main(void){
    unsigned cases=0;
    for(uint64_t g=16;g<=65536;g*=2)
      for(uint64_t align=1;align<=g;align*=2)
        for(uint64_t n=1;n<=65;n+=8){
            struct exo_p0_witness_layout p;
            struct exo_p0_span owned={g,g*1024};
            /* Small granules need a larger synthetic backing span. */
            if(g<256)owned.length=1024*1024;
            struct exo_p0_rw_request c={n,align};
            CHECK(exo_p0_plan_witness(owned,g,0xaeb0,0x1c60,c,8192,&p));
            CHECK(p.code.length>=0xaeb0&&p.rodata.length>=0x1c60);
            CHECK(p.generated.length>=1024&&p.generated.base==p.rodata.base+p.rodata.length);
            CHECK(p.writable.base==p.generated.base+p.generated.length);
            CHECK(p.call.workspace.base==p.writable.base&&p.call.workspace.length==4656);
            CHECK(p.call.receipt.base>=p.call.workspace.base+4656&&p.call.receipt.length==24);
            CHECK(p.call.context.base>=p.call.receipt.base+24&&!(p.call.context.base&(align-1)));
            CHECK(p.call.context.base+n<=p.guard.base&&p.guard.length==g);
            CHECK(p.guard.base==p.writable.base+p.writable.length);
            CHECK(p.stack.base==p.guard.base+g);
            owned.length=p.stack.base+p.stack.length-owned.base;
            CHECK(exo_p0_plan_witness(owned,g,0xaeb0,0x1c60,c,8192,&p));
            struct exo_p0_witness_layout saved=p;
            owned.length-=g;
            CHECK(!exo_p0_plan_witness(owned,g,0xaeb0,0x1c60,c,8192,&p));
            CHECK(!memcmp(&p,&saved,sizeof p));cases+=3;
        }
    struct exo_p0_witness_layout p={0};
    CHECK(!exo_p0_plan_witness((struct exo_p0_span){0,65536},4096,1,1,(struct exo_p0_rw_request){1,8192},1,&p));
    CHECK(!exo_p0_plan_witness((struct exo_p0_span){UINT64_MAX-4095,4096},4096,1,1,(struct exo_p0_rw_request){1,1},1,&p));
    CHECK(!exo_p0_plan_witness((struct exo_p0_span){0,65536},4096,UINT64_MAX,1,(struct exo_p0_rw_request){1,1},1,&p));
    printf("P0 witness layout: %u geometry cases and 3 edge refusals PASS\n",cases);
}
