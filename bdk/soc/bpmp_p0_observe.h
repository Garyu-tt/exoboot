/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_BPMP_P0_OBSERVE_H
#define EXOBOOT_BPMP_P0_OBSERVE_H
#include "../../exoboot/core/p0_bounded_wait.h"

/* Compile-only in the current tree; not wired into the default path.
 * The exclusive BPMP owner must establish fresh maintenance and clear
 * stale status before calling. A positive observation does not prove
 * A57 coherence, safe release, or recovery. */
#if defined(EXO_BPMP_P0_OBSERVER)
enum exo_p0_wait_result bpmp_p0_wait_cache_completion(uint32_t budget_us, uint32_t max_reads);
#endif
#endif
