/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_loaded_image.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[16*4096];
int main(void)
{
    unsigned char path[256],device[24],table[96],id[16]={0x42};
    size_t n=0;
    assert(!exo_efi_boot_path(EXO_PE_X64,path,sizeof path,&n));
    assert(n==52&&path[0]==4&&path[1]==4&&path[2]==48&&path[4]=='\\');
    assert(path[n-4]==0x7f&&path[n-3]==0xff&&path[n-2]==4);
    assert(!exo_efi_boot_path(EXO_PE_ARM64,path,sizeof path,&n)&&n==54);
    assert(exo_efi_boot_path(0,path,sizeof path,&n)==-1&&n==54);
    assert(exo_efi_boot_path(EXO_PE_X64,path,8,&n)==-1);
    assert(!exo_efi_boot_path(EXO_PE_X64,path,sizeof path,&n));
    assert(!exo_efi_vendor_path(id,device,sizeof device)&&device[4]==0x42&&device[20]==0x7f);
    struct exo_efi_loaded_image c={.system=BASE+0x100,.device=8,.path=BASE+0x300,
        .base=BASE+0x4000,.size=8192};
    assert(!exo_efi_loaded_image_table(&c,table,sizeof table));
    assert(exo_pe_u32(table)==0x1000&&exo_pe_u64(table+16)==c.system&&
       exo_pe_u64(table+32)==c.path&&exo_pe_u64(table+64)==c.base&&
       exo_pe_u64(table+72)==8192&&table[80]==1&&table[84]==2);
    c.options=BASE+512;assert(exo_efi_loaded_image_table(&c,table,sizeof table)==-1);c.options=0;
    struct exo_efi_memory m;struct exo_efi_services s;
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};struct exo_gmem g={&region,1};
    assert(!exo_efi_memory_init(&m,BASE,16)&&!exo_efi_allocate_at(&m,BASE,6,EXO_EFI_LOADER_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    assert(!exo_gmem_write(&g,BASE+0x200,table,sizeof table));
    assert(!exo_gmem_write(&g,c.path,path,n)&&!exo_gmem_write(&g,BASE+0x400,device,sizeof device));
    assert(!exo_efi_protocol_add(&s,42,exo_efi_loaded_image_guid,BASE+0x200));
    assert(!exo_efi_protocol_add(&s,8,exo_efi_device_path_guid,BASE+0x400));
    memcpy(ram+0x500,exo_efi_loaded_image_guid,16);
    uint64_t a[5]={42,BASE+0x500,BASE+0x520,0,0};
    assert(!exo_efi_services_dispatch(&s,16,a)&&exo_pe_u64(ram+0x520)==BASE+0x200);
    memcpy(ram+0x500,exo_efi_device_path_guid,16);a[0]=8;
    assert(!exo_efi_services_dispatch(&s,16,a)&&exo_pe_u64(ram+0x520)==BASE+0x400);
    puts("EFI Loaded Image and Device Path registry PASS");return 0;
}
