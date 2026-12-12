/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_bpmp_cache_sample.h"
struct box {uint32_t now, events;};
static uint32_t tick(void *ctx){return ((struct box *)ctx)->now;}
static enum exo_p0_sample sample(void *ctx)
{
    struct box *b=ctx;
    ++b->now;
    return exo_p0_bpmp_cache_sample(1, b->events, 1, 2, 4);
}
int main(void)
{
    for(unsigned cfg=0;cfg<8;cfg++)
        for(unsigned evt=0;evt<16;evt++){
            enum exo_p0_sample expect=(cfg%2 && !((evt/4)%2))?
                    ((evt/2)%2?EXO_P0_SAMPLE_READY:EXO_P0_SAMPLE_BUSY):EXO_P0_SAMPLE_UNREADABLE;
            if(exo_p0_bpmp_cache_sample(cfg,evt,1,2,4)!=expect)return 1;
        }
    if(exo_p0_bpmp_cache_sample(UINT32_MAX,2,1,2,4)!=EXO_P0_SAMPLE_UNREADABLE ||
       exo_p0_bpmp_cache_sample(1,UINT32_MAX,1,2,4)!=EXO_P0_SAMPLE_UNREADABLE)return 2;
    struct box e={0,6}, pending={0,0}, done={0,2};
    if(exo_p0_wait_bounded(tick,sample,&e,4,8)!=EXO_P0_WAIT_READ_FAULT ||
       exo_p0_wait_bounded(tick,sample,&pending,4,8)!=EXO_P0_WAIT_DEADLINE ||
       exo_p0_wait_bounded(tick,sample,&done,4,8)!=EXO_P0_WAIT_READY)return 3;
    puts("P0 BPMP cache observer: ERROR dominates DONE; disabled and expired rejected.");
    return 0;
}
