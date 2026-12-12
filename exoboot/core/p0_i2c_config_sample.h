/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_I2C_CONFIG_SAMPLE_H
#define EXOBOOT_P0_I2C_CONFIG_SAMPLE_H
#include "p0_bounded_wait.h"

/* During configuration load, a busy bus is an ownership violation, not
 * something to normalize into readiness. The two reads are not atomic. */
static inline enum exo_p0_sample exo_p0_i2c_config_sample(uint32_t cfg, uint32_t status,
    uint32_t master_load, uint32_t bus_busy)
{
    if (!master_load || !bus_busy || cfg == UINT32_MAX || status == UINT32_MAX ||
        (status & bus_busy))
        return EXO_P0_SAMPLE_UNREADABLE;
    return (cfg & master_load) ? EXO_P0_SAMPLE_BUSY : EXO_P0_SAMPLE_READY;
}
#endif
