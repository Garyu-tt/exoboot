/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_RUNTIME_H
#define EXO_WLAN_RUNTIME_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "credential_entropy.h"
/* Single-owner cooperative timer service. The caller supplies monotonic time
 * and must poll before the hardware counter can wrap more than once. */
#define WR_SLOTS 64u
#define WR_MAX_GAP_US 30000000u
#define WR_MAX_DISPATCH 64u
typedef void (*wr_handler)(void *,void *);
struct wr_timer { wr_handler fn;void *a,*b;uint64_t due,order; };
struct wr_loop {
    struct wr_timer timers[WR_SLOTS];
    uint64_t now,serial;
    uint32_t raw;
    unsigned active,busy,fault,sampled,absolute;
};
static inline int wr_begin(struct wr_loop *l)
{
    if(!l||l->active||l->fault)return 0;
    *l=(struct wr_loop){.active=1};return 1;
}
static inline int wr_time(struct wr_loop *l,uint64_t now)
{
    if(!l||!l->active||l->busy||l->fault)return 0;
    if(l->sampled||now<l->now){l->fault=1;return 0;}
    l->absolute=1;l->now=now;return 1;
}
/* For BDK's 32-bit microsecond counter. Caller certifies uninterrupted
 * sampling; a full unobserved wrap cannot be inferred from raw values. */
static inline int wr_sample32(struct wr_loop *l,uint32_t raw,int continuous)
{
    if(!l||!l->active||l->fault||l->busy)return 0;
    if(l->absolute||continuous!=1){l->fault=1;return 0;}
    if(!l->sampled){l->raw=raw;l->sampled=1;return 1;}
    uint32_t delta=raw-l->raw;
    if(delta>WR_MAX_GAP_US||UINT64_MAX-l->now<delta){l->fault=1;return 0;}
    l->raw=raw;l->now+=delta;return 1;
}
static inline unsigned wr_first(const struct wr_loop *l)
{
    unsigned best=WR_SLOTS;
    for(unsigned i=0;i<WR_SLOTS;i++){
        const struct wr_timer *t=&l->timers[i];
        if(t->fn&&(best==WR_SLOTS||t->due<l->timers[best].due||
            (t->due==l->timers[best].due&&t->order<l->timers[best].order)))best=i;
    }
    return best;
}
static inline int wr_add(struct wr_loop *l,uint64_t delay,wr_handler fn,void *a,void *b)
{
    if(!l||!l->active||l->fault)return 0;
    if(!fn||UINT64_MAX-l->now<delay||l->serial==UINT64_MAX){l->fault=1;return 0;}
    for(unsigned i=0;i<WR_SLOTS;i++)if(!l->timers[i].fn){
        l->timers[i]=(struct wr_timer){fn,a,b,l->now+delay,++l->serial};return 1;
    }
    l->fault=1;return 0;
}
static inline int wr_match(const struct wr_timer *t,wr_handler fn,void *a,void *b,void *wild)
{return fn&&t->fn==fn&&(a==wild||t->a==a)&&(b==wild||t->b==b);}
static inline unsigned wr_cancel(struct wr_loop *l,wr_handler fn,void *a,void *b,void *wild)
{
    if(!l||!l->active)return 0;
    unsigned n=0;
    for(unsigned i=0;i<WR_SLOTS;i++)if(wr_match(&l->timers[i],fn,a,b,wild)){
        l->timers[i]=(struct wr_timer){0};n++;
    }
    return n;
}
/* Upstream deplete semantics: exact contexts, earliest match, replace all
 * identical timeouts if the new deadline is earlier. */
static inline int wr_deplete(struct wr_loop *l,uint64_t delay,wr_handler fn,void *a,void *b)
{
    if(!l||!l->active||l->fault||!fn)return -1;
    if(UINT64_MAX-l->now<delay){l->fault=1;return -1;}
    uint64_t due=l->now+delay;unsigned best=WR_SLOTS;
    for(unsigned i=0;i<WR_SLOTS;i++){
        struct wr_timer *t=&l->timers[i];
        if(t->fn==fn&&t->a==a&&t->b==b&&
           (best==WR_SLOTS||t->due<l->timers[best].due))best=i;
    }
    if(best==WR_SLOTS)return -1;
    if(due>=l->timers[best].due)return 0;
    for(unsigned i=0;i<WR_SLOTS;i++)if(l->timers[i].fn==fn&&
        l->timers[i].a==a&&l->timers[i].b==b)l->timers[i]=(struct wr_timer){0};
    return wr_add(l,delay,fn,a,b)?1:-1;
}
/* Due callbacks are removed before invocation. A bounded budget prevents
 * a self-rearming zero-delay callback from monopolizing the boot loop.
 * Return -1 on fault; external owner must stop the session. */
static inline int wr_dispatch(struct wr_loop *l,unsigned budget)
{
    if(!l||!l->active||l->busy||l->fault||!budget||budget>WR_MAX_DISPATCH)return -1;
    l->busy=1;unsigned count=0;
    while(count<budget&&!l->fault){
        unsigned best=wr_first(l);
        if(best==WR_SLOTS||l->timers[best].due>l->now)break;
        struct wr_timer t=l->timers[best];l->timers[best]=(struct wr_timer){0};
        count++;t.fn(t.a,t.b);
    }
    l->busy=0;return l->fault?-1:(int)count;
}
/* Clean teardown requires all owners to cancel timers before releasing
 * their contexts. Fault is sticky; do not silently reopen an uncertain loop. */
static inline int wr_end(struct wr_loop *l)
{
    if(!l||!l->active||l->busy)return 0;
    if(wr_first(l)!=WR_SLOTS){l->fault=1;return 0;}
    l->active=0;return !l->fault;
}
/* Reuse the existing qualified 128-bit provider. Atomic output for a
 * bounded supplicant request; no entropy source is invented here. */
#define WR_RANDOM_MAX 64u
static inline int wr_entropy(struct er_provider *p,uint8_t *out,size_t n)
{
    if(!out||!n||n>WR_RANDOM_MAX)return 0;
    uint8_t stage[WR_RANDOM_MAX]={0};unsigned ok=1;
    for(size_t i=0;i<n;i+=ER_BLOCK)
        if(!er_random(p,stage+i,ER_BLOCK)){ok=0;break;}
    if(ok)memcpy(out,stage,n);
    er_wipe(stage,sizeof stage);return ok;
}
#endif
