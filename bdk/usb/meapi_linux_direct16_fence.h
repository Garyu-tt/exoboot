/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_FENCE_H
#define EXO_MEAPI_LD16_FENCE_H
#include "meapi_linux_direct16_hold.h"
#ifdef EXO_LD16_PLATFORM
#include <soc/clock.h>
#include <soc/t210.h>
#include <display/di.h>
#include "meapi_linux_direct16_platform.h"
#endif

enum { LD16_FENCE_VERSION=9, LD16_FENCE_SAMPLES=8, LD16_FENCE_BYTES=48 };

struct ld16_fence_sample {
    uint32_t clocks, resets, rails;
};
struct ld16_fence {
    uint32_t ticket, count, elapsed;
    struct ld16_fence_sample any, all;
#ifdef EXO_LD16_BANKS
    uint32_t banks_held, duplicate_refused, stable;
#endif
#ifdef EXO_LD16_HANDOFF
    uint32_t guarded, readable, idle;
#ifdef EXO_LD16_PLATFORM
    struct ld16_observations cpu, dc;
#endif
#endif
};
struct ld16_fence_context {
    struct ld16_fence *saved;
    const struct ld16_hold_ops *ops;
    int (*se_idle)(void);
    int (*sample)(struct ld16_fence_sample *);
#ifdef EXO_LD16_HANDOFF
    int (*vic)(void);
#endif
};

/* Only the no-launch diagnostic runs here. Observe clocks, resets and rails
 * as hints about possible bus clients. Neither clocks nor reset bits attest
 * CPU retirement, DMA isolation, or availability of DRAM. */
static inline int ld16_fence_probe(void *opaque,unsigned ticket)
{
    const struct ld16_fence_context *ctx=opaque;
    const struct ld16_hold_ops *ops=ctx->ops;
    struct ld16_fence f={ .ticket=ticket, .all={127,127,7} };
    if (!ctx->saved || ctx->saved->count || !ops || !ops->idle || !ops->now ||
        !ops->delay || !ctx->sample || !ctx->se_idle || !ld16_copy.checked ||
        ld16_copy.ticket!=ticket || ld16_copy.released || !ld16_copy.allocation) return 0;
    uint32_t first=0,previous=0;
#ifdef EXO_LD16_BANKS
    /* Exclude competing Nyx users of the numeric window checked by
     * ld16_window_overlap. This does not give physical access rights. */
    static const struct exo_ld16_bank candidate={
        0,UINT64_C(0x100000000),EXO_LD16_MIN_RAM,0,0
    };
    struct ld16_window_point p={0};
    if (!ops->observe || ops->observe(ticket,&p)!=1 || !ld16_window_point_ok(&p,1) ||
        p.overlaps || p.pages || p.local_enabled || p.se_pending) return 1;
    if (!ld16_banks_pin(ticket,&candidate,1)) return 0;
#endif
    for (unsigned i=0;i<LD16_FENCE_SAMPLES;++i) {
        if (i) ops->delay(1000);
        const uint32_t now=ops->now();
        if (!i) first=now;
        struct ld16_fence_sample s={0};
        if (!ld16_drivers_pinned(ticket) || !ld16_se_submissions_blocked() ||
            ops->idle()!=1 || ctx->se_idle()!=1) return 0;
        if ((i && now-previous<1000u) || now-first>500000u ||
            ctx->sample(&s)!=1 || (s.clocks|s.resets)>127 || s.rails>7) break;
#ifdef EXO_LD16_BANKS
        if (!ld16_banks_held(ticket,&candidate,1)) return 0;
        f.banks_held|=1u<<i;
        if (ld16_banks_pin(ticket,&candidate,1)) return 0;
        f.duplicate_refused|=1u<<i;
        struct ld16_window_point current={0};
        if (ops->observe(ticket,&current)==1 && !memcmp(&p,&current,sizeof p))
            f.stable|=1u<<i;
#endif
#ifdef EXO_LD16_HANDOFF
        /* The same driver pin gates VIC submissions throughout the scope.
         * Never access an unclocked controller. Missing evidence vetoes a
         * positive observation without impeding a clean diagnostic return. */
        if (!ld16_drivers_blocked() || !ld16_drivers_pinned(ticket)) return 0;
        f.guarded|=1u<<i;
#ifdef EXO_LD16_PLATFORM
        ld16_sample_platform(i,&f.cpu,&f.dc);
#endif
        if (ctx->vic && (s.clocks&8) && !(s.resets&8)) {
            const int idle=ctx->vic();
            if (idle==0 || idle==1) f.readable|=1u<<i;
            if (idle==1) f.idle|=1u<<i;
        }
#endif
        if (ctx->se_idle()!=1 || ops->idle()!=1) return 0;
        f.any.clocks|=s.clocks; f.all.clocks&=s.clocks;
        f.any.resets|=s.resets; f.all.resets&=s.resets;
        f.any.rails|=s.rails;   f.all.rails&=s.rails;
        f.elapsed=now-first;
        previous=now;
        ++f.count;
    }
    if (!ld16_drivers_pinned(ticket) || !ld16_se_submissions_blocked() ||
        ctx->se_idle()!=1 || ops->idle()!=1) return 0;
#ifdef EXO_LD16_BANKS
    if (!ld16_banks_held(ticket,&candidate,1)) return 0;
#endif
    if (f.count==LD16_FENCE_SAMPLES) *ctx->saved=f;
    return 1;
}

static inline size_t ld16_fence_reply(const struct ld16_fence *f,
    const struct ld16_hold *h,const struct ld16_window *w,const struct ld16_sd_probe *probe,
    const struct exo_ld16_input_result results[2],uint32_t current,uint8_t *out,size_t cap)
{
    uint8_t tmp[LD16_RETAIN_BYTES];
    if (!out || cap<LD16_FENCE_BYTES || !h || !f || f->ticket!=h->ticket ||
        ld16_se_submissions_blocked() || f->count!=LD16_FENCE_SAMPLES ||
        f->elapsed<7000u || f->elapsed>500000u ||
        (f->any.clocks|f->any.resets)>127 || f->any.rails>7 ||
        (f->all.clocks & ~f->any.clocks) || (f->all.resets & ~f->any.resets) ||
        (f->all.rails & ~f->any.rails) ||
        !ld16_retained_reply(&ld16_copy,h,w,probe,results,current,tmp,sizeof tmp)) return 0;
    const uint32_t fields[]={LD16_FENCE_VERSION,probe->sequence,probe->session,
        f->count,f->elapsed,f->any.clocks,f->all.clocks,f->any.resets,f->all.resets,
        f->any.rails,f->all.rails,f->count};
    _Static_assert(sizeof fields==LD16_FENCE_BYTES,"fence size");
    for (unsigned i=0;i<sizeof fields/4;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
#endif
