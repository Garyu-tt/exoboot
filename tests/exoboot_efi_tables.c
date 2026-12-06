/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_tables.h"
static uint64_t le(const unsigned char *p,unsigned n)
{uint64_t v=0;for(unsigned i=0;i<n;i++)v|=(uint64_t)p[i]<<(8*i);return v;}
static void verify(unsigned char *p,size_t n,uint64_t sig)
{
    assert(le(p,8)==sig&&le(p+8,4)==EXO_EFI_REVISION&&le(p+12,4)==n&&!le(p+20,4));
    uint32_t saved=(uint32_t)le(p+16,4);memset(p+16,0,4);
    assert(saved==exo_efi_crc32(p,n));exo_efi_table_put(p+16,saved,4);
}
int main(void)
{
    unsigned char bs[EXO_EFI_BS_BYTES],st[EXO_EFI_ST_BYTES];
    uint64_t slots[EXO_EFI_BS_SLOTS];
    assert(exo_efi_crc32("123456789",9)==0xcbf43926u);
    for(unsigned i=0;i<EXO_EFI_BS_SLOTS;i++)slots[i]=0x100000+i*16;
    slots[EXO_EFI_BS_RESERVED]=0;
    assert(!exo_efi_boot_table(bs,sizeof bs,slots));verify(bs,sizeof bs,EXO_EFI_BOOT_SIGNATURE);
    assert(le(bs+40,8)==slots[EXO_EFI_BS_ALLOCATE_PAGES]);
    assert(le(bs+232,8)==slots[EXO_EFI_BS_EXIT_BOOT_SERVICES]);
    assert(!le(bs+160,8)&&le(bs+368,8)==slots[43]);
    slots[0]=0;memset(bs,0xa5,sizeof bs);
    assert(exo_efi_boot_table(bs,sizeof bs,slots)==-1&&bs[0]==0xa5);
    slots[0]=0x100000;slots[17]=1;
    assert(exo_efi_boot_table(bs,sizeof bs,slots)==-1&&bs[0]==0xa5);
    struct exo_efi_st_config c={.vendor=0x200000,.runtime=0x210000,.boot=0x220000,
        .vendor_revision=1,.config_count=2,.config=0x230000};
    assert(!exo_efi_system_table(st,sizeof st,&c));verify(st,sizeof st,EXO_EFI_SYSTEM_SIGNATURE);
    assert(le(st+24,8)==c.vendor&&le(st+96,8)==c.boot&&le(st+104,8)==2);
    assert(le(st+112,8)==c.config&&!le(st+36,4));
    c.config=0;memset(st,0xa5,sizeof st);
    assert(exo_efi_system_table(st,sizeof st,&c)==-1&&st[0]==0xa5);
    puts("EFI 64-bit table layout and CRC PASS");return 0;
}
