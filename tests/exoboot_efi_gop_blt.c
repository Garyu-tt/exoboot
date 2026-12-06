/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_gop_blt.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[16*4096],row[64];
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_services s;
    struct exo_gmem_region r={BASE,sizeof ram,ram,3};struct exo_gmem mem={&r,1};
    assert(!exo_efi_memory_init(&m,BASE,16));
    assert(!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_allocate_at(&m,BASE+8192,1,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&mem,42));
    struct exo_gop g;assert(!exo_gop_init(&g,&s,BASE,BASE+8192,8,8,10));
    unsigned char *fb=ram+8192;ram[512]=0x11;ram[513]=0x22;ram[514]=0x33;
    uint64_t a[10]={BASE,BASE+512,EXO_GOP_FILL,0,0,1,1,3,2,0};
    assert(!exo_gop_blt(&g,a,row,sizeof row)&&fb[44]==0x11&&fb[46]==0x33&&fb[84]==0x11);
    assert(!fb[40]&&!fb[56]&&!fb[124]);
    a[2]=EXO_GOP_VIDEO_TO_BUFFER;a[3]=1;a[4]=1;a[5]=0;a[6]=0;a[1]=BASE+1024;a[9]=16;
    assert(!exo_gop_blt(&g,a,row,sizeof row)&&ram[1024]==0x11&&ram[1040]==0x11&&!ram[1036]);
    ram[1024]=0x77;ram[1040]=0x88;
    a[2]=EXO_GOP_BUFFER_TO_VIDEO;a[3]=0;a[4]=0;a[5]=2;a[6]=3;
    assert(!exo_gop_blt(&g,a,row,sizeof row)&&fb[128]==0x77&&fb[168]==0x88);
    a[2]=EXO_GOP_VIDEO_TO_VIDEO;a[3]=2;a[4]=3;a[5]=3;a[6]=4;
    assert(!exo_gop_blt(&g,a,row,sizeof row)&&fb[172]==0x77&&fb[212]==0x88);
    a[5]=7;assert(exo_gop_blt(&g,a,row,sizeof row)==EXO_EFI_INVALID&&fb[172]==0x77);
    a[2]=EXO_GOP_BUFFER_TO_VIDEO;a[5]=0;a[6]=0;a[1]=g.frame;a[3]=0;a[4]=0;
    assert(exo_gop_blt(&g,a,row,sizeof row)==EXO_EFI_INVALID&&!fb[0]);
    a[1]=BASE+sizeof ram-16;a[9]=16;
    assert(exo_gop_blt(&g,a,row,sizeof row)==EXO_EFI_INVALID&&!fb[0]);
    assert(!exo_efi_exit(&m,m.key)&&exo_gop_blt(&g,a,row,sizeof row)==EXO_EFI_UNSUPPORTED);
    puts("EFI GOP four BLT operations and overlap/bounds PASS");return 0;
}
