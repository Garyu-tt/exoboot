/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/removable_scsi.h"
struct mem {unsigned char bytes[4096];unsigned reads,writes,flushes,fail;};
static int rd(void *ctx,uint64_t off,void *buf,size_t n)
{struct mem *m=ctx;assert(off<=sizeof m->bytes&&n<=sizeof m->bytes-off);++m->reads;memcpy(buf,m->bytes+off,n);return 0;}
static int wr(void *ctx,uint64_t off,const void *buf,size_t n)
{struct mem *m=ctx;assert(off<=sizeof m->bytes&&n<=sizeof m->bytes-off);++m->writes;memcpy(m->bytes+off,buf,n);return 0;}
static int fl(void *ctx){struct mem *m=ctx;++m->flushes;return (int)m->fail;}
int main(void)
{
    struct mem disk={0};
    const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block b={&ops,&disk,8,512,0};
    struct exo_rm_manager m={0};
    struct exo_rs_target t={EXO_RM_USB0,0,{0}};
    unsigned char buf[512],cdb[10]={0};
    size_t used=99;
    cdb[0]=0x12;cdb[4]=36;
    assert(!exo_rs_execute(&m,&t,cdb,6,EXO_RS_IN,buf,sizeof buf,&used));
    assert(used==36&&buf[0]==0&&buf[1]==0x80);
    memset(cdb,0,sizeof cdb);
    assert(exo_rs_execute(&m,&t,cdb,6,EXO_RS_NONE,NULL,0,&used)==2&&t.sense.asc==0x3a);
    assert(!exo_rm_insert(&m,EXO_RM_USB0,&b,1,&t.generation));
    assert(!exo_rs_execute(&m,&t,cdb,6,EXO_RS_NONE,NULL,0,&used));
    cdb[0]=0x25;
    assert(!exo_rs_execute(&m,&t,cdb,10,EXO_RS_IN,buf,sizeof buf,&used));
    assert(used==8&&exo_scsi_be32(buf)==7&&exo_scsi_be32(buf+4)==512);
    cdb[0]=0x2a;cdb[5]=7;cdb[8]=1;memset(buf,0x5a,sizeof buf);
    assert(!exo_rs_execute(&m,&t,cdb,10,EXO_RS_OUT,buf,sizeof buf,&used)&&used==512);
    assert(disk.writes==1);
    for(size_t n=0;n<512;n++)
        assert(exo_rs_execute(&m,&t,cdb,10,EXO_RS_OUT,buf,n,&used)==2&&!used);
    assert(disk.writes==1);
    assert(exo_rs_execute(&m,&t,cdb,10,EXO_RS_IN,buf,sizeof buf,&used)==2);
    cdb[5]=8;
    assert(exo_rs_execute(&m,&t,cdb,10,EXO_RS_OUT,buf,sizeof buf,&used)==2&&t.sense.asc==0x21);
    cdb[0]=0x28;cdb[5]=7;memset(buf,0,sizeof buf);
    assert(!exo_rs_execute(&m,&t,cdb,10,EXO_RS_IN,buf,sizeof buf,&used));
    assert(disk.reads==1&&buf[0]==0x5a&&buf[511]==0x5a);
    memset(cdb,0,sizeof cdb);cdb[0]=0x35;disk.fail=1;
    assert(exo_rs_execute(&m,&t,cdb,10,EXO_RS_NONE,NULL,0,&used)==2);
    assert(disk.flushes==1&&t.sense.asc==0x0c);
    memset(cdb,0,sizeof cdb);cdb[0]=3;cdb[4]=18;
    assert(!exo_rs_execute(&m,&t,cdb,6,EXO_RS_IN,buf,sizeof buf,&used));
    assert(used==18&&buf[12]==0x0c&&!t.sense.key);
    disk.fail=0;
    uint64_t old=t.generation;
    assert(!exo_rm_request_eject(&m,t.slot,old));
    assert(!exo_rm_ack_quiesced(&m,t.slot,old));
    memset(cdb,0,sizeof cdb);
    assert(exo_rs_execute(&m,&t,cdb,6,EXO_RS_NONE,NULL,0,&used)==2);
    assert(!exo_rm_finish_eject(&m,t.slot,old));
    b.readonly=1;uint64_t newgen;
    assert(!exo_rm_insert(&m,t.slot,&b,1,&newgen));
    assert(exo_rs_execute(&m,&t,cdb,6,EXO_RS_NONE,NULL,0,&used)==2);
    t.generation=newgen;cdb[0]=0x1a;cdb[2]=0x3f;cdb[4]=4;
    assert(!exo_rs_execute(&m,&t,cdb,6,EXO_RS_IN,buf,sizeof buf,&used)&&buf[2]==0x80);
    memset(cdb,0,sizeof cdb);cdb[0]=0x2a;cdb[8]=1;
    assert(exo_rs_execute(&m,&t,cdb,10,EXO_RS_OUT,buf,sizeof buf,&used)==2);
    assert(t.sense.key==7&&disk.writes==1);
    puts("Removable SCSI: PASS");return 0;
}
