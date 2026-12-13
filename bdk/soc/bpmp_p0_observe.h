/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_BPMP_P0_OBSERVE_H
#define EXOBOOT_BPMP_P0_OBSERVE_H
#include "../../exoboot/core/p0_bounded_wait.h"
#include "../../exoboot/core/p0_bpmp_cache_line_checked.h"

/* Lab-only in the current tree; not wired into the default path.
 * The way helper clears stale terminal events, issues the exact request and
 * clears the observed terminal event itself. The line helper performs only
 * INVALID_LINE, requires one aligned DRAM address, reads it back exactly and
 * publishes a receipt. A READY result does not prove A57 coherence, safe
 * release, ownership, or recovery. */
#if defined(EXO_BPMP_P0_OBSERVER)
enum exo_p0_wait_result bpmp_p0_wait_cache_completion(uint32_t budget_us, uint32_t max_reads);
enum exo_p0_wait_result bpmp_p0_cache_maintenance_checked(uint32_t op,
    uint32_t budget_us, uint32_t max_reads);
enum exo_p0_wait_result bpmp_p0_cache_invalid_line_checked(uint32_t address,
    uint32_t budget_us, uint32_t max_reads,
    struct exo_p0_bpmp_cache_line_receipt *receipt);
#endif
#endif
