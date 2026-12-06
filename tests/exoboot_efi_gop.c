/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_gop.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[32*4096];
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_services s;
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};struct exo_gmem g={&region,1};
    assert(!exo_efi_memory_init(&m,BASE,32));
    assert(!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_allocate_at(&m,BASE+8192,4,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    struct exo_gop d;
    assert(exo_gop_init(&d,&s,BASE,BASE+32768,64,64,64)==-1);
    assert(!exo_gop_init(&d,&s,BASE,BASE+8192,64,64,64));
    uint64_t methods[3]={0x200000,0x200010,0x200020};
    unsigned char iface[32],mode[40],info[36];
    assert(!exo_gop_tables(&d,BASE+128,BASE+256,methods,iface,32,mode,40,info,36));
    assert(mode[0]==1&&mode[16]==36&&mode[33]==64&&info[4]==64&&info[8]==64&&info[12]==1&&info[32]==64);
    assert(!exo_gmem_write(&g,BASE,iface,32)&&!exo_gmem_write(&g,BASE+128,mode,40)&&!exo_gmem_write(&g,BASE+256,info,36));
    assert(!exo_efi_protocol_add(&s,10,exo_efi_gop_guid,BASE));
    uint64_t a[5]={BASE,0,BASE+512,BASE+520,0},ptr=0,n=0;
    assert(!exo_gop_dispatch(&d,0,a));
    assert(!exo_efi_call_read64(&s.memory,a[2],&n)&&n==36);
    assert(!exo_efi_call_read64(&s.memory,a[3],&ptr)&&ptr==BASE+24576);
    assert(!memcmp(ram+24576,info,36));
    uint64_t f[5]={ptr,0,0,0,0};
    assert(!exo_efi_services_dispatch(&s,6,f));
    a[3]=a[2];assert(exo_gop_dispatch(&d,0,a)==EXO_EFI_INVALID);
    a[3]=BASE+32768;assert(exo_gop_dispatch(&d,0,a)==EXO_EFI_INVALID);
    memset(ram+8192,0xff,16384);ram[24576]=0xaa;
    assert(!exo_gop_dispatch(&d,1,a)&&ram[8192]==0&&ram[24575]==0&&ram[24576]==0xaa);
    a[1]=1;assert(exo_gop_dispatch(&d,1,a)==EXO_EFI_UNSUPPORTED);
    a[1]=0;assert(exo_gop_dispatch(&d,2,a)==EXO_EFI_UNSUPPORTED);
    assert(!exo_efi_exit(&m,m.key)&&exo_gop_dispatch(&d,1,a)==EXO_EFI_UNSUPPORTED);
    puts("EFI GOP fixed-mode query, pool and framebuffer clear PASS");return 0;
}
