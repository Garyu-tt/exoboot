/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_WATCHDOG_H
#define EXO_NYX_AB_WATCHDOG_H
#include "nyx_ab_select.h"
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
#define AB_WD_DESKTOP_MS 60000u
typedef uint32_t (*ab_wd_clock_ms)(void *);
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
    ab_wd_clock_ms clock_ms;
    uint32_t started_ms;
};
/* No refresh/rearm. A timer operation with unknown outcome is terminal.
 * Storage/DMA safety must hold for the entire armed interval. */
static inline int ab_wd_begin_bound(struct ab_wd_guard *g,const struct ab_wd_ops *o,
    void *ctx,const struct ab_state *h,uint32_t marker,unsigned proofs,struct wd_lease *lease,
    ab_wd_clock_ms clock_ms){
    if(!g||!o||!o->arm||!o->stop||g->phase!=AB_WD_IDLE||
       proofs!=AB_WD_PROOFS||!ab_trial_running(h,marker)||(clock_ms&&h->tries))return 0;
    uint32_t token=wd_acquire(lease,WD_OWNER_BOOT);
    if(!token)return 0;
    g->receipt=*h;g->owner=o;g->bound=*o;g->ctx=ctx;g->lease=lease;g->token=token;
    g->phase=AB_WD_UNCERTAIN;
    g->clock_ms=clock_ms;
    g->started_ms=clock_ms?clock_ms(ctx):0;
    if(g->bound.arm(ctx,clock_ms?AB_WD_DESKTOP_MS:AB_WD_TIMEOUT_MS)!=1){
        wd_quarantine(lease,WD_OWNER_BOOT,token);return 0;
    }
    g->phase=AB_WD_ARMED;return 1;
}
static inline int ab_wd_begin(struct ab_wd_guard *g,const struct ab_wd_ops *o,
    void *ctx,const struct ab_state *h,uint32_t marker,unsigned proofs,struct wd_lease *lease){
    return ab_wd_begin_bound(g,o,ctx,h,marker,proofs,lease,NULL);
}

/* Optional desktop contract. Pair this with ab_commit_once for the SD
 * journal. The clock can veto a late confirmation but
 * cannot cause reset. The independent provider must atomically reject a
 * stop at/after expiry and return exactly 1 only on acknowledged disarm.
 * No timer is started until the sole attempt is durable. On uncertainty
 * discard the image and do not run another selection in the same boot. */
static inline void *ab_wd_select_once(const struct ab_boot_ops *ops,
    struct ab_state *handoff,unsigned *slot,struct ab_wd_guard *g,
    const struct ab_wd_ops *timer,void *ctx,ab_wd_clock_ms clock_ms,
    unsigned proofs,struct wd_lease *lease){
    /* An armed or uncertain timer forbids even another journal read. */
    if((g&&g->phase!=AB_WD_IDLE)||
       (lease&&(lease->quarantined||lease->owner!=WD_OWNER_NONE)))return NULL;
    if(!g||!timer||!timer->arm||!timer->stop||!clock_ms||
       proofs!=AB_WD_PROOFS||!lease||lease->epoch==UINT32_MAX)
        return ab_boot_select_policy(ops,handoff,slot,AB_BOOT_CONFIRMED_ONLY);
    void *image=ab_boot_select_policy(ops,handoff,slot,AB_BOOT_ONCE);
    if(!image||!ab_valid(handoff))return image;
    if(ab_wd_begin_bound(g,timer,ctx,handoff,0xa0u+*slot,proofs,lease,clock_ms))
        return image;
    ops->release(image);
    memset(handoff,0,sizeof *handoff);
    *slot=AB_NONE;
    return NULL;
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
    if((g->clock_ms&&(uint32_t)(g->clock_ms(ctx)-g->started_ms)>=AB_WD_DESKTOP_MS)||
       g->bound.stop(ctx)!=1){
        wd_quarantine(g->lease,WD_OWNER_BOOT,g->token);return 0;
    }
    if(!wd_release(g->lease,WD_OWNER_BOOT,g->token))return 0;
    g->phase=AB_WD_STOPPED;return 1;
}
#endif
