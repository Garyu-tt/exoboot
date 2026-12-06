/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/efi_image.h"
static unsigned char iso[128*2048];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof iso&&n<=sizeof iso-off);memcpy(p,iso+off,n);return 0;}
static void le(unsigned char *p,uint32_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(i*8));}
int main(void)
{
    unsigned char *p=iso+16*2048,*b=iso+17*2048,*end=iso+18*2048,*c=iso+19*2048,*f=iso+24*2048;
    p[0]=1;memcpy(p+1,"CD001",5);p[6]=1;p[80]=128;p[87]=128;p[129]=8;p[130]=8;
    memcpy(b+1,"CD001",5);b[6]=1;memcpy(b+7,"EL TORITO SPECIFICATION",23);b[71]=19;
    end[0]=255;memcpy(end+1,"CD001",5);end[6]=1;
    c[0]=1;c[1]=0xef;c[30]=0x55;c[31]=0xaa;
    unsigned sum=0;for(unsigned i=0;i<32;i+=2)sum+=exo_et_le16(c+i);
    le(c+28,0u-sum,2);c[32]=0x88;le(c+38,128,2);le(c+40,24,4);
    f[0]=0xeb;f[2]=0x90;le(f+11,512,2);f[13]=1;le(f+14,1,2);f[16]=2;
    le(f+17,16,2);le(f+19,128,2);le(f+22,1,2);f[510]=0x55;f[511]=0xaa;
    memset(f+3*512,0x33,512);memset(f+4*512,0x44,512);
    const struct exo_block_ops ops={rd,0,0};struct exo_block src={&ops,0,128,2048,1},out;
    struct exo_efi_image v;unsigned char scratch[2048],buf[1024];
    assert(!exo_efi_image_attach(&v,&out,&src,0,scratch,sizeof scratch)&&out.sectors==128&&out.readonly);
    assert(!exo_block_read(&out,3,2,buf,sizeof buf)&&buf[0]==0x33&&buf[512]==0x44);
    assert(exo_block_read(&out,127,2,buf,sizeof buf)==EXO_BLK_RANGE);
    assert(exo_block_write(&out,0,1,buf,sizeof buf)==EXO_BLK_READONLY);
    le(c+38,1,2);assert(!exo_efi_image_attach(&v,&out,&src,0,scratch,sizeof scratch));
    le(c+38,64,2);assert(exo_efi_image_attach(&v,&out,&src,0,scratch,sizeof scratch)==EXO_BLK_RANGE);
    le(c+38,0,2);le(f+19,500,2);assert(exo_efi_image_attach(&v,&out,&src,0,scratch,sizeof scratch)==EXO_BLK_RANGE);
    le(f+19,128,2);f[13]=3;assert(exo_efi_image_attach(&v,&out,&src,0,scratch,sizeof scratch)==EXO_BLK_INVALID);
    puts("EFI embedded FAT image extent PASS");return 0;
}
