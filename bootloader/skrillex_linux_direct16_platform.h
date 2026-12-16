/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_PLATFORM_H
#define EXOBOOT_LINUX_DIRECT16_PLATFORM_H

#include "skrillex_r228_profile13_platform_ownership.h"
#include "../exoboot/core/linux_direct16_ownership.h"

/* Check current BDK state without calling any teardown, sync or write routine.
 * An idle controller cannot attest exclusive memory or stop the chainloader.
 * These observations must be supplied independently by the memory owner. */
static inline enum exo_ld16_check exo_ld16_check_platform(
    const struct exo_ld16_plan *plan, const struct exo_ld16_observation *owner)
{
    if (!plan || !owner)
        return EXO_LD16_UNCONFIRMED;
    struct exo_ld16_observation observed = *owner;
    observed.storage_dma_quiesced =
        skr_r228_profile13_platform_storage_is_quiesced() ? 1u : 0u;
    return exo_ld16_check_ownership(plan, &observed);
}

#endif
