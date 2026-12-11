/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/storage/storage_owner.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned owner=0;owner<8;owner++)
    for(unsigned access=0;access<8;access++)
    for(unsigned evidence=0;evidence<32;evidence++){
        struct so_medium m={0};
        struct so_ticket t={.generation=99,.owner=SO_RAW};
        int ok=owner>=SO_FAT&&owner<=SO_MAINTENANCE&&
            (access==SO_READ||access==(SO_READ|SO_WRITE))&&evidence==SO_READY;
        assert(so_claim(&m,(enum so_owner)owner,access,evidence,&t)==ok);
        if(ok)assert(m.state==SO_HELD&&t.generation==1);
        else assert(m.state==SO_IDLE&&t.generation==99);
        cases++;
    }
    for(unsigned a=SO_FAT;a<=SO_MAINTENANCE;a++)
    for(unsigned b=SO_FAT;b<=SO_MAINTENANCE;b++)
    for(unsigned access=1;access<=3;access+=2){
        struct so_medium m={0};struct so_ticket t={0},next={0};
        assert(so_claim(&m,(enum so_owner)a,access,SO_READY,&t));
        assert(!so_claim(&m,(enum so_owner)b,SO_READ,SO_READY,&next));
        assert(so_begin(&m,&t,SO_READ)&&!so_begin(&m,&t,SO_READ));
        assert(so_drain(&m,&t)&&!so_begin(&m,&t,SO_READ));
        assert(!so_release(&m,&t,SO_READY));
        assert(so_end(&m,&t,1));
        for(unsigned evidence=0;evidence<32;evidence++){
            if(evidence!=SO_READY)assert(!so_release(&m,&t,evidence));
        }
        assert(so_release(&m,&t,SO_READY));
        assert(so_claim(&m,(enum so_owner)b,access,SO_READY,&next));
        assert(next.generation==2&&!so_begin(&m,&t,SO_READ)&&!so_drain(&m,&t));
        assert(so_begin(&m,&next,SO_WRITE)==(access==3));
        if(access==3)assert(so_end(&m,&next,1));
        assert(so_drain(&m,&next)&&so_release(&m,&next,SO_READY));
        cases++;
    }
    for(unsigned phase=0;phase<3;phase++){
        struct so_medium m={0};struct so_ticket t={0};
        assert(so_claim(&m,SO_FAT,3,SO_READY,&t));
        if(phase==0)so_removed(&m);
        else{
            assert(so_begin(&m,&t,SO_WRITE));
            if(phase==2)assert(so_drain(&m,&t));
            assert(!so_end(&m,&t,0));
        }
        assert(m.state==SO_FAULT&&!so_release(&m,&t,SO_READY));
        assert(!so_claim(&m,SO_USB,1,SO_READY,&t));cases++;
    }
    struct so_medium m={.generation=UINT64_MAX-1};
    struct so_ticket t={0};
    assert(so_claim(&m,SO_FAT,1,SO_READY,&t)&&t.generation==UINT64_MAX);
    assert(so_drain(&m,&t)&&so_release(&m,&t,SO_READY));
    assert(!so_claim(&m,SO_USB,1,SO_READY,&t)&&m.state==SO_FAULT);cases++;
    printf("Storage ownership: %u cases PASS\n",cases);
}
