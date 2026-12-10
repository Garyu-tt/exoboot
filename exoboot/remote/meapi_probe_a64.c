/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_probe.h"
#include "meapi_probe_a64.h"
#if !defined(__aarch64__)
#error AArch64 required
#endif
static uint32_t ordered_load(void *ctx,unsigned i){
    volatile uint32_t *m=ctx;
    uint32_t v=m[i];
    __asm__ volatile("dsb sy" ::: "memory");
    return v;
}
static void ordered_store(void *ctx,unsigned i,uint32_t v){
    volatile uint32_t *m=ctx;
    __asm__ volatile("dsb sy" ::: "memory");
    m[i]=v;
    __asm__ volatile("dsb sy" ::: "memory");
}
int meapi_a64_probe(volatile uint32_t *mailbox,uint32_t generation,
                    uint32_t (*clock_ms)(void *),void *clock_ctx,
                    struct meapi_probe_report *out){
    if(!out||!mailbox||((uintptr_t)mailbox&127u)||!generation||!clock_ms)return -1;
    struct meapi_ipc_bus b={(void*)mailbox,ordered_load,ordered_store};
    struct meapi_probe p={0};
    uint32_t start=clock_ms(clock_ctx);
    if(mp_start(&p,&b,generation,start)){
        /* Independent overall budget, including a non-advancing timer.
         * A broken callback which never returns is a platform fault. */
        for(unsigned i=0;i<4000000u;i++){
            uint32_t now=clock_ms(clock_ctx);
            if((uint32_t)(now-start)>=15000u){mp_fail(&p,7);break;}
            mp_tick(&p,&b,now);
            if(p.phase==MP_DONE||p.phase==MP_FAILED)break;
        }
        if(p.phase!=MP_DONE&&p.phase!=MP_FAILED)mp_fail(&p,8);
    }
    out->phase=p.phase;out->completed=p.completed;
    out->pause_delta=p.pause_delta;out->error=p.error;
    return p.phase==MP_DONE?0:-1;
}
