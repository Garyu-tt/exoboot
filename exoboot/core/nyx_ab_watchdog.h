/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_WATCHDOG_H
#define EXO_NYX_AB_WATCHDOG_H
#include "nyx_ab.h"
#include "wdt_lease.h"
/* Optional one-shot boot trial watchdog contract, without a hardware
 * provider. A caller must establish these independently; a journal
 * receipt alone never authorizes a timer or a reset. */
enum ab_wd_proof {
    AB_WD_TIMER_EXCLUSIVE=1, AB_WD_RECOVERY_VERIFIED=2,
    AB_WD_STORAGE_SAFE=4, AB_WD_DMA_SAFE=8
};
#define AB_WD_PROOFS 15u
#define AB_WD_TIMEOUT_MS 20000u
enum ab_wd_phase { AB_WD_IDLE, AB_WD_ARMED, AB_WD_STOPPED, AB_WD_UNCERTAIN };
struct ab_wd_ops {
    int (*arm)(void *,unsigned);
    int (*stop)(void *);
};
struct ab_wd_guard {
    enum ab_wd_phase phase;
    struct ab_state receipt;
    const struct ab_wd_ops *owner;
    struct ab_wd_ops bound;
    void *ctx;
    struct wd_lease *lease;uint32_t token;
};
/* No refresh/rearm. A timer operation with unknown outcome is terminal.
 * Storage/DMA safety must hold for the entire armed interval. */
static inline int ab_wd_begin(struct ab_wd_guard *g,const struct ab_wd_ops *o,
    void *ctx,const struct ab_state *h,uint32_t marker,unsigned proofs,struct wd_lease *lease){
    if(!g||!o||!o->arm||!o->stop||g->phase!=AB_WD_IDLE||
       proofs!=AB_WD_PROOFS||!ab_trial_running(h,marker))return 0;
    uint32_t token=wd_acquire(lease,WD_OWNER_BOOT);
    if(!token)return 0;
    g->receipt=*h;g->owner=o;g->bound=*o;g->ctx=ctx;g->lease=lease;g->token=token;
    g->phase=AB_WD_UNCERTAIN;
    if(!o->arm(ctx,AB_WD_TIMEOUT_MS)){wd_quarantine(lease,WD_OWNER_BOOT,token);return 0;}
    g->phase=AB_WD_ARMED;return 1;
}
/* Stop must be acknowledged BEFORE attempting a confirmation write.
 * A separate journal compare-and-commit is still necessary. */
static inline int ab_wd_finish(struct ab_wd_guard *g,const struct ab_wd_ops *o,
    void *ctx,const struct ab_state *h,uint32_t marker,unsigned healthy){
    if(!g||!o||g->phase!=AB_WD_ARMED||g->owner!=o||g->ctx!=ctx||
       g->bound.arm!=o->arm||g->bound.stop!=o->stop||healthy!=1||
       !wd_held(g->lease,WD_OWNER_BOOT,g->token)||
       !ab_trial_running(h,marker)||memcmp(h,&g->receipt,sizeof *h))return 0;
    g->phase=AB_WD_UNCERTAIN;
    if(!o->stop(ctx)){wd_quarantine(g->lease,WD_OWNER_BOOT,g->token);return 0;}
    if(!wd_release(g->lease,WD_OWNER_BOOT,g->token))return 0;
    g->phase=AB_WD_STOPPED;return 1;
}
#endif
