/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/optical_scsi.h"
static unsigned calls,fail;
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=8192&&n<=8192-off);calls++;if(fail)return -1;memset(p,(int)(off/2048),n);return 0;}
int main(void)
{
    const struct exo_block_ops ops={rd,0,0};
    struct exo_block iso={&ops,0,4,2048,1};
    struct exo_media_bus bus={0};struct exo_scsi_sense sense={0};
    unsigned char cdb[12]={0},buf[4096];size_t used;
    assert(exo_optical_execute(&bus,&sense,cdb,6,buf,sizeof buf,&used)==2&&sense.asc==0x3a&&!used);
    cdb[0]=3;cdb[4]=18;
    assert(!exo_optical_execute(&bus,&sense,cdb,6,buf,sizeof buf,&used)&&used==18&&buf[2]==2&&buf[12]==0x3a&&!sense.key);
    cdb[0]=0x12;cdb[4]=36;
    assert(!exo_optical_execute(&bus,&sense,cdb,12,buf,sizeof buf,&used)&&used==36&&buf[0]==5&&buf[1]==0x80);
    assert(!exo_media_attach(&bus,EXO_MEDIA_OPTICAL,&iso));
    memset(cdb,0,sizeof cdb);cdb[0]=0x25;
    assert(!exo_optical_execute(&bus,&sense,cdb,10,buf,sizeof buf,&used)&&used==8);
    assert(exo_scsi_be32(buf)==3&&exo_scsi_be32(buf+4)==2048);
    cdb[0]=0x28;cdb[5]=2;cdb[8]=2;
    assert(!exo_optical_execute(&bus,&sense,cdb,10,buf,sizeof buf,&used)&&used==4096&&buf[0]==2&&calls==1);
    cdb[5]=3;
    assert(exo_optical_execute(&bus,&sense,cdb,10,buf,sizeof buf,&used)==2&&sense.asc==0x21&&!used&&calls==1);
    cdb[5]=0;
    assert(exo_optical_execute(&bus,&sense,cdb,10,buf,2048,&used)==2&&sense.asc==0x24&&calls==1);
    cdb[0]=0x2a;assert(exo_optical_execute(&bus,&sense,cdb,10,buf,sizeof buf,&used)==2&&calls==1);
    memset(cdb,0,sizeof cdb);cdb[0]=0xa8;cdb[9]=1;fail=1;
    assert(exo_optical_execute(&bus,&sense,cdb,12,buf,sizeof buf,&used)==2&&sense.key==3&&sense.asc==0x11);
    fail=0;assert(!exo_optical_execute(&bus,&sense,cdb,12,buf,sizeof buf,&used)&&used==2048);
    cdb[9]=0;assert(!exo_optical_execute(&bus,&sense,cdb,12,buf,sizeof buf,&used)&&!used);
    puts("Optical SCSI subset PASS");return 0;
}
