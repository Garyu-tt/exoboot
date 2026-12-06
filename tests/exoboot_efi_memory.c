/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_memory.h"
int main(void)
{
    struct exo_efi_memory m;unsigned char bytes[128*40];size_t n=0;uint64_t key=0,a=0;
    assert(exo_efi_memory_init(&m,1,16)==-1);
    assert(!exo_efi_memory_init(&m,0x100000,16));
    assert(exo_efi_get_map(&m,NULL,&n,&key)==-2&&n==40&&!key);
    assert(!exo_efi_allocate_at(&m,0x104000,2,EXO_EFI_LOADER_CODE)&&m.count==3&&m.key==2);
    assert(exo_efi_allocate_at(&m,0x104000,1,EXO_EFI_LOADER_DATA)==-1&&m.key==2);
    assert(!exo_efi_allocate_any(&m,2,EXO_EFI_BOOT_DATA,&a)&&a==0x100000&&m.count==4);
    n=sizeof bytes;assert(!exo_efi_get_map(&m,bytes,&n,&key)&&n==160&&key==3&&bytes[0]==4&&bytes[24]==2);
    assert(exo_efi_free(&m,0x104000,1)==-1&&m.key==3);
    assert(!exo_efi_free(&m,0x104000,2)&&m.count==2&&m.ranges[1].pages==14);
    assert(exo_efi_exit(&m,key)==-1&&!m.exited);
    assert(!exo_efi_free(&m,a,2)&&m.count==1&&m.ranges[0].pages==16);
    n=sizeof bytes;assert(!exo_efi_get_map(&m,bytes,&n,&key)&&n==40);
    assert(!exo_efi_exit(&m,key)&&m.exited);
    assert(exo_efi_allocate_any(&m,1,EXO_EFI_BOOT_DATA,&a)==-1);
    assert(exo_efi_get_map(&m,bytes,&n,&key)==-1);
    assert(!exo_efi_memory_init(&m,0x100000,16));
    assert(!exo_efi_allocate_at(&m,0x108000,4,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_allocate_max(&m,3,EXO_EFI_LOADER_DATA,0x10afff,&a)&&a==0x105000);
    uint64_t old=m.key;
    assert(exo_efi_allocate_max(&m,6,EXO_EFI_LOADER_DATA,0x10afff,&a)==-1&&m.key==old&&a==0x105000);
    assert(!exo_efi_allocate_max(&m,1,EXO_EFI_LOADER_DATA,0x104ffe,&a)&&a==0x103000);
    /* An inclusive maximum at UINT64_MAX must not overflow. */
    assert(!exo_efi_allocate_max(&m,4,EXO_EFI_LOADER_DATA,UINT64_MAX,&a)&&a==0x10c000);
    assert(exo_efi_allocate_max(&m,UINT64_MAX,EXO_EFI_LOADER_DATA,UINT64_MAX,&a)==-1);
    puts("EFI memory map allocation, inclusive max and exit key PASS");return 0;
}
