/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_block_io.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[16384],disk[4096],scratch[4096];
static unsigned reads,writes,flushes,fail;
static int rd(void *c,uint64_t o,void *p,size_t n)
{(void)c;reads++;if(fail)return -1;assert(o<=sizeof disk&&n<=sizeof disk-o);memcpy(p,disk+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *p,size_t n)
{(void)c;writes++;assert(o<=sizeof disk&&n<=sizeof disk-o);memcpy(disk+o,p,n);return 0;}
static int fl(void *c){(void)c;flushes++;return 0;}
int main(void)
{
    const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block raw={&ops,0,8,512,0},iso={&ops,0,2,2048,1};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&raw)&&!exo_media_attach(&bus,1,&iso));
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};
    struct exo_gmem g={&region,1};struct exo_efi_memory m;
    assert(!exo_efi_memory_init(&m,BASE,4));
    struct exo_efi_block_io d,o;
    assert(!exo_efi_block_init(&d,&bus,0,&g,&m,BASE,7,scratch,sizeof scratch,1));
    assert(!exo_efi_block_init(&o,&bus,1,&g,&m,BASE+128,8,scratch,sizeof scratch,1));
    uint64_t methods[4]={0x200000,0x200010,0x200020,0x200030};
    unsigned char iface[48],desc[32];
    assert(!exo_efi_block_tables(&o,BASE+256,methods,iface,sizeof iface,desc,sizeof desc));
    assert(desc[0]==8&&desc[4]==1&&desc[5]==1&&desc[7]==1&&desc[13]==8&&desc[24]==1);
    memset(disk+512,0x5a,512);
    uint64_t a[5]={BASE,7,1,512,BASE+4096};
    assert(!exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_READ,a)&&reads==1&&ram[4096]==0x5a);
    fail=1;disk[512]=0xff;
    assert(exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_READ,a)==EXO_EFI_BLOCK_DEVICE_ERROR&&ram[4096]==0x5a);fail=0;
    a[3]=513;assert(exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_READ,a)==EXO_EFI_BLOCK_BAD_SIZE&&reads==2);
    a[3]=512;a[4]=BASE+sizeof ram;assert(exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_READ,a)==EXO_EFI_INVALID&&reads==2);
    a[4]=BASE+4096;a[1]=8;assert(exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_READ,a)==EXO_EFI_BLOCK_CHANGED);
    a[1]=7;a[2]=8;assert(exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_READ,a)==EXO_EFI_INVALID);
    a[2]=2;assert(!exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_WRITE,a)&&writes==1&&disk[1024]==0x5a);
    assert(!exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_FLUSH,a)&&flushes==1);
    a[0]=BASE+128;a[1]=8;a[2]=0;a[3]=2048;
    assert(!exo_efi_block_dispatch(&o,EXO_EFI_BLOCK_READ,a)&&reads==3);
    assert(exo_efi_block_dispatch(&o,EXO_EFI_BLOCK_WRITE,a)==EXO_EFI_BLOCK_WRITE_PROTECTED&&writes==1);
    assert(!exo_media_detach(&bus,1));
    assert(exo_efi_block_dispatch(&o,EXO_EFI_BLOCK_READ,a)==EXO_EFI_BLOCK_NO_MEDIA);
    assert(!exo_efi_exit(&m,m.key));
    assert(exo_efi_block_dispatch(&d,EXO_EFI_BLOCK_FLUSH,a)==EXO_EFI_UNSUPPORTED);
    puts("EFI Block I/O disk and optical dispatch PASS");return 0;
}
