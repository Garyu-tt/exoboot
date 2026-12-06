/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/sata_fis.h"
static unsigned reads,writes,flushes;
static unsigned char disk[4096];
static int rd(void *c,uint64_t o,void *p,size_t n)
{(void)c;assert(o<=sizeof disk&&n<=sizeof disk-o);reads++;memcpy(p,disk+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *p,size_t n)
{(void)c;assert(o<=sizeof disk&&n<=sizeof disk-o);writes++;memcpy(disk+o,p,n);return 0;}
static int fl(void *c){(void)c;flushes++;return 0;}
int main(void)
{
    const struct exo_block_ops ops={rd,wr,fl};struct exo_block d={&ops,0,8,512,0};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&d));
    unsigned char fis[20]={0x27,0x80,EXO_ATA_ID},status[20],buf[1024];
    size_t used;struct exo_sata_request q;
    assert(!exo_sata_execute(&bus,fis,20,buf,sizeof buf,EXO_SATA_IN,&used,status));
    assert(used==512&&status[0]==0x34&&status[2]==0x50&&!reads);
    fis[2]=EXO_ATA_WRITE_EXT;fis[7]=0x40;fis[4]=2;fis[12]=2;memset(buf,0x5a,sizeof buf);
    assert(!exo_sata_execute(&bus,fis,20,buf,sizeof buf,EXO_SATA_OUT,&used,status)&&used==1024&&writes==1);
    fis[2]=EXO_ATA_READ_EXT;memset(buf,0,sizeof buf);
    assert(!exo_sata_execute(&bus,fis,20,buf,sizeof buf,EXO_SATA_IN,&used,status)&&reads==1&&buf[0]==0x5a);
    assert(exo_sata_execute(&bus,fis,20,buf,sizeof buf,EXO_SATA_OUT,&used,status)==EXO_ATA_ABRT&&!used&&reads==1);
    fis[4]=7;assert(exo_sata_execute(&bus,fis,20,buf,sizeof buf,EXO_SATA_IN,&used,status)==EXO_ATA_IDNF&&status[3]==16);
    fis[4]=0;fis[12]=0;assert(exo_sata_decode(fis,20,&q)==EXO_ATA_ABRT);
    fis[12]=1;fis[10]=1;assert(!exo_sata_decode(fis,20,&q)&&q.lba==(UINT64_C(1)<<40));
    fis[10]=0;fis[2]=EXO_ATA_READ;fis[7]=0x4a;assert(!exo_sata_decode(fis,20,&q)&&q.lba==0x0a000000);
    fis[13]=1;assert(exo_sata_decode(fis,20,&q)==EXO_ATA_ABRT);fis[13]=0;
    fis[2]=EXO_ATA_FLUSH;assert(!exo_sata_execute(&bus,fis,20,0,0,EXO_SATA_NONE,&used,status)&&flushes==1&&!used);
    fis[1]=0;assert(exo_sata_decode(fis,20,&q)==EXO_ATA_ABRT);
    assert(exo_sata_decode(fis,19,&q)==EXO_ATA_ABRT);
    puts("SATA register FIS command bridge PASS");return 0;
}
