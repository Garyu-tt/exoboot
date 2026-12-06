/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_amd64_call.h"
static unsigned char stack[256];
static unsigned calls;
static uint64_t handler(void *ctx,unsigned slot,const uint64_t a[5])
{
    assert(ctx==stack);calls++;
    assert(slot==EXO_EFI_BS_GET_MEMORY_MAP);
    for(unsigned i=0;i<5;i++)assert(a[i]==i+1);
    return UINT64_C(0x8000000000000005);
}
int main(void)
{
    const uint64_t base=0x200000,sp=0x100008;
    struct exo_gmem_region reg={0x100000,sizeof stack,stack,3};
    struct exo_gmem mem={&reg,1};
    uint64_t slots[EXO_EFI_BS_SLOTS];unsigned char table[EXO_EFI_BS_BYTES];
    assert(!exo_efi_trap_slots(base,slots)&&!slots[17]);
    assert(!exo_efi_boot_table(table,sizeof table,slots));
    assert(exo_efi_trap_le64(table+24+4*8)==base+64);
    assert(exo_efi_trap_slots(UINT64_C(0x800000000000),slots)==-1);
    exo_efi_table_put(stack+8,0x300000,8);exo_efi_table_put(stack+48,5,8);
    struct exo_efi_amd64_regs r={slots[4],sp,99,1,2,3,4};
    assert(exo_efi_amd64_call(base,&mem,&r,handler,stack)==1&&calls==1);
    assert(r.rip==0x300000&&r.rsp==sp+8&&r.rax==UINT64_C(0x8000000000000005));
    assert(r.rcx==1&&r.r9==4);
    assert(!exo_efi_amd64_call(base,&mem,&r,handler,stack)&&calls==1);
    r.rip=slots[4]+1;r.rsp=sp;r.rax=99;
    assert(exo_efi_amd64_call(base,&mem,&r,handler,stack)==-1&&r.rax==99&&calls==1);
    r.rip=slots[4];r.rsp=sp+8;
    assert(exo_efi_amd64_call(base,&mem,&r,handler,stack)==-1&&calls==1);
    r.rsp=sp;reg.size=48;
    assert(exo_efi_amd64_call(base,&mem,&r,handler,stack)==-1&&calls==1);
    reg.size=sizeof stack;exo_efi_table_put(stack+8,slots[4],8);
    assert(exo_efi_amd64_call(base,&mem,&r,handler,stack)==-1&&calls==1);
    exo_efi_table_put(stack+8,0x300000,8);
    r.rip=slots[7];
    assert(exo_efi_amd64_call(base,&mem,&r,handler,stack)==1&&calls==1&&r.rax==EXO_EFI_TRAP_UNSUPPORTED);
    puts("EFI AMD64 call marshalling and trap validation PASS");return 0;
}
