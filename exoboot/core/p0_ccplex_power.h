/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_CCPLEX_POWER_H
#define EXOBOOT_P0_CCPLEX_POWER_H
#include "p0_bounded_wait.h"

/* A status bit in a failed all-ones read is not completion. The caller must
 * issue the exact repair request under exclusive platform ownership before
 * sampling. DONE is a level indication and need not make a low-to-high edge. */
static inline enum exo_p0_sample exo_p0_ram_repair_sample(uint32_t value, uint32_t done)
{
    if (!done || value == UINT32_MAX)
        return EXO_P0_SAMPLE_UNREADABLE;
    return (value & done) == done ? EXO_P0_SAMPLE_READY : EXO_P0_SAMPLE_BUSY;
}

struct exo_p0_power_check {
    uint32_t required_rails;
    uint32_t required_clock;
};

/* A readback sample after verified successful requests. Never translate a
 * timed-out/failed request, bogus register value, or unavailable snapshot
 * into readiness. A match is not ownership, guest READY or safe cleanup. */
static inline enum exo_p0_sample exo_p0_power_sample(
    struct exo_p0_power_check mask, int request_error, uint32_t rails, uint32_t clock)
{
    if (request_error || !mask.required_rails || !mask.required_clock ||
        rails == UINT32_MAX || clock == UINT32_MAX)
        return EXO_P0_SAMPLE_UNREADABLE;
    return ((rails & mask.required_rails) == mask.required_rails &&
            (clock & mask.required_clock) == mask.required_clock) ?
            EXO_P0_SAMPLE_READY : EXO_P0_SAMPLE_BUSY;
}
#endif
