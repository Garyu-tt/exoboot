/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_I2C_P0_OBSERVE_H
#define EXOBOOT_I2C_P0_OBSERVE_H
#include "../../exoboot/core/p0_bounded_wait.h"

/* Compile-only until an exclusive I2C5 owner exists. Call after issuing a
 * fresh configuration-load request and before starting any bus transaction.
 * READY describes controller readback only, not PMIC state or rail voltage. */
#if defined(EXO_I2C_P0_OBSERVER)
enum exo_p0_wait_result i2c_p0_wait_config_load(uint32_t budget_us, uint32_t max_reads);
#endif
#endif
