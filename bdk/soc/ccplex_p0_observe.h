/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_CCPLEX_P0_OBSERVE_H
#define EXOBOOT_CCPLEX_P0_OBSERVE_H
#include <soc/t210.h>
#include <soc/timer.h>
#include "../../exoboot/core/p0_bounded_wait.h"

static inline uint32_t _ccplex_p0_clock(void *unused)
{
    (void)unused;
    return get_tmr_us();
}

static inline enum exo_p0_sample _ccplex_p0_repair(void *unused)
{
    (void)unused;
    return (FLOW_CTLR(FLOW_CTLR_RAM_REPAIR) & RAM_REPAIR_STS) ?
        EXO_P0_SAMPLE_READY : EXO_P0_SAMPLE_BUSY;
}

/* Experimental observer only: invoke solely after the exclusive board
 * owner issues a fresh repair request and rules out a stale status bit.
 * This reads the existing timer/status; it never issues a request, writes
 * registers, releases reset, starts CPU0 or signals guest READY. Native
 * HOS/L4T/SMMU and fallback do not call it. */
static inline enum exo_p0_wait_result ccplex_p0_wait_ram_repair(
    uint32_t budget_us, uint32_t max_reads)
{
    return exo_p0_wait_bounded(_ccplex_p0_clock, _ccplex_p0_repair, 0, budget_us, max_reads);
}
#endif
