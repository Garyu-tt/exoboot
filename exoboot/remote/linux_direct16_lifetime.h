/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_LIFETIME_H
#define EXOBOOT_LINUX_DIRECT16_LIFETIME_H
#include "linux_direct14_transaction.h"
#include "linux_direct16_completion.h"
#include "../core/linux_direct16_pool.h"
#include "../core/p0_ccplex_checked.h"
#include "../../bdk/storage/ld16_hold.h"
#ifndef EXO_LD16_FENCE
#error "The LD16 lifetime requires the enclosing storage and submission pins"
#endif

/* BPMP-private state, never a wire structure. The provider must own the
 * runtime, arena, staged immutable assets and allocated pool independently
 * of the input page. Only the provider can exclude the remaining DMA
 * clients. Its reservation must stay in force even if a sample later fails. */
struct exo_ld16_allocation {
    struct exo_ld16_pool pool;
    uint64_t generation, ttbr0;
    uint8_t digest[32];
};
struct exo_ld16_provider {
    /* A zero return is a clean refusal with no resources outstanding.
     * Negative or invalid returns quarantine the caller. No proposed
     * descriptors, MC inventory or host addresses flow into acquisition. */
    int (*acquire)(void *, unsigned, struct exo_ld16_allocation *);
    int (*held)(void *, unsigned, uint64_t, const uint8_t *);
    /* Fresh board reads only. Use v9 clocks and rails and the v12
     * ld16_cpu_fields encoding. A missing or unstable pair must fail.
     * Never feed historical MEAPI receipts into the launch path. */
    int (*power_sample)(void *,uint32_t *clocks,uint32_t *rails,uint32_t *cpu);
    /* Validate the entire placement against independently held ranges,
     * including all low reservations. Check board admission before use. */
    int (*accept)(void *, const struct exo_ld16_plan *);
    int (*prepare_and_clean)(void *, const uint8_t *, size_t);
    enum exo_p0_ccplex_result (*start_checked)(void *, struct exo_p0_ccplex_report *);
    /* Bounded poll. Timeout is zero. An uncertain read is negative. */
    int (*poll_stop)(void *);
    enum exo_p0_ccplex_result (*stop_checked)(void *, struct exo_p0_ccplex_report *);
    int (*invalidate)(void *);
    int (*snapshot)(void *, uint8_t *, size_t);
    /* All-or-nothing for the exact ticket and generation. Return 1 only
     * after retiring the entire grant. Every other result must retain all
     * ranges and exclusions. The caller quarantines without retrying. */
    int (*release)(void *, unsigned, uint64_t);
};
struct exo_ld16_session {
    const struct exo_ld16_provider *provider;
    void *context;
    unsigned ticket, quarantine, released, terminal;
    struct exo_ld16_plan plan;
    struct exo_ld16_pool_layout layout;
    struct exo_p0_ccplex_report started, stopped;
    struct linux_direct14_transaction_result result;
    uint8_t page[EXO_LD16_PAGE_BYTES];
};

static inline int exo_ld16_still_held(struct exo_ld16_session *s)
{
    if (!ld16_se_submissions_blocked() || !ld16_drivers_pinned(s->ticket) ||
        s->provider->held(s->context,s->ticket,s->plan.lease_generation,
                          s->plan.lease_digest)!=1)
        s->quarantine=1;
    return !s->quarantine;
}

/* Reject known conflicts before preparing the guest. The full checked
 * owner must still perform its own live preflight at START. CPU bits 0..4
 * are the five required resets, bit 5 is only required at checked STOP.
 * Both clock observations must independently show CPUG disabled. */
static inline int exo_ld16_power_conflict(uint32_t clocks,uint32_t rails,uint32_t cpu)
{
    const uint32_t resets=0x1fu, clock_stop=1u<<5;
    return rails!=0 || clocks>127 || (clocks & (1u<<6)) ||
        (cpu & ~clock_stop)!=resets;
}

/* Always let the shared Profile14 tail attempt checked stop after START,
 * including on a bad start receipt, timeout or a lost ownership check.
 * An observed STOP can also be an A57 exception and is never a release. */
static inline int exo_ld16_cpu_step(void *opaque,enum linux_direct14_transaction_step step)
{
    struct exo_ld16_session *s=opaque;
    const struct exo_ld16_provider *ops=s->provider;
    void *ctx=s->context;
    switch (step) {
    case LINUX_DIRECT14_TX_CPU_START: {
        if (!exo_ld16_still_held(s)) return -1;
        const enum exo_p0_ccplex_result r=ops->start_checked(ctx,&s->started);
        const struct exo_p0_ccplex_report *p=&s->started;
        if (r==EXO_P0_CCPLEX_REFUSED && p->result==r && p->phase==EXO_P0_CCPLEX_IDLE &&
            p->failures==EXO_P0_CCPLEX_FAIL_PREFLIGHT && !p->mutations &&
            !p->release_attempted && !p->stop_attempted) return 0;
        /* The checked owner already performs its own stop on start error.
         * Never send an extra stop to an owner with indeterminate state. */
        if (r!=EXO_P0_CCPLEX_OK) return -1;
        if (p->result!=r || p->phase!=EXO_P0_CCPLEX_RUNNING || !p->mutations ||
            p->release_attempted!=1 || p->stop_attempted || p->failures)
            s->quarantine=1;
        return 1;
    }
    case LINUX_DIRECT14_TX_STOP_POLL: {
        if (!exo_ld16_still_held(s)) return -1;
        const int poll=ops->poll_stop(ctx);
        if (!exo_ld16_still_held(s) || (poll!=0 && poll!=1)) return -1;
        return poll;
    }
    case LINUX_DIRECT14_TX_CPU_STOP: {
        const enum exo_p0_ccplex_result r=ops->stop_checked(ctx,&s->stopped);
        const struct exo_p0_ccplex_report *p=&s->stopped;
        if (r!=EXO_P0_CCPLEX_OK || p->result!=r || p->phase!=EXO_P0_CCPLEX_STOPPED ||
            p->stop_attempted!=1 || !p->mutations || p->failures || p->release_attempted)
            return -1;
        return 1;
    }
    case LINUX_DIRECT14_TX_FINAL_INVALID:
        /* STOP does not restore a lost exclusion. Keep the allocation and
         * all pins in quarantine rather than touch a possibly reused range. */
        if (!exo_ld16_still_held(s) || ops->invalidate(ctx)!=1 ||
            !exo_ld16_still_held(s)) return -1;
        return 1;
    case LINUX_DIRECT14_TX_SNAPSHOT:
        if (!exo_ld16_still_held(s)) return -1;
        return ops->snapshot(ctx,s->page,sizeof s->page)==1 && exo_ld16_still_held(s);
    default:
        return -1;
    }
}

/* Invoke through ld16_with_fence() only. One session object per acquisition,
 * stored outside the allocated pool. Success means safe cleanup, including
 * clean refusal. Only terminal records a validated ABI2 halt. */
static inline int exo_ld16_run_fenced(void *opaque,unsigned ticket)
{
    struct exo_ld16_session *s=opaque;
    if (!s || !s->context || !s->provider || s->ticket || s->quarantine ||
        s->released || s->terminal || !ld16_drivers_pinned(ticket) ||
        !ld16_se_submissions_blocked()) return 0;
    const struct exo_ld16_provider *ops=s->provider;
    if (!ops->acquire || !ops->held || !ops->power_sample || !ops->accept || !ops->prepare_and_clean ||
        !ops->start_checked || !ops->poll_stop || !ops->stop_checked ||
        !ops->invalidate || !ops->snapshot || !ops->release) return 0;
    s->ticket=ticket;
    s->result=(struct linux_direct14_transaction_result){
        .outcome=LINUX_DIRECT14_TX_PREPOWER_FAILED, .failed_step=UINT32_MAX
    };
    struct exo_ld16_allocation a={0};
    unsigned terminal=0;
    int rc=ops->acquire(s->context,ticket,&a);
    if (rc==0) return 1;
    if (rc!=1 || !a.generation) goto uncertain;
    s->plan=(struct exo_ld16_plan){
        .generation=1, .lease_generation=a.generation,
        .kernel=a.pool.kernel, .initramfs=a.pool.initramfs, .banks=s->layout.banks
    };
    for (unsigned i=0;i<sizeof a.digest;++i) s->plan.lease_digest[i]=a.digest[i];
    if (!exo_ld16_still_held(s)) goto uncertain;
    if (!exo_ld16_ttbr0_valid(a.ttbr0) ||
        exo_ld16_pool_plan(&a.pool,&s->layout)!=EXO_LD16_MATCH) goto release;
    s->plan.bank_count=s->layout.bank_count;
    if (exo_ld16_encode_inputs(&s->plan,s->page,sizeof s->page)!=EXO_LD16_MATCH) goto release;
    /* Necessary subset of checked CCPLEX preflight, never sufficient. */
    uint32_t clocks=UINT32_MAX,rails=UINT32_MAX,cpu=UINT32_MAX;
    if (ops->power_sample(s->context,&clocks,&rails,&cpu)!=1 ||
        exo_ld16_power_conflict(clocks,rails,cpu)) goto release;
    if (!exo_ld16_still_held(s)) goto uncertain;
    rc=ops->accept(s->context,&s->plan);
    if (rc==0) goto release;
    if (rc!=1 || !exo_ld16_still_held(s)) goto uncertain;
    if (ops->prepare_and_clean(s->context,s->page,sizeof s->page)!=1) goto uncertain;
    s->result=linux_direct14_transaction_cpu(exo_ld16_cpu_step,s);
    if (s->result.quarantined || s->quarantine ||
        (s->result.cpu_started && (!s->result.cpu_stopped || !s->result.snapshot_ready)))
        goto uncertain;
    if (s->result.outcome==LINUX_DIRECT14_TX_COMPLETE)
        terminal=exo_ld16_terminal_halt(&s->plan,a.ttbr0,s->page,sizeof s->page);
release:
    if (!exo_ld16_still_held(s) || ops->release(s->context,ticket,a.generation)!=1)
        goto uncertain;
    s->released=1;
    s->terminal=terminal;
    return 1;
uncertain:
    s->terminal=0;
    s->quarantine=1;
    return 0;
}
#endif
