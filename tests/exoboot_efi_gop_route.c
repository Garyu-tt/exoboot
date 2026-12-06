/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_protocol_trap.h"
#include "../exoboot/core/efi_gop_blt.h"
#define BASE UINT64_C(0x100000)
#define SP (BASE+0x808)
#define TARGET UINT64_C(0x210000)
static unsigned char ram[16*4096],row[64];
static unsigned calls;
static uint64_t blt(void *ctx,unsigned method,const uint64_t a[10])
{
    assert(method==2);calls++;
    return exo_gop_blt(ctx,a,row,sizeof row);
}
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_services s;struct exo_gop g;
    struct exo_gmem_region r={BASE,sizeof ram,ram,3};struct exo_gmem mem={&r,1};
    assert(!exo_efi_memory_init(&m,BASE,16));
    assert(!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_allocate_at(&m,BASE+8192,1,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&mem,42));
    assert(!exo_gop_init(&g,&s,BASE,BASE+8192,8,8,10));
    struct exo_efi_protocol_traps t={0};
    assert(!exo_efi_method_add_wide(&t,TARGET,2,10,blt,&g));
    assert(exo_efi_method_add_wide(&t,TARGET,2,10,blt,&g)==-1);
    assert(exo_efi_method_add_wide(&t,TARGET+16,2,11,blt,&g)==-1);
    ram[512]=0x12;ram[513]=0x34;ram[514]=0x56;
    uint64_t a[10]={BASE,BASE+512,EXO_GOP_FILL,0,0,1,2,3,2,0};
    assert(!exo_efi_call_put(&s.memory,SP,BASE+0x1000,8));
    for(unsigned i=4;i<10;i++)
        assert(!exo_efi_call_put(&s.memory,SP+40+8*(i-4),a[i],8));
    struct exo_efi_amd64_regs cpu={TARGET,SP,99,a[0],a[1],a[2],a[3]};
    assert(exo_efi_route_call(&t,0x200000,&mem,&cpu,exo_efi_services_dispatch,&s)==1);
    assert(!cpu.rax&&cpu.rip==BASE+0x1000&&cpu.rsp==SP+8&&calls==1);
    assert(ram[8192+84]==0x12&&ram[8192+86]==0x56&&ram[8192+124]==0x12);
    cpu.rip=TARGET;cpu.rsp=SP;cpu.rax=99;
    r.size=(size_t)(SP-BASE)+80;
    assert(exo_efi_route_call(&t,0x200000,&mem,&cpu,exo_efi_services_dispatch,&s)==-1);
    assert(calls==1&&cpu.rax==99&&cpu.rsp==SP&&cpu.rip==TARGET);
    r.size=sizeof ram;
    assert(!exo_efi_call_put(&s.memory,SP,TARGET,8));
    assert(exo_efi_route_call(&t,0x200000,&mem,&cpu,exo_efi_services_dispatch,&s)==-1&&calls==1);
    puts("AMD64 ten argument GOP trap and truncated stack rejection PASS");return 0;
}
