/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_BPMP_CACHE_CHECKED_H
#define EXOBOOT_P0_BPMP_CACHE_CHECKED_H
#include <stdint.h>
#include "p0_bounded_wait.h"
#include "p0_bpmp_cache_sample.h"

struct exo_p0_bpmp_cache_ops {
    uint32_t (*clock)(void *context);
    uint32_t (*config)(void *context);
    uint32_t (*events)(void *context);
    void (*clear)(void *context, uint32_t mask);
    void (*request)(void *context, uint32_t value);
};

struct exo_p0_bpmp_cache_wait {
    const struct exo_p0_bpmp_cache_ops *ops;
    void *context;
    uint32_t enabled, done, error;
};

static inline uint32_t exo_p0_bpmp_cache_clock(void *opaque)
{
    struct exo_p0_bpmp_cache_wait *wait = opaque;
    return wait->ops->clock(wait->context);
}

static inline enum exo_p0_sample exo_p0_bpmp_cache_status(void *opaque)
{
    struct exo_p0_bpmp_cache_wait *wait = opaque;
    uint32_t config = wait->ops->config(wait->context);
    uint32_t events = wait->ops->events(wait->context);
    return exo_p0_bpmp_cache_sample(config, events, wait->enabled,
        wait->done, wait->error);
}

/* One fresh, bounded maintenance transaction. Stale terminal bits are
 * cleared and observed absent before the request. Once that first clear is
 * attempted, a second clear is always issued before returning. ERROR wins
 * over DONE, elapsed time and a read cap independently bound the wait. */
static inline enum exo_p0_wait_result exo_p0_bpmp_cache_checked(
    const struct exo_p0_bpmp_cache_ops *ops, void *context,
    uint32_t request, uint32_t enabled, uint32_t done, uint32_t error,
    uint32_t budget, uint32_t reads)
{
    const uint32_t half = UINT32_C(0x80000000);
    if (!ops || !ops->clock || !ops->config || !ops->events ||
        !ops->clear || !ops->request || !request || !enabled || !done ||
        !error || (done & error) || !budget || budget >= half || !reads ||
        reads > UINT32_C(1048576))
        return EXO_P0_WAIT_INVALID;

    uint32_t config = ops->config(context);
    uint32_t events = ops->events(context);
    if (config == UINT32_MAX || events == UINT32_MAX || !(config & enabled))
        return EXO_P0_WAIT_READ_FAULT;

    const uint32_t terminal = done | error;
    ops->clear(context, terminal);
    config = ops->config(context);
    events = ops->events(context);
    if (config == UINT32_MAX || events == UINT32_MAX ||
        !(config & enabled) || (events & terminal)) {
        ops->clear(context, terminal);
        return EXO_P0_WAIT_READ_FAULT;
    }

    ops->request(context, request);
    struct exo_p0_bpmp_cache_wait wait = {
        .ops = ops, .context = context, .enabled = enabled,
        .done = done, .error = error
    };
    enum exo_p0_wait_result result = exo_p0_wait_bounded(
        exo_p0_bpmp_cache_clock, exo_p0_bpmp_cache_status, &wait,
        budget, reads);

    config = ops->config(context);
    events = ops->events(context);
    ops->clear(context, terminal);
    if (config == UINT32_MAX || events == UINT32_MAX || !(config & enabled) ||
        (events & error) || (result == EXO_P0_WAIT_READY && !(events & done)))
        return EXO_P0_WAIT_READ_FAULT;
    return result;
}
#endif
