/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/storage/el_torito.h"
static unsigned char image[40*2048];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof image&&n<=sizeof image-off);memcpy(p,image+off,n);return 0;}
static unsigned char *desc(unsigned lba,unsigned type)
{unsigned char *p=image+lba*2048;p[0]=type;memcpy(p+1,"CD001",5);p[6]=1;return p;}
static void checksum(unsigned char *p)
{p[28]=p[29]=0;unsigned sum=0;for(unsigned i=0;i<32;i+=2)sum+=exo_et_le16(p+i);
uint16_t v=(uint16_t)(0u-sum);p[28]=(unsigned char)v;p[29]=(unsigned char)(v>>8);}
int main(void)
{
    const struct exo_block_ops ops={rd,0,0};struct exo_block b={&ops,0,40,2048,1};
    unsigned char buf[2048];struct exo_et_catalog c={0};
    unsigned char *boot=desc(16,0);memcpy(boot+7,"EL TORITO SPECIFICATION",23);boot[71]=20;
    unsigned char *p=desc(17,1);p[80]=40;p[87]=40;p[129]=8;p[130]=8;desc(18,255);
    unsigned char *cat=image+20*2048;cat[0]=1;cat[30]=0x55;cat[31]=0xaa;checksum(cat);
    cat[32]=0x88;cat[38]=4;cat[40]=22;
    assert(exo_et_inspect(&b,buf,sizeof buf,&c)==0&&c.count==1&&c.entries[0].platform==0);
    cat[64]=0x91;cat[65]=0xef;cat[66]=1;cat[96]=0x88;cat[102]=1;cat[104]=25;
    assert(exo_et_inspect(&b,buf,sizeof buf,&c)==0&&c.count==2&&c.entries[1].platform==0xef);
    cat[102]=0;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==0&&c.entries[1].load_sectors==0);
    cat[104]=40;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_INVALID&&c.count==2);cat[104]=25;
    cat[38]=255;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_INVALID);cat[38]=4;
    cat[66]=63;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_UNSUPPORTED);cat[66]=1;
    cat[96]=0x44;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_UNSUPPORTED);cat[96]=0x88;
    cat[108]=1;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_UNSUPPORTED);cat[108]=0;
    cat[28]^=1;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_INVALID);checksum(cat);
    boot[71]=40;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_INVALID);boot[71]=20;
    cat[64]=0x90;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_UNSUPPORTED);cat[64]=0x91;
    b.readonly=0;assert(exo_et_inspect(&b,buf,sizeof buf,&c)==EXO_BLK_INVALID);
    puts("El Torito catalog inspection PASS");return 0;
}
