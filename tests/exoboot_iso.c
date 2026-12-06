/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/storage/iso9660.h"
static unsigned char image[24*2048];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof image&&n<=sizeof image-off);memcpy(p,image+off,n);return 0;}
static unsigned char *desc(unsigned lba,unsigned type)
{unsigned char *p=image+lba*2048;memset(p,0,2048);p[0]=type;memcpy(p+1,"CD001",5);p[6]=1;return p;}
int main(void)
{
    const struct exo_block_ops ops={rd,0,0};struct exo_block b={&ops,0,24,2048,1};
    unsigned char buf[2048];struct exo_iso_info info={0};
    unsigned char *boot=desc(16,0);
    memcpy(boot+7,"EL TORITO SPECIFICATION",23);
    unsigned char *p=desc(17,1);
    memset(p+40,' ',32);memcpy(p+40,"EXOBOOT_TEST",12);
    p[80]=24;p[87]=24;p[129]=8;p[130]=8;
    unsigned char *end=desc(18,255);
    assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==0);
    assert(info.volume_blocks==24&&info.boot_record_present&&!strcmp(info.volume_id,"EXOBOOT_TEST"));
    boot[7]='?';assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==0&&!info.boot_record_present);
    p[87]=23;assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID&&info.volume_blocks==24);
    p[87]=24;p[129]=4;assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);p[129]=8;
    p[80]=18;p[87]=18;assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);p[80]=24;p[87]=24;
    end[6]=2;assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);end[6]=1;
    b.readonly=0;assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);b.readonly=1;
    assert(exo_iso_inspect(&b,buf,2047,&info)==EXO_BLK_INVALID);
    b.sectors=17;assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_RANGE);b.sectors=24;
    desc(16,255);assert(exo_iso_inspect(&b,buf,sizeof buf,&info)==EXO_BLK_INVALID);
    puts("ISO9660 descriptor inspection PASS");return 0;
}
