/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_POOL_H
#define EXOBOOT_LINUX_DIRECT16_POOL_H

#include "linux_direct16_ownership.h"

/* The provider supplies its complete, disjoint allocation for one session.
 * Neither dram_end nor an empty exclusion list contributes a single block.
 * The resulting layout is a placement proposal, never an ownership receipt. */
struct exo_ld16_pool {
    uint64_t dram_end;
    const struct skr_r228_profile13_physical_span *allocated, *excluded;
    size_t allocated_count, excluded_count;
    struct exo_ld16_asset kernel, initramfs;
};

struct exo_ld16_pool_layout {
    struct exo_ld16_bank banks[EXO_LD16_MAX_BANKS];
    size_t bank_count;
};

enum {
    EXO_LD16_POOL_WINDOWS = 6, /* Above 4 GiB on a board with 8 GiB from DRAM_START. */
    EXO_LD16_POOL_PER_WINDOW = SZ_1G / EXO_LD16_ALIGNMENT,
    EXO_LD16_POOL_BLOCKS = EXO_LD16_POOL_WINDOWS * EXO_LD16_POOL_PER_WINDOW,
    EXO_LD16_POOL_NEEDED = EXO_LD16_MIN_RAM / EXO_LD16_ALIGNMENT
};
_Static_assert(SKR_R228_PROFILE13_PHYSICAL_END + (uint64_t)EXO_LD16_POOL_BLOCKS *
    EXO_LD16_ALIGNMENT == DRAM_START + UINT64_C(8) * SZ_1G, "T210B01 pool bounds");
_Static_assert(EXO_LD16_MIN_RAM + (EXO_LD16_MAX_BANKS - 1u) * EXO_LD16_ALIGNMENT
    <= UINT64_C(0xe0000000), "guest RAM plus ABI2 holes");

static inline unsigned exo_ld16_pool_window_count(unsigned mask)
{
    unsigned n = 0;
    for (; mask; mask &= mask - 1u) ++n;
    return n;
}

struct exo_ld16_pool_run { unsigned first, blocks; };

/* For a given L2 selection, the 16 largest contiguous runs maximize
 * usable RAM. Largest first also maximizes the guest's initial low bank. */
static inline unsigned exo_ld16_pool_runs(const uint32_t *map, unsigned mask,
    struct exo_ld16_pool_run runs[EXO_LD16_MAX_BANKS])
{
    unsigned length = 0, count = 0;
    for (unsigned i = 0; i <= EXO_LD16_POOL_BLOCKS; ++i) {
        if (i < EXO_LD16_POOL_BLOCKS && (mask & (1u << (i / EXO_LD16_POOL_PER_WINDOW))) &&
            (map[i / 32] & (UINT32_C(1) << (i % 32)))) {
            ++length;
            continue;
        }
        if (!length) continue;
        unsigned pos = count;
        while (pos && runs[pos - 1].blocks < length) {
            if (pos < EXO_LD16_MAX_BANKS) runs[pos] = runs[pos - 1];
            --pos;
        }
        if (pos < EXO_LD16_MAX_BANKS) {
            runs[pos] = (struct exo_ld16_pool_run){i - length, length};
            if (count < EXO_LD16_MAX_BANKS) ++count;
        }
        length = 0;
    }
    return count;
}

/* Start from an empty result. No output changes on failure. All intervals
 * are half-open physical byte offsets, including unaligned exclusions. */
static inline enum exo_ld16_check exo_ld16_pool_plan(const struct exo_ld16_pool *pool,
    struct exo_ld16_pool_layout *out)
{
    const uint64_t high = SKR_R228_PROFILE13_PHYSICAL_END;
    const uint64_t step = EXO_LD16_ALIGNMENT;
    if (!pool || !out || out->bank_count || pool->allocated_count > EXO_LD16_MAX_ACTIVE ||
        pool->excluded_count > EXO_LD16_MAX_ACTIVE ||
        (pool->allocated_count && !pool->allocated) || (pool->excluded_count && !pool->excluded))
        return EXO_LD16_CONTRACT;
    if (!pool->allocated_count) return EXO_LD16_UNCONFIRMED;
    if (pool->dram_end <= high || pool->dram_end > high + EXO_LD16_POOL_BLOCKS * step)
        return EXO_LD16_RANGE;
    for (size_t i = 0; i < pool->excluded_count; ++i)
        if (pool->excluded[i].begin >= pool->excluded[i].end) return EXO_LD16_RANGE;

    /* Runtime and adjacent Fixed128 arena, plus both full low reservations. */
    const struct exo_ld16_asset fixed[] = {
        {PSTORE_ADDR + PSTORE_SZ, SZ_2M + SZ_8M, SZ_2M + SZ_8M},
        pool->kernel, pool->initramfs
    };
    struct skr_r228_profile13_physical_span low[3];
    unsigned low_mask = 0;
    for (unsigned i = 0; i < 3; ++i) {
        if (!fixed[i].bytes || fixed[i].bytes > fixed[i].reservation) return EXO_LD16_CONTRACT;
        enum exo_ld16_check rc = exo_ld16_physical_span(fixed[i].address,
            fixed[i].reservation, 0, &low[i]);
        if (rc != EXO_LD16_MATCH) return rc;
        for (unsigned j = 0; j < i; ++j)
            if (skr_r228_profile13_spans_overlap(low + i, low + j)) return EXO_LD16_OVERLAP;
        for (size_t j = 0; j < pool->excluded_count; ++j)
            if (skr_r228_profile13_spans_overlap(low + i, pool->excluded + j)) return EXO_LD16_ACTIVE;
        for (unsigned n = low[i].begin >> 30; n <= (low[i].end - 1) >> 30; ++n)
            low_mask |= 1u << n;
    }

    /* Admit only wholly allocated blocks. Clamp before rounding so even
     * an exclusion ending at UINT64_MAX cannot wrap into another window. */
    uint32_t map[EXO_LD16_POOL_BLOCKS / 32] = {0};
    unsigned available = 0;
    for (size_t i = 0; i < pool->allocated_count; ++i) {
        const struct skr_r228_profile13_physical_span *s = pool->allocated + i;
        if (s->begin < high || s->begin >= s->end || s->end > pool->dram_end)
            return EXO_LD16_RANGE;
        for (size_t j = 0; j < i; ++j)
            if (skr_r228_profile13_spans_overlap(s, pool->allocated + j)) return EXO_LD16_OVERLAP;
        const unsigned first = (s->begin - high + step - 1) / step;
        const unsigned end = (s->end - high) / step;
        for (unsigned n = first; n < end; ++n) {
            map[n / 32] |= UINT32_C(1) << (n % 32);
            available |= 1u << (n / EXO_LD16_POOL_PER_WINDOW);
        }
    }
    for (size_t i = 0; i < pool->excluded_count; ++i) {
        const struct skr_r228_profile13_physical_span *s = pool->excluded + i;
        if (s->end <= high || s->begin >= pool->dram_end) continue;
        const uint64_t limit = s->end < pool->dram_end ? s->end : pool->dram_end;
        const unsigned first = s->begin <= high ? 0 : (s->begin - high) / step;
        const unsigned end = (limit - high + step - 1) / step;
        for (unsigned n = first; n < end; ++n)
            map[n / 32] &= ~(UINT32_C(1) << (n % 32));
    }

    /* At most six high windows. Try every legal subset so scarce L2 pages
     * cannot be consumed by small fragments ahead of a usable span. */
    const unsigned budget = 4u - exo_ld16_pool_window_count(low_mask);
    for (unsigned mask = 1; mask <= available; ++mask) {
        if ((mask & ~available) || exo_ld16_pool_window_count(mask) > budget) continue;
        struct exo_ld16_pool_run runs[EXO_LD16_MAX_BANKS];
        const unsigned count = exo_ld16_pool_runs(map, mask, runs);
        struct exo_ld16_pool_layout layout = {0};
        unsigned need = EXO_LD16_POOL_NEEDED;
        uint64_t guest = 0;
        for (unsigned i = 0; i < count && need; ++i) {
            const unsigned blocks = runs[i].blocks < need ? runs[i].blocks : need;
            layout.banks[i] = (struct exo_ld16_bank){
                guest, high + runs[i].first * step, blocks * step, 0, 0
            };
            ++layout.bank_count;
            guest += blocks * step + step;
            need -= blocks;
        }
        if (!need) {
            *out = layout;
            return EXO_LD16_MATCH;
        }
    }
    return EXO_LD16_CAPACITY;
}
#endif
