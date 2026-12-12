/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/storage/sd_owner.h"
struct lab {struct sd_identity_state id;unsigned samples;int fail;};
static const uint8_t cid[16]={1,2,3};
static int snapshot(void *ctx,struct sd_identity *out)
{
    struct lab *l=ctx;l->samples++;
    return l->fail?0:sdi_snapshot(&l->id,out);
}
static void change(struct lab *l,unsigned mode)
{
    if(mode==0)sdi_invalidate(&l->id);
    else if(mode==1)assert(sdi_init(&l->id,cid,1024));
    else if(mode==2)l->id.current.cid[0]^=1;
    else if(mode==3)l->id.current.sectors++;
    else l->fail=1;
}
int main(void)
{
    unsigned cases=0;
    for(unsigned owner=SO_FAT;owner<=SO_MAINTENANCE;owner++)
    for(unsigned mode=0;mode<5;mode++)
    for(unsigned phase=0;phase<5;phase++){
        struct lab l={0};struct sdo_medium m={0};struct so_ticket t={0};
        assert(sdi_init(&l.id,cid,1024)&&sdo_bind(&m,snapshot,&l));
        assert(!sdo_bind(&m,snapshot,&l));
        if(phase==0){change(&l,mode);assert(!sdo_claim(&m,(enum so_owner)owner,3,SO_READY,&t));}
        else{
            assert(sdo_claim(&m,(enum so_owner)owner,3,SO_READY,&t));
            if(phase==1){change(&l,mode);assert(!sdo_begin(&m,&t,SO_READ));}
            else{
                assert(sdo_begin(&m,&t,SO_WRITE));
                if(phase==2){change(&l,mode);assert(!sdo_end(&m,&t,1)&&m.owner.inflight);}
                else{
                    assert(sdo_end(&m,&t,1));
                    if(phase==3){change(&l,mode);assert(!sdo_drain(&m,&t));}
                    else{assert(sdo_drain(&m,&t));change(&l,mode);assert(!sdo_release(&m,&t,SO_READY));}
                }
            }
        }
        assert(m.owner.state==SO_FAULT);
        assert(sdi_init(&l.id,cid,1024));l.fail=0;
        unsigned samples=l.samples;
        assert(!sdo_claim(&m,SO_USB,1,SO_READY,&t)&&l.samples==samples);
        assert(!sdo_bind(&m,snapshot,&l));cases++;
    }
    for(unsigned owner=SO_FAT;owner<=SO_MAINTENANCE;owner++)
    for(unsigned access=1;access<=3;access+=2){
        struct lab l={0};struct sdo_medium m={0};struct so_ticket t={0},next={0};
        assert(sdi_init(&l.id,cid,1024)&&sdo_bind(&m,snapshot,&l));
        assert(sdo_claim(&m,(enum so_owner)owner,access,SO_READY,&t));
        assert(!sdo_claim(&m,SO_USB,1,SO_READY,&next));
        assert(sdo_begin(&m,&t,SO_READ)&&!sdo_begin(&m,&t,SO_READ));
        assert(sdo_end(&m,&t,1));
        assert(sdo_begin(&m,&t,SO_WRITE)==(access==3));
        if(access==3)assert(sdo_end(&m,&t,1));
        assert(sdo_drain(&m,&t)&&sdo_release(&m,&t,SO_READY));
        assert(sdo_claim(&m,SO_USB,1,SO_READY,&next));
        assert(!sdo_begin(&m,&t,SO_READ)&&m.owner.state==SO_HELD);
        assert(sdo_begin(&m,&next,SO_READ)&&sdo_end(&m,&next,1));
        assert(sdo_drain(&m,&next)&&sdo_release(&m,&next,SO_READY));cases++;
    }
    struct lab l={0};struct sdo_medium m={0};struct so_ticket t={0};
    assert(!sdo_bind(&m,snapshot,&l)&&!m.snapshot);
    assert(sdi_init(&l.id,cid,1024)&&sdo_bind(&m,snapshot,&l));
    assert(sdo_claim(&m,SO_FAT,3,SO_READY,&t)&&sdo_begin(&m,&t,SO_WRITE));
    assert(!sdo_end(&m,&t,0)&&m.owner.state==SO_FAULT&&m.owner.inflight);cases++;
    printf("SD identity ownership: %u cases PASS\n",cases);
}
