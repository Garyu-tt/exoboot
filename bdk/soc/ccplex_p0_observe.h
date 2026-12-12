/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_CCPLEX_P0_OBSERVE_H
#define EXOBOOT_CCPLEX_P0_OBSERVE_H
#include <soc/t210.h>
#include <soc/timer.h>
#include <soc/clock.h>
#include <soc/pmc.h>
#include "../../exoboot/core/p0_bounded_wait.h"
#include "../../exoboot/core/p0_ccplex_power.h"

static inline uint32_t _ccplex_p0_clock(void *unused)
{
    (void)unused;
    return get_tmr_us();
}

static inline enum exo_p0_sample _ccplex_p0_repair(void *unused)
{
    (void)unused;
    uint32_t status = FLOW_CTLR(FLOW_CTLR_RAM_REPAIR);
    return exo_p0_ram_repair_sample(status, RAM_REPAIR_STS);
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
/* Only the platform owner may call this after checking the three PMC
 * request returns and requesting PLLX. These registers describe power
 * state only; they say nothing about the reset vector or a running CPU. */
static inline enum exo_p0_sample ccplex_p0_power_readback(int request_error)
{
    if (request_error)
        return EXO_P0_SAMPLE_UNREADABLE;
    const struct exo_p0_power_check need = {
        BIT(POWER_RAIL_CRAIL) | BIT(POWER_RAIL_C0NC) | BIT(POWER_RAIL_CE0),
        PLL_BASE_ENABLE | PLL_BASE_LOCK
    };
    uint32_t rails = PMC(APBDEV_PMC_PWRGATE_STATUS);
    uint32_t clock = CLOCK(CLK_RST_CONTROLLER_PLLX_BASE);
    return exo_p0_power_sample(need, request_error, rails, clock);
}
#endif
