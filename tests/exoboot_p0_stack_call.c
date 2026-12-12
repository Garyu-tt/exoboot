/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/arch/aarch64/p0_stack_call.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
#if defined(__aarch64__)
static _Alignas(16) uint8_t stack[16384];
struct args {uint32_t input;uintptr_t sp;unsigned calls;};
static uint32_t leaf(void *opaque){
    struct args *a=opaque;
    __asm__ volatile("mov %0, sp":"=r"(a->sp)::"memory");
    ++a->calls;return a->input^UINT32_C(0xdeadbeef);
}
#endif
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
#if defined(__aarch64__)
    struct args a={0};uint32_t result=0;
    for(unsigned i=0;i<256;i++){
        uintptr_t before,after;
        a.input=i;
        __asm__ volatile("mov %0, sp":"=r"(before)::"memory");
        CHECK(exo_p0_a64_stack_call(stack,sizeof stack,leaf,&a,&result));
        __asm__ volatile("mov %0, sp":"=r"(after)::"memory");
        CHECK(before==after&&a.calls==i+1&&result==(i^UINT32_C(0xdeadbeef)));
        CHECK(a.sp>=(uintptr_t)stack&&a.sp<=(uintptr_t)stack+sizeof stack&&!(a.sp&15));
    }
    CHECK(!exo_p0_a64_stack_call(stack+1,sizeof stack-1,leaf,&a,&result));
    CHECK(a.calls==256);
    puts("AAPCS64 stack bridge: 256 calls and invalid alignment refusal PASS");
#endif
    return 0;
}
