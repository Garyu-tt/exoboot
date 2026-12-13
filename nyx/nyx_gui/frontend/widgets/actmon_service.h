/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ACTMON_SERVICE_H
#define EXO_ACTMON_SERVICE_H
#include <soc/actmon.h>
#include "telemetry_registry.h"

/* Serialized, opt-in diagnostic service. No sleeps or register writes here.
 * Keep the raw counts distinct from calibrated load and bandwidth. */
#define EXO_ACTMON_PERIOD_MS 5000u
#define EXO_ACTMON_RETRY_MS 30000u
struct exo_actmon_service {
    uint32_t last_ms, interval_ms;
    unsigned pending, attempted, quarantined;
};
static inline void exo_actmon_publish(struct exo_tm_registry *r,uint32_t now,
    const actmon_diag_sample_t *v)
{
    exo_tm_publish(r,EXO_TM_ACTMON_CPU_COUNT,now,
        v->valid_mask&ACTMON_DIAG_CPU?(int32_t)v->cpu:EXO_TM_NA);
    exo_tm_publish(r,EXO_TM_ACTMON_BPMP_COUNT,now,
        v->valid_mask&ACTMON_DIAG_BPMP?(int32_t)v->bpmp:EXO_TM_NA);
    exo_tm_publish(r,EXO_TM_ACTMON_MC_COUNT,now,
        v->valid_mask&ACTMON_DIAG_MC?(int32_t)v->mc:EXO_TM_NA);
}
static inline void exo_actmon_finish(struct exo_actmon_service *s,uint32_t now,int result)
{
    s->pending=0;s->attempted=1;s->last_ms=now;
    s->interval_ms=result==ACTMON_DIAG_OK?EXO_ACTMON_PERIOD_MS:EXO_ACTMON_RETRY_MS;
    if(result==ACTMON_DIAG_RESTORE_FAILED)s->quarantined=1;
}
static inline void exo_actmon_step(struct exo_actmon_service *s,
    struct exo_tm_registry *r,uint32_t now,unsigned allowed)
{
    if(s->quarantined)return;
    actmon_diag_sample_t v={0};
    if(s->pending){
        if(!allowed){
            int rc=actmon_diag_cancel();
            exo_actmon_finish(s,now,rc==ACTMON_DIAG_OK?ACTMON_DIAG_INVALID:rc);
            exo_actmon_publish(r,now,&v);
            return;
        }
        int rc=actmon_diag_poll(&v);
        if(rc==ACTMON_DIAG_PENDING)return;
        if(rc!=ACTMON_DIAG_OK)v=(actmon_diag_sample_t){0};
        exo_actmon_finish(s,now,rc);
        exo_actmon_publish(r,now,&v);
        return;
    }
    if(!allowed||(s->attempted&&now-s->last_ms<s->interval_ms))return;
    int rc=actmon_diag_begin();
    if(rc==ACTMON_DIAG_PENDING){s->pending=1;return;}
    if(rc==ACTMON_DIAG_BUSY){
        /* Another owner: read only existing compatible counters. */
        if(actmon_read_existing_count(ACTMON_DEV_CPU,&v.cpu))v.valid_mask|=ACTMON_DIAG_CPU;
        if(actmon_read_existing_count(ACTMON_DEV_BPMP,&v.bpmp))v.valid_mask|=ACTMON_DIAG_BPMP;
        if(actmon_read_existing_count(ACTMON_DEV_MC_ALL,&v.mc))v.valid_mask|=ACTMON_DIAG_MC;
    }
    exo_actmon_finish(s,now,rc==ACTMON_DIAG_BUSY&&v.valid_mask?ACTMON_DIAG_OK:rc);
    exo_actmon_publish(r,now,&v);
}
#endif
