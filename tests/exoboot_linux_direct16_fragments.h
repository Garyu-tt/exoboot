/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_TEST_LD16_FRAGMENTS_H
#define EXO_TEST_LD16_FRAGMENTS_H
#include "../exoboot/core/linux_direct16_pool.h"

/* Unordered synthetic allocations, including an unusable first fragment.
 * Both the planner regression and the lifetime transaction use this input. */
static inline void ld16_fragmented_pool(struct exo_ld16_pool *p,
    struct skr_r228_profile13_physical_span runs[17])
{
    const uint64_t high = UINT64_C(0x100000000);
    p->allocated = runs;
    p->allocated_count = 17;
    runs[0] = (struct skr_r228_profile13_physical_span){high, high + SZ_2M};
    for (unsigned i = 1; i <= 16; ++i) {
        uint64_t start = high + (2 + (16 - i) * 49) * SZ_2M;
        runs[i] = (struct skr_r228_profile13_physical_span){start, start + 48 * SZ_2M};
    }
}
#endif
