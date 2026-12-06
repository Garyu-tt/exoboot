/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/fat_boot.h"
static unsigned char disk[128*512];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof disk&&n<=sizeof disk-off);memcpy(p,disk+off,n);return 0;}
static void le(unsigned char *p,uint32_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(i*8));}
static void fat(unsigned c,unsigned v)
{unsigned off=512+c+c/2;if(c&1){disk[off]=(disk[off]&15)|(v<<4);disk[off+1]=v>>4;}else{disk[off]=v;disk[off+1]=(disk[off+1]&240)|(v>>8);}}
static void ent(unsigned char *p,const char *name,unsigned attr,unsigned cluster,unsigned size)
{memcpy(p,name,11);p[11]=attr;le(p+26,cluster,2);le(p+28,size,4);}
int main(void)
{
    disk[0]=0xeb;le(disk+11,512,2);disk[13]=1;le(disk+14,1,2);disk[16]=1;
    le(disk+17,16,2);le(disk+19,128,2);le(disk+22,1,2);disk[510]=0x55;disk[511]=0xaa;
    fat(2,0xfff);fat(3,0xfff);fat(4,6);fat(6,0xfff);
    ent(disk+1024,"EFI        ",16,2,0);ent(disk+1536,"BOOT       ",16,3,0);
    ent(disk+2048,"BOOTX64 EFI",32,4,700);
    memset(disk+2560,0x45,512);memset(disk+3584,0x46,512);
    const struct exo_block_ops ops={rd,0,0};struct exo_block b={&ops,0,128,512,1};
    unsigned char scratch[512],out[700];struct exo_fat f;struct exo_fat_entry e;size_t used;
    assert(!exo_fat_open(&f,&b,scratch,sizeof scratch)&&f.bits==12);
    assert(!exo_fat_boot_entry(&f,0,&e)&&e.size==700);
    assert(exo_fat_boot_entry(&f,1,&e)==-1);
    assert(!exo_fat_read_file(&f,&e,out,sizeof out,&used)&&used==700&&out[0]==0x45&&out[699]==0x46);
    fat(6,4);assert(exo_fat_read_file(&f,&e,out,sizeof out,&used)==-1&&!used);
    fat(4,0xfff);assert(exo_fat_read_file(&f,&e,out,sizeof out,&used)==-1&&!used);
    fat(4,6);fat(6,0xfff);
    assert(exo_fat_read_file(&f,&e,out,699,&used)==-1&&!used);
    ent(disk+2080,"BOOTX64 EFI",32,4,700);assert(exo_fat_boot_entry(&f,0,&e)==-1);
    puts("FAT boot path and fragmented file PASS");return 0;
}
