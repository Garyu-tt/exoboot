/* SPDX-License-Identifier: GPL-2.0-only */
#include "utils/includes.h"
#include "utils/common.h"
#include "utils/eloop.h"
#include "../exoboot/core/wlan_owner.h"
#include "../exoboot/core/wlan_supplicant_memory.h"
#include <assert.h>
static unsigned samples,proof=ER_ALL,calls;
static int start(void *c){(void)c;samples++;return 1;}
static enum er_result poll(void *c){(void)c;return ER_DONE;}
static int collect(void *c,uint8_t *b){(void)c;memset(b,1+samples%251,16);return 1;}
static unsigned evidence(void *c){(void)c;return proof;}
static const struct er_ops ops={start,poll,collect,evidence};
static struct er_provider source={.ops=&ops,.budget=1};
static uint64_t ticket;
static void fired(void *a,void *b)
{
    (void)a;(void)b;calls++;
    assert(!wo_end(ticket,1)&&wo_poll(ticket,0,1,1)==-1);
}
int main(int argc,char **argv)
{
    assert(argc==2);unsigned mode=atoi(argv[1]);
    if(!mode){
        uint64_t old=0;
        for(unsigned i=0;i<128;i++){
            assert(!wo_begin(&source,0,1,0,0,&ticket)&&wo_status()==WO_IDLE);
            proof=0;assert(!wo_begin(&source,0,1,1700000000u,0,&ticket));proof=ER_ALL;
            assert(wo_begin(&source,UINT32_MAX-9,1,1700000000u,0,&ticket)&&ticket>old);
            assert(!wo_ready(old)&&wo_ready(ticket)&&wo_status()==WO_ACTIVE);
            assert(!wo_begin(&source,0,1,1700000000u,0,&ticket));
            assert(wo_poll(old,0,1,1)==-1&&!wo_end(old,1)&&!wo_end(ticket,0));
            uint8_t *p=wsm_malloc(32);assert(p);
            for(unsigned j=0;j<32;j++)assert(!p[j]);
            assert(!os_get_random(p,32)&&wo_peak()>=32);
            assert(!eloop_register_timeout(0,10,fired,NULL,NULL));
            assert(wo_poll(ticket,0,1,1)==1&&calls==i+1);
            wsm_free(p);assert(wo_end(ticket,1)&&wo_status()==WO_IDLE);
            old=ticket;
        }
        puts("WLAN owner: 128 cycles PASS");return 0;
    }
    assert(wo_begin(&source,10,1,1700000000u,0,&ticket));
    uint8_t *p=wsm_malloc(32);assert(p);memset(p,0xa5,32);
    if(mode==1){
        proof=0;assert(wo_poll(ticket,11,1,1)==-1);
    }else if(mode==2){
        assert(!eloop_register_timeout(1,0,fired,NULL,NULL));
        assert(!wo_end(ticket,1)&&wo_status()==WO_FAULT);
        for(unsigned j=0;j<32;j++)assert(p[j]==0xa5);
        assert(eloop_cancel_timeout(fired,NULL,NULL)==1);
    }else if(mode==3){
        assert(wo_poll(ticket,11,0,1)==-1);
    }else assert(0);
    assert(!wo_ready(ticket)&&wo_status()==WO_FAULT);
    wsm_free(p);assert(!wo_end(ticket,1));
    assert(!wo_begin(&source,0,1,1700000000u,0,&ticket));
    printf("WLAN owner fault %u PASS\n",mode);
}
