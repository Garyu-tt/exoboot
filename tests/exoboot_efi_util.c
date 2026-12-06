/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_pool_protocol.h"
#include "../exoboot/core/efi_amd64_call.h"
#define BASE UINT64_C(0x100000)
#define BOOT UINT64_C(0x200000)
static unsigned char ram[16384],expected[2048];
int main(void)
{
    struct exo_gmem_region r={BASE,sizeof ram,ram,3};struct exo_gmem g={&r,1};
    struct exo_efi_memory m;struct exo_efi_services s;
    assert(!exo_efi_memory_init(&m,BASE,4)&&!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    memcpy(ram+512,"123456789",9);
    uint64_t a[5]={BASE+512,9,BASE+528,0,0};
    assert(!exo_efi_services_dispatch(&s,40,a));
    assert(ram[528]==0x26&&ram[529]==0x39&&ram[530]==0xf4&&ram[531]==0xcb);
    for(unsigned i=0;i<sizeof expected;i++)ram[1024+i]=(unsigned char)(i%251);
    memcpy(expected,ram+1024,sizeof expected);
    memmove(expected+17,expected,1300);
    a[0]=BASE+1041;a[1]=BASE+1024;a[2]=1300;
    assert(!exo_efi_services_dispatch(&s,41,a)&&!memcmp(expected,ram+1024,sizeof expected));
    memmove(expected,expected+17,1300);
    a[0]=BASE+1024;a[1]=BASE+1041;
    assert(!exo_efi_services_dispatch(&s,41,a)&&!memcmp(expected,ram+1024,sizeof expected));
    a[0]=BASE+sizeof ram-8;a[1]=16;a[2]=0xff;
    assert(exo_efi_services_dispatch(&s,42,a)==EXO_EFI_INVALID&&ram[sizeof ram-1]==0);
    assert(!exo_efi_call_put(&s.memory,BASE+0x3008,BASE+0x1000,8));
    struct exo_efi_amd64_regs cpu={BOOT+42*16,BASE+0x3008,99,BASE+1024,700,0x7a,0};
    assert(exo_efi_amd64_call(BOOT,&g,&cpu,exo_efi_services_dispatch,&s)==1&&!cpu.rax);
    for(unsigned i=0;i<700;i++)assert(ram[1024+i]==0x7a);
    assert(!exo_efi_exit(&m,m.key)&&exo_efi_services_dispatch(&s,42,a)==EXO_EFI_UNSUPPORTED);
    puts("EFI CRC32 CopyMem SetMem checked utility services PASS");return 0;
}
