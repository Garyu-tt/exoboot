/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/partition_inspect.h"
static unsigned char disk[64*512];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof disk&&n<=sizeof disk-off);memcpy(p,disk+off,n);return 0;}
static void le(unsigned char *p,uint64_t v,unsigned n)
{for(unsigned i=0;i<n;i++){p[i]=(unsigned char)v;v>>=8;}}
static void crc_header(unsigned char *p)
{le(p+16,0,4);le(p+16,exo_pt_crc(UINT32_MAX,p,92)^UINT32_MAX,4);}
int main(void)
{
    const struct exo_block_ops ops={rd,0,0};
    struct exo_block b={&ops,0,64,512,1};struct exo_partition_info info={0};
    unsigned char buf[512];
    assert(!exo_partition_inspect(&b,buf,sizeof buf,&info)&&info.kind==EXO_PART_NONE);
    disk[510]=0x55;disk[511]=0xaa;unsigned char *m=disk+446;
    m[4]=0x83;le(m+8,8,4);le(m+12,20,4);
    assert(!exo_partition_inspect(&b,buf,sizeof buf,&info)&&info.kind==EXO_PART_MBR&&info.entries==1);
    le(m+12,100,4);assert(exo_partition_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);
    m[4]=0xee;le(m+8,1,4);le(m+12,63,4);
    unsigned char *h=disk+512,*t=disk+1024;
    memcpy(h,"EFI PART",8);le(h+8,0x10000,4);le(h+12,92,4);le(h+24,1,8);le(h+32,63,8);
    le(h+40,4,8);le(h+48,60,8);le(h+72,2,8);le(h+80,4,4);le(h+84,128,4);
    t[0]=1;le(t+32,8,8);le(t+40,12,8);
    le(h+88,exo_pt_crc(UINT32_MAX,t,512)^UINT32_MAX,4);crc_header(h);
    assert(!exo_partition_inspect(&b,buf,sizeof buf,&info)&&info.kind==EXO_PART_GPT&&info.entries==1);
    h[16]^=1;assert(exo_partition_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);h[16]^=1;
    t[50]^=1;assert(exo_partition_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);t[50]^=1;
    le(t+40,61,8);le(h+88,exo_pt_crc(UINT32_MAX,t,512)^UINT32_MAX,4);crc_header(h);
    assert(exo_partition_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);
    b.readonly=0;assert(exo_partition_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);
    assert((exo_pt_crc(UINT32_MAX,(const unsigned char *)"123456789",9)^UINT32_MAX)==0xcbf43926);
    puts("Partition inspection PASS");return 0;
}
