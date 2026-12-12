/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_MMU_TRANSACTION_H
#define EXOBOOT_P0_MMU_TRANSACTION_H
#include "p0_mmu_delta.h"
/* Pure acknowledgement model. No provider, physical reads/writes,
 * cache/TLB operations or hardware permission changes are performed.
 * The platform must independently establish exclusive ownership,
 * quiescence and actual synchronization. Events are not commands. */
enum p0_mt_state { P0_MT_IDLE, P0_MT_PENDING, P0_MT_DONE, P0_MT_UNCERTAIN };
enum p0_mt_event { P0_MT_QUIESCENT, P0_MT_UNMAPPED, P0_MT_SYNCED,
    P0_MT_MAPPED, P0_MT_VERIFIED, P0_MT_EVENT_COUNT };
struct p0_mt_receipt {
    uint64_t epoch, descriptor_pa, value;
    unsigned event;
};
struct p0_mmu_transaction {
    struct p0_pt_delta delta;
    uint64_t epoch;
    unsigned from,to,next;
    enum p0_mt_state state;
};
/* The owner supplies a fresh nonzero epoch for each attempt. Never
 * reinitialize a pending/uncertain object to claim hardware recovery. */
static inline int p0_mt_begin(struct p0_mmu_transaction *t,uint64_t epoch,
    const struct p0_image_layout *p,struct exo_p0_span pool,unsigned from,unsigned to,
    const struct p0_pt_image *old,const struct p0_pt_image *next){
    struct p0_pt_delta d;
    if(!t||t->state!=P0_MT_IDLE||!epoch||
        !p0_pt_plan_delta(p,pool,from,to,old,next,&d))return 0;
    *t=(struct p0_mmu_transaction){.delta=d,.epoch=epoch,.from=from,.to=to,
        .next=P0_MT_QUIESCENT,.state=P0_MT_PENDING};
    return 1;
}
static inline enum p0_mt_state p0_mt_accept(struct p0_mmu_transaction *t,
    const struct p0_mt_receipt *r){
    if(!t)return P0_MT_UNCERTAIN;
    if(t->state!=P0_MT_PENDING)return t->state;
    if(!r||r->epoch!=t->epoch||r->descriptor_pa!=t->delta.descriptor_pa||
        r->event!=t->next||t->next>=P0_MT_EVENT_COUNT)
        return t->state=P0_MT_UNCERTAIN;
    uint64_t expected=t->next==P0_MT_QUIESCENT?t->delta.before:
        t->next<=P0_MT_SYNCED?0:t->delta.after;
    if(r->value!=expected)return t->state=P0_MT_UNCERTAIN;
    if(++t->next==P0_MT_EVENT_COUNT)t->state=P0_MT_DONE;
    return t->state;
}
/* DONE means acknowledgement sequence accepted, not proof of hardware
 * state. Uncertainty is terminal; recovery is an external obligation. */
#endif
