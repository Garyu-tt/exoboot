/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_file_ro.h"
#define BASE UINT64_C(0x100000)
static unsigned char disk[128*512],ram[16*4096],scratch[512],bounce[512];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof disk&&n<=sizeof disk-off);memcpy(p,disk+off,n);return 0;}
static void le(unsigned char *p,uint32_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(i*8));}
static void fat(unsigned c,unsigned v)
{unsigned off=512+c+c/2;if(c&1){disk[off]=(disk[off]&15)|(v<<4);disk[off+1]=v>>4;}else{disk[off]=v;disk[off+1]=(disk[off+1]&240)|(v>>8);}}
static void ent(unsigned char *p,const char *name,unsigned attr,unsigned cluster,unsigned size)
{memcpy(p,name,11);p[11]=attr;le(p+26,cluster,2);le(p+28,size,4);}
static uint64_t get(struct exo_efi_services *s,uint64_t p)
{uint64_t v;assert(!exo_efi_call_read64(&s->memory,p,&v));return v;}
int main(void)
{
    disk[0]=0xeb;le(disk+11,512,2);disk[13]=1;le(disk+14,1,2);disk[16]=1;
    le(disk+17,16,2);le(disk+19,128,2);le(disk+22,1,2);disk[510]=0x55;disk[511]=0xaa;
    fat(2,0xfff);fat(3,0xfff);fat(4,6);fat(6,0xfff);
    ent(disk+1024,"EFI        ",16,2,0);ent(disk+1536,"BOOT       ",16,3,0);
    ent(disk+2048,"BOOTX64 EFI",32,4,700);
    memset(disk+2560,0x45,512);memset(disk+3584,0x46,512);
    const struct exo_block_ops ops={rd,0,0};struct exo_block b={&ops,0,128,512,1};
    struct exo_fat f;assert(!exo_fat_open(&f,&b,scratch,sizeof scratch));
    struct exo_efi_memory m;struct exo_efi_services s;struct exo_efi_file_ro d;
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};struct exo_gmem g={&region,1};
    assert(!exo_efi_memory_init(&m,BASE,16)&&!exo_efi_allocate_at(&m,BASE,4,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    assert(!exo_efi_file_init(&d,&f,&s,BASE,BASE+128,BASE+256,bounce,sizeof bounce));
    uint64_t methods[10];for(unsigned i=0;i<10;i++)methods[i]=0x200000+i*16;
    unsigned char st[16],ft[88];assert(!exo_efi_file_tables(0x210000,methods,st,16,ft,88));
    assert(st[2]==1&&ft[2]==1);
    uint64_t a[5]={BASE,BASE+512,0,0,0};
    assert(!exo_efi_open_volume(&d,a)&&get(&s,BASE+512)==BASE+128);
    const char *name="\\efi\\boot\\bootx64.efi";
    for(size_t i=0;i<strlen(name);i++)ram[1024+2*i]=(unsigned char)name[i];
    a[0]=BASE+128;a[1]=BASE+512;a[2]=BASE+1024;a[3]=1;
    assert(!exo_efi_file_dispatch(&d,EXO_FILE_OPEN,a)&&get(&s,a[1])==BASE+256);
    a[0]=BASE+256;a[1]=500;assert(!exo_efi_file_dispatch(&d,EXO_FILE_SET_POSITION,a));
    a[1]=BASE+512;a[2]=BASE+4096;assert(!exo_efi_call_put(&s.memory,a[1],300,8));
    assert(!exo_efi_file_dispatch(&d,EXO_FILE_READ,a)&&get(&s,a[1])==200);
    assert(ram[4096]==0x45&&ram[4107]==0x45&&ram[4108]==0x46&&ram[4295]==0x46);
    assert(!exo_efi_file_dispatch(&d,EXO_FILE_GET_POSITION,a)&&get(&s,a[1])==700);
    assert(!exo_efi_file_dispatch(&d,EXO_FILE_READ,a)&&get(&s,a[1])==0);
    assert(exo_efi_file_dispatch(&d,EXO_FILE_WRITE,a)==EXO_EFI_FILE_RO);
    assert(!exo_efi_file_dispatch(&d,EXO_FILE_CLOSE,a));
    assert(exo_efi_file_dispatch(&d,EXO_FILE_READ,a)==EXO_EFI_INVALID);
    puts("EFI fallback file open, seek, fragmented read and close PASS");return 0;
}
