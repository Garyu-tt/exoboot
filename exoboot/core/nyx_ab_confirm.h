/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_CONFIRM_H
#define EXO_NYX_AB_CONFIRM_H
#include "nyx_ab.h"
#define AB_CONFIRM_MAX_READS 3u
#define AB_CONFIRM_RETRY_MS 250u
enum ab_confirm_result {
    AB_CONFIRM_IDLE, AB_CONFIRM_WAIT, AB_CONFIRM_OK,
    AB_CONFIRM_REJECTED, AB_CONFIRM_READ_FAILED, AB_CONFIRM_UNCERTAIN
};
struct ab_confirm_job {
    enum ab_confirm_result result;
    struct ab_state receipt;
    uint32_t marker,last;
    unsigned reads;
};
struct ab_confirm_ops {
    int (*mount)(void *); /* true on successful acquisition */
    void (*unmount)(void *);
    int (*load)(struct ab_state [2]);
    int (*commit)(unsigned,const struct ab_state *,const struct ab_state *);
};
/* Only the exact production opt-in may advance a running trial to good.
 * Lab candidates pass zero so a reset sequence deterministically rolls back. */
static inline int ab_auto_confirm_allowed(const struct ab_state *h,
    uint32_t marker,unsigned enabled){
    return enabled==1u&&ab_trial_running(h,marker);
}
static inline int ab_confirm_begin(struct ab_confirm_job *j,
    const struct ab_state *h,uint32_t marker,uint32_t now){
    if(!j||j->result!=AB_CONFIRM_IDLE)return 0;
    if(!ab_trial_running(h,marker)){j->result=AB_CONFIRM_REJECTED;return 0;}
    j->receipt=*h;j->marker=marker;j->last=now-AB_CONFIRM_RETRY_MS;
    j->result=AB_CONFIRM_WAIT;return 1;
}
static inline enum ab_confirm_result ab_confirm_tick(struct ab_confirm_job *j,
    const struct ab_confirm_ops *o,void *ctx,uint32_t marker,uint32_t now){
    if(j->result!=AB_CONFIRM_WAIT)return j->result;
    if(!o||!o->mount||!o->unmount||!o->load||!o->commit||marker!=j->marker){
        return j->result=AB_CONFIRM_REJECTED;
    }
    if((uint32_t)(now-j->last)<AB_CONFIRM_RETRY_MS)return j->result;
    j->last=now;++j->reads;
    if(o->mount(ctx)){
        struct ab_state r[2],next;int i=o->load(r);
        if(i>=0&&i<2&&ab_confirm_running(&next,&r[i],&j->receipt,marker)){
            /* A commit failure may hide a persisted write. Never retry. */
            j->result=AB_CONFIRM_UNCERTAIN;
            if(o->commit(i,&r[i],&next))j->result=AB_CONFIRM_OK;
        }else if(i!=-3)j->result=AB_CONFIRM_REJECTED;
        o->unmount(ctx);
    }
    if(j->result==AB_CONFIRM_WAIT&&j->reads>=AB_CONFIRM_MAX_READS)
        j->result=AB_CONFIRM_READ_FAILED;
    return j->result;
}
#endif
