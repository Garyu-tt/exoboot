/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/block.h"
#include "../exoboot/core/bmc.h"
#include "../exoboot/core/ui_catalog.h"
struct mem { unsigned char bytes[4096]; int reads,writes,flushes,fail; };
static int rd(void *ctx,uint64_t off,void *buf,size_t n)
{ struct mem *m=ctx; m->reads++; assert(off<=sizeof m->bytes && n<=sizeof m->bytes-off); if(m->fail)return -1; memcpy(buf,m->bytes+off,n);return 0; }
static int wr(void *ctx,uint64_t off,const void *buf,size_t n)
{ struct mem *m=ctx; m->writes++; assert(off<=sizeof m->bytes && n<=sizeof m->bytes-off); if(m->fail)return -1; memcpy(m->bytes+off,buf,n);return 0; }
static int flush(void *ctx){ struct mem *m=ctx; m->flushes++; return m->fail; }
static int beat(void *ctx){ ++*(int *)ctx; return -7; }
int main(void)
{
    struct mem m={0}; const struct exo_block_ops ops={rd,wr,flush}, ro={rd,0,0};
    struct exo_block b={&ops,&m,8,512,0};
    unsigned char buf[1024]; memset(buf,0x5a,sizeof buf);
    assert(exo_block_write(&b,6,2,buf,sizeof buf)==0);
    memset(buf,0,sizeof buf); assert(exo_block_read(&b,6,2,buf,sizeof buf)==0);
    for(size_t i=0;i<sizeof buf;i++)assert(buf[i]==0x5a);
    assert(exo_block_read(&b,7,2,buf,sizeof buf)==EXO_BLK_RANGE);
    assert(exo_block_read(&b,UINT64_MAX,1,buf,sizeof buf)==EXO_BLK_RANGE);
    assert(exo_block_read(&b,0,0,buf,sizeof buf)==EXO_BLK_INVALID);
    assert(exo_block_read(&b,0,2,buf,511)==EXO_BLK_INVALID);
    assert(exo_block_read(&b,0,1,0,512)==EXO_BLK_INVALID);
    assert(m.reads==1 && m.writes==1);
    assert(exo_block_flush(&b)==0 && m.flushes==1);
    b.readonly=1; assert(exo_block_write(&b,0,1,buf,sizeof buf)==EXO_BLK_READONLY);
    assert(exo_block_flush(&b)==0 && m.flushes==1);
    b.readonly=0; b.ops=&ro;
    assert(exo_block_write(&b,0,1,buf,sizeof buf)==EXO_BLK_UNSUPPORTED);
    assert(exo_block_flush(&b)==EXO_BLK_UNSUPPORTED);
    b.ops=&ops; m.fail=1;
    assert(exo_block_read(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);
    assert(exo_block_write(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);
    assert(exo_block_flush(&b)==EXO_BLK_IO);
    b.sectors=UINT64_MAX; assert(!exo_block_valid(&b));
    b.sectors=2;b.sector_size=2048;b.readonly=1;assert(exo_block_valid(&b));
    int ticks=0; struct exo_bmc p={1,UINT32_MAX,&ticks,beat};
    assert(exo_bmc_caps(0,1)==0 && exo_bmc_tick(0,1)==0);
    assert(exo_bmc_tick(&p,0)==0 && ticks==0);
    assert(exo_bmc_caps(&p,1)==EXO_BMC_HEARTBEAT);
    assert(exo_bmc_tick(&p,1)==-7 && ticks==1);
    p.abi=2;assert(exo_bmc_tick(&p,1)==0 && ticks==1);
    p.abi=1;p.heartbeat=0;assert(exo_bmc_caps(&p,1)==0);
    assert(!strcmp(exo_ui_actions[0].id,"classic"));
    for(size_t i=0;i<EXO_UI_ACTION_COUNT;i++){
        assert(exo_ui_actions[i].id[0] && exo_ui_actions[i].label[0]);
        assert(exo_ui_actions[i].tab>=EXO_SYSTEMS && exo_ui_actions[i].tab<=EXO_TOOLS);
        for(size_t j=0;j<i;j++)assert(strcmp(exo_ui_actions[i].id,exo_ui_actions[j].id));
    }
    printf("Exoboot foundation PASS: %zu catalog entries\n",EXO_UI_ACTION_COUNT);
    return 0;
}
