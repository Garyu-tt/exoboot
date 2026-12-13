/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_BPMP_P0_OBSERVE_H
#define EXOBOOT_BPMP_P0_OBSERVE_H
#include "../../exoboot/core/p0_bounded_wait.h"

/* Lab-only in the current tree; not wired into the default path.
 * bpmp_p0_cache_maintenance_checked() clears stale terminal events,
 * issues the exact request and clears the observed terminal event itself.
 * A READY result does not prove A57 coherence, safe release, or recovery. */
#if defined(EXO_BPMP_P0_OBSERVER)
enum exo_p0_wait_result bpmp_p0_wait_cache_completion(uint32_t budget_us, uint32_t max_reads);
enum exo_p0_wait_result bpmp_p0_cache_maintenance_checked(uint32_t op,
    uint32_t budget_us, uint32_t max_reads);
#endif
#endif
