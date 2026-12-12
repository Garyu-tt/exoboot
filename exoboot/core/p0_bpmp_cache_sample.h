/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_BPMP_CACHE_SAMPLE_H
#define EXOBOOT_P0_BPMP_CACHE_SAMPLE_H
#include "p0_bounded_wait.h"

static inline enum exo_p0_sample exo_p0_bpmp_cache_sample(
    uint32_t config, uint32_t events, uint32_t enabled, uint32_t done, uint32_t error)
{
    if (!enabled || !done || !error || (done & error) ||
        config == UINT32_MAX || events == UINT32_MAX ||
        !(config & enabled) || (events & error))
        return EXO_P0_SAMPLE_UNREADABLE;
    return events & done ? EXO_P0_SAMPLE_READY : EXO_P0_SAMPLE_BUSY;
}
#endif
