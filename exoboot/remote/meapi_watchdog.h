/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_WATCHDOG_H
#define MEAPI_WATCHDOG_H
#include <stdint.h>

/* Scope must contain controller polling only, never filesystem/admin work.
 * This is a diagnostic guard, not a general boot or guest watchdog. */
#define MW_LIMIT_MS 5000u
enum mw_scope { MW_NONE=0, MW_ENUM, MW_BULK };
struct mw_guard {
    uint32_t started,completed,overruns,max_ms;
    enum mw_scope scope;
    uint8_t armed,trial;
    void (*bound_disarm)(void);
};
struct mw_ops { void (*arm)(void); void (*disarm)(void); };

static inline int mw_request_trial(struct mw_guard *g,int qualified){
    if(!qualified||g->scope!=MW_NONE||g->trial)return 0;
    g->trial=1;return 1;
}
static inline int mw_begin(struct mw_guard *g,enum mw_scope scope,uint32_t now,
                            const struct mw_ops *ops){
    if(g->scope!=MW_NONE||(scope!=MW_ENUM&&scope!=MW_BULK))return 0;
    g->started=now;g->scope=scope;
    /* One explicit request, at most one hardware arm. Never auto-renew. */
    if(g->trial){
        g->trial=0;
        if(ops&&ops->arm&&ops->disarm){g->bound_disarm=ops->disarm;g->armed=1;ops->arm();}
    }
    return 1;
}
static inline int mw_end(struct mw_guard *g,enum mw_scope scope,uint32_t now,
                          const struct mw_ops *ops){
    if(scope==MW_NONE||g->scope!=scope)return 0;
    if(g->armed){
        if(!ops||!g->bound_disarm||ops->disarm!=g->bound_disarm)return 0;
        g->bound_disarm();g->armed=0;g->bound_disarm=0;
    }
    uint32_t elapsed=now-g->started;
    if(elapsed>g->max_ms)g->max_ms=elapsed;
    if(g->completed!=UINT32_MAX)++g->completed;
    if(elapsed>=MW_LIMIT_MS&&g->overruns!=UINT32_MAX)++g->overruns;
    g->scope=MW_NONE;return 1;
}
#endif
