/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_WATCHDOG_H
#define MEAPI_WATCHDOG_H
#include <stdint.h>
#include "../core/wdt_lease.h"

/* Scope must contain controller polling only, never filesystem/admin work.
 * This is a diagnostic guard, not a general boot or guest watchdog. */
#define MW_LIMIT_MS 5000u
enum mw_scope { MW_NONE=0, MW_ENUM, MW_BULK };
struct mw_ops;
#if defined(EXO_MEAPI_WDT_EXPERIMENTAL)
enum mw_trial_proof {
    MW_TRIAL_TIMER_EXCLUSIVE=1, MW_TRIAL_RECOVERY_VERIFIED=2,
    MW_TRIAL_STORAGE_SAFE=4, MW_TRIAL_DMA_SAFE=8
};
#define MW_TRIAL_PROOFS 15u
enum mw_provider {
    MW_PROVIDER_NONE=0, MW_PROVIDER_WDT4_TMR9_PMCRESET
};
/* A caller-supplied qualification receipt is an admission assertion, not
 * physical evidence. It binds one future poll to a stable provider identity
 * and the cooperative lease generation that were independently qualified.
 * Admission also binds the provider's private callback-table identity. */
struct mw_trial_receipt {
    uint32_t generation,lease_token;
    enum mw_scope scope;
    enum mw_provider provider;
    struct wd_lease *lease;
    unsigned proofs;
};
#endif
struct mw_guard {
    uint32_t started,completed,overruns,max_ms;
    enum mw_scope scope;
    uint8_t armed,trial;
    void (*bound_disarm)(void);
    struct wd_lease *lease;uint32_t token;
#if defined(EXO_MEAPI_WDT_EXPERIMENTAL)
    uint32_t last_generation;
    struct mw_trial_receipt receipt;
    const struct mw_ops *trial_provider;
#endif
};
struct mw_ops { void (*arm)(void); void (*disarm)(void); };

#if defined(EXO_MEAPI_WDT_EXPERIMENTAL)
static inline int mw_receipt_valid(const struct mw_trial_receipt *r,
    enum mw_provider provider,const struct mw_ops *ops,struct wd_lease *lease){
    return r&&r->generation&&r->lease_token&&
        (r->scope==MW_ENUM||r->scope==MW_BULK)&&
        provider==MW_PROVIDER_WDT4_TMR9_PMCRESET&&r->provider==provider&&
        ops&&ops->arm&&ops->disarm&&lease&&r->lease==lease&&
        r->proofs==MW_TRIAL_PROOFS&&!lease->quarantined&&
        lease->owner==WD_OWNER_NONE&&lease->epoch!=UINT32_MAX&&
        r->lease_token==lease->epoch+1;
}
static inline int mw_request_trial(struct mw_guard *g,
                                    const struct mw_trial_receipt *r,
                                    enum mw_provider provider,
                                    const struct mw_ops *ops,
                                    struct wd_lease *lease){
    if(!g||g->scope!=MW_NONE||g->armed||g->trial||
       !mw_receipt_valid(r,provider,ops,lease)||
       r->generation<=g->last_generation)return 0;
    g->receipt=*r;g->trial_provider=ops;
    g->last_generation=r->generation;g->trial=1;return 1;
}
#else
static inline int mw_request_trial(struct mw_guard *g,int qualified){
    if(!qualified||g->scope!=MW_NONE||g->trial)return 0;
    g->trial=1;return 1;
}
#endif
static inline int mw_begin(struct mw_guard *g,enum mw_scope scope,uint32_t now,
                            const struct mw_ops *ops,struct wd_lease *lease){
    if(g->scope!=MW_NONE||(scope!=MW_ENUM&&scope!=MW_BULK))return 0;
    g->started=now;g->scope=scope;
    /* One explicit request, at most one hardware arm. Never auto-renew. */
    if(g->trial){
        g->trial=0;
#if defined(EXO_MEAPI_WDT_EXPERIMENTAL)
        /* Consume before ownership or provider calls. A changed lease,
         * provider or scope makes the receipt stale and cannot arm. */
        const struct mw_trial_receipt *r=&g->receipt;
        if(r->scope==scope&&g->trial_provider==ops&&r->lease==lease&&
           mw_receipt_valid(r,r->provider,g->trial_provider,r->lease)){
            uint32_t token=wd_acquire(lease,WD_OWNER_USB);
            if(token){
                if(token!=r->lease_token){
                    (void)wd_release(lease,WD_OWNER_USB,token);
                }else{
                    g->lease=lease;g->token=token;
                    g->bound_disarm=ops->disarm;g->armed=1;ops->arm();
                }
            }
        }
#else
        if(ops&&ops->arm&&ops->disarm){
            uint32_t token=wd_acquire(lease,WD_OWNER_USB);
            if(token){g->lease=lease;g->token=token;g->bound_disarm=ops->disarm;g->armed=1;ops->arm();}
        }
#endif
    }
    return 1;
}
static inline int mw_end(struct mw_guard *g,enum mw_scope scope,uint32_t now,
                          const struct mw_ops *ops){
    if(scope==MW_NONE||g->scope!=scope)return 0;
    if(g->armed){
        if(!ops||!g->bound_disarm||ops->disarm!=g->bound_disarm||
           !wd_held(g->lease,WD_OWNER_USB,g->token))return 0;
        g->bound_disarm();
        /* Existing USB callback has no hardware acknowledgement. Retire
         * experimental ownership conservatively until cold initialization. */
        if(!wd_quarantine(g->lease,WD_OWNER_USB,g->token))return 0;
        g->armed=0;g->bound_disarm=0;
    }
    uint32_t elapsed=now-g->started;
    if(elapsed>g->max_ms)g->max_ms=elapsed;
    if(g->completed!=UINT32_MAX)++g->completed;
    if(elapsed>=MW_LIMIT_MS&&g->overruns!=UINT32_MAX)++g->overruns;
    g->scope=MW_NONE;return 1;
}
#endif
