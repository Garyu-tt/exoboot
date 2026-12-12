/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/meapi_probe.h"
#include <assert.h>
#include <stdio.h>
struct fixture { uint32_t w[MI_WORDS]; };
static uint32_t load(void *x,unsigned i){assert(i<MI_WORDS);return ((struct fixture*)x)->w[i];}
static void store(void*x,unsigned i,uint32_t v){assert(i<MI_WORDS);((struct fixture*)x)->w[i]=v;}
int main(void){
    unsigned checks=0;
    struct fixture f={0};struct meapi_ipc_bus b={&f,load,store};
    for(uint32_t gen=1;gen<=1000;gen++){
        struct meapi_probe p={0};uint32_t now=0xffffff00u+gen;
        assert(mi_init(&b,gen));assert(mp_start(&p,&b,gen,now));
        for(unsigned i=0;i<2000&&p.phase!=MP_DONE;i++,now++){
            enum meapi_ipc_result rc=mi_service(&b,gen,17,23);
            assert(rc==MI_OK||rc==MI_WAIT);
            mp_tick(&p,&b,now);assert(p.phase!=MP_FAILED);checks+=2;
        }
        assert(p.phase==MP_DONE&&p.completed==MP_COUNT&&p.pause_delta>=100);checks++;
        assert(!mp_start(&p,&b,gen,now));checks++;
    }
    struct meapi_probe p={0};
    assert(mi_init(&b,2001));assert(mp_start(&p,&b,2001,0));
    mp_tick(&p,&b,0);mp_tick(&p,&b,MP_TIMEOUT_MS);
    assert(p.phase==MP_FAILED&&p.error==4);checks++;
    p=(struct meapi_probe){0};assert(mi_init(&b,2002));assert(mp_start(&p,&b,2002,0));
    for(uint32_t i=0;p.phase!=MP_PAUSE&&i<500;i++){
        mi_service(&b,2002,17,23);mp_tick(&p,&b,i);
    }
    assert(p.phase==MP_PAUSE);
    mp_tick(&p,&b,p.deadline);assert(p.phase==MP_FAILED&&p.error==3);checks++;
    p=(struct meapi_probe){0};assert(mi_init(&b,2003));assert(mp_start(&p,&b,2003,0));
    mp_tick(&p,&b,0);mi_service(&b,2003,99,23);mp_tick(&p,&b,1);
    mp_tick(&p,&b,2);mi_service(&b,2003,99,23);mp_tick(&p,&b,3);
    assert(p.phase==MP_FAILED&&p.error==6);checks++;
    p=(struct meapi_probe){0};assert(mi_init(&b,2004));assert(mp_start(&p,&b,2004,0));
    mi_init(&b,2005);mp_tick(&p,&b,1);assert(p.phase==MP_FAILED&&p.error==2);checks++;
    printf("MEAPI supervised probe: %u checks PASS, %u exchanges per run\n",checks,MP_COUNT);
}
