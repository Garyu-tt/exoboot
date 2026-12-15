/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/removable_media.h"
struct mem { unsigned char data[4096]; unsigned writes, reads, flushes, fail; };
static int rd(void *ctx,uint64_t o,void *p,size_t n)
{
    struct mem *m=ctx;
    assert(o<=sizeof m->data && n<=sizeof m->data-o);
    memcpy(p,m->data+o,n);++m->reads;return 0;
}
static int wr(void *ctx,uint64_t o,const void *p,size_t n)
{
    struct mem *m=ctx;
    assert(o<=sizeof m->data && n<=sizeof m->data-o);
    memcpy(m->data+o,p,n);++m->writes;return 0;
}
static int fl(void *ctx){struct mem *m=ctx;++m->flushes;return (int)m->fail;}
int main(void)
{
    struct mem disk={0},iso={0};
    const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block d={&ops,&disk,8,512,0},i={&ops,&iso,2,2048,1};
    struct exo_rm_manager m={0};
    uint64_t gen=0,other=0;
    unsigned char buf[512]={42};
    assert(exo_rm_insert(&m,EXO_RM_ISO,&d,1,&gen)==EXO_BLK_INVALID && !gen);
    assert(exo_rm_insert(&m,EXO_RM_USB0,&d,1,&gen)==0 && gen==1);
    assert(exo_rm_insert(&m,EXO_RM_USB1,&d,2,&other)==EXO_RM_BUSY && !other);
    struct exo_block alias=d;
    assert(exo_rm_insert(&m,EXO_RM_USB1,&alias,1,&other)==EXO_RM_BUSY);
    assert(exo_rm_insert(&m,EXO_RM_ISO,&i,3,&other)==0 && other==2);
    assert(exo_rm_write(&m,EXO_RM_ISO,other,0,1,buf,sizeof buf)==EXO_BLK_INVALID);
    unsigned char big[2048]={0};
    assert(exo_rm_write(&m,EXO_RM_ISO,other,0,1,big,sizeof big)==EXO_BLK_READONLY);
    assert(exo_rm_finish_eject(&m,EXO_RM_USB0,gen)==EXO_RM_BUSY);
    assert(exo_rm_ack_quiesced(&m,EXO_RM_USB0,gen)==EXO_RM_BUSY);
    assert(!exo_rm_request_eject(&m,EXO_RM_USB0,gen));
    assert(!exo_rm_write(&m,EXO_RM_USB0,gen,0,1,buf,sizeof buf));
    assert(exo_rm_ack_quiesced(&m,EXO_RM_USB0,other)==EXO_RM_STALE);
    assert(!exo_rm_ack_quiesced(&m,EXO_RM_USB0,gen));
    assert(exo_rm_read(&m,EXO_RM_USB0,gen,0,1,buf,sizeof buf)==EXO_RM_BUSY);
    assert(exo_rm_write(&m,EXO_RM_USB0,gen,0,1,buf,sizeof buf)==EXO_RM_BUSY);
    disk.fail=1;
    assert(exo_rm_finish_eject(&m,EXO_RM_USB0,gen)==EXO_BLK_IO);
    assert(m.slot[EXO_RM_USB0].state==EXO_RM_QUIESCED && disk.flushes==1);
    assert(exo_rm_insert(&m,EXO_RM_USB1,&alias,1,&other)==EXO_RM_BUSY);
    disk.fail=0;
    assert(!exo_rm_finish_eject(&m,EXO_RM_USB0,gen) && disk.flushes==2);
    assert(!exo_rm_insert(&m,EXO_RM_USB0,&d,1,&other) && other==3);
    assert(exo_rm_request_eject(&m,EXO_RM_USB0,gen)==EXO_RM_STALE);
    assert(exo_rm_read(&m,EXO_RM_USB0,gen,0,1,buf,sizeof buf)==EXO_RM_STALE);
    assert(!exo_rm_read(&m,EXO_RM_USB0,other,0,1,buf,sizeof buf) && buf[0]==42);
    assert(!exo_rm_request_eject(&m,EXO_RM_ISO,2));
    assert(!exo_rm_ack_quiesced(&m,EXO_RM_ISO,2));
    assert(!exo_rm_finish_eject(&m,EXO_RM_ISO,2) && !iso.flushes);
    m.epoch=UINT64_MAX;
    assert(exo_rm_insert(&m,EXO_RM_USB1,&i,9,&other)==EXO_BLK_INVALID);
    assert(exo_rm_insert(&m,EXO_RM_USB1,&alias,9,&other)==EXO_RM_BUSY);
    puts("Removable media lifecycle: PASS");
    return 0;
}
