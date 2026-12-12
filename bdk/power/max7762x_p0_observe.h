/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_MAX7762X_P0_OBSERVE_H
#define EXOBOOT_MAX7762X_P0_OBSERVE_H
#include <utils/types.h>
#include "../../exoboot/core/p0_pmic_config_receipt.h"

#if defined(EXO_PMIC_P0_OBSERVER) || defined(EXO_CCPLEX_CHECKED_POWER)
/* Select the CPU enable configuration field from the existing platform table.
 * Exact chip identity is provided by the owner. T210B01 reuses the existing
 * fuse-based address selection. No PMIC transaction or selector write. */
bool max7762x_p0_cpu_enable_field(uint32_t chip, struct exo_p0_pmic_field *result);
#endif
#endif
