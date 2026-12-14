/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_TELEMETRY_ENGINE_H
#define EXO_TELEMETRY_ENGINE_H
#include "telemetry_registry.h"

/* One optional hardware observation per cooperative status tick.
 * Budget is a soft elapsed-time target, never a hardware timeout.
 * Required thermal/status acquisitions are not throttled by this policy. */
#define EXO_TM_BUDGET_DEFAULT_US 3000u
#define EXO_TM_BUDGET_MIN_US 1000u
#define EXO_TM_BUDGET_MAX_US 10000u
#define EXO_TM_BACKOFF_MAX_MS 40000u
#define EXO_TM_OPTIONAL_COUNT 4u
struct exo_tm_engine {
    uint32_t budget_us, last_us, peak_us, last_ms, cooldown_ms;
    uint32_t runs, overruns, deferred;
    unsigned cursor, started;
};
static inline int exo_tm_engine_set_budget(struct exo_tm_engine *e,uint32_t us)
{
    if(!e||us<EXO_TM_BUDGET_MIN_US||us>EXO_TM_BUDGET_MAX_US)return 0;
    e->budget_us=us;
    return 1;
}
static inline unsigned exo_tm_engine_pick(struct exo_tm_engine *e,
    const struct exo_tm_registry *r,uint32_t now,unsigned enabled)
{
    static const unsigned ids[EXO_TM_OPTIONAL_COUNT]={
        EXO_TM_PCB_C,EXO_TM_CPU_KHZ,EXO_TM_SCLK_KHZ,EXO_TM_EMC_KHZ};
    if(!e||!r||!enabled)return EXO_TM_COUNT;
    if(e->started&&now-e->last_ms<e->cooldown_ms){
        ++e->deferred;
        return EXO_TM_COUNT;
    }
    for(unsigned i=0;i<EXO_TM_OPTIONAL_COUNT;i++){
        unsigned slot=(e->cursor+i)%EXO_TM_OPTIONAL_COUNT;
        if(exo_tm_due(r,ids[slot],now)){
            e->cursor=(slot+1)%EXO_TM_OPTIONAL_COUNT;
            return ids[slot];
        }
    }
    return EXO_TM_COUNT;
}
static inline void exo_tm_engine_complete(struct exo_tm_engine *e,
    uint32_t now,uint32_t elapsed_us)
{
    if(!e)return;
    uint32_t budget=e->budget_us?e->budget_us:EXO_TM_BUDGET_DEFAULT_US;
    e->last_ms=now;e->started=1;e->last_us=elapsed_us;
    if(elapsed_us>e->peak_us)e->peak_us=elapsed_us;
    ++e->runs;
    if(elapsed_us>budget){
        ++e->overruns;
        e->cooldown_ms=e->cooldown_ms>=10000u?e->cooldown_ms*2u:10000u;
        if(e->cooldown_ms>EXO_TM_BACKOFF_MAX_MS)e->cooldown_ms=EXO_TM_BACKOFF_MAX_MS;
    }else e->cooldown_ms=4000u; /* Allow status cadence jitter and acquisition time. */
}
#endif
