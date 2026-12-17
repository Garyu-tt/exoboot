/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_RESERVATIONS_H
#define EXOBOOT_LINUX_DIRECT16_RESERVATIONS_H

#include "linux_direct16_ownership.h"
#include "../../bdk/soc/t210.h" /* GP_HIDREV_MAJOR_T210B01 */

/* Values supplied by the caller, never register addresses. The eight
 * base/high/size triples correspond to bdk/mem/mc_t210.h:302-384,466-524. */
enum exo_ld16_mc_region {
    EXO_LD16_MC_VPR, EXO_LD16_MC_SEC, EXO_LD16_MC_MTS,
    EXO_LD16_MC_GEN1, EXO_LD16_MC_GEN2, EXO_LD16_MC_GEN3,
    EXO_LD16_MC_GEN4, EXO_LD16_MC_GEN5, EXO_LD16_MC_REGIONS
};

struct exo_ld16_mc_range {
    uint32_t base_lo, base_hi, size_units;
};

/* Bit 0 covers chip, bit 1 covers emem_cfg. Bits 2+3*i through 4+3*i
 * cover base_lo, base_hi and size_units of region i, respectively.
 * A missing observation must never be represented by a zero-size entry. */
enum { EXO_LD16_MC_COMPLETE = (1u << (2 + 3 * EXO_LD16_MC_REGIONS)) - 1u };

struct exo_ld16_mc_snapshot {
    uint32_t present, chip, emem_cfg;
    struct exo_ld16_mc_range region[EXO_LD16_MC_REGIONS];
};

struct exo_ld16_reservations {
    uint64_t dram_end;
    struct skr_r228_profile13_physical_span active[EXO_LD16_MC_REGIONS];
    size_t active_count;
};

/* Pure T210B01 geometry check. Preserve overlapping exclusions in register
 * order. Add them to any other live owners in exo_ld16_observation.active.
 * Success proves neither snapshot freshness nor access, ownership or launch
 * permission. No memory at the reported addresses is accessed. */
static inline enum exo_ld16_check exo_ld16_decode_reservations(
    const struct exo_ld16_mc_snapshot *snapshot, struct exo_ld16_reservations *out)
{
    if (!snapshot || !out || (snapshot->present & ~(uint32_t)EXO_LD16_MC_COMPLETE))
        return EXO_LD16_CONTRACT;
    if (snapshot->present != EXO_LD16_MC_COMPLETE)
        return EXO_LD16_UNCONFIRMED;
    /* Only the two configured densities in bdk/mem/sdram_config_t210b01.inl
     * lines 555 and 820. Reject unrecognised modes, including EMEM_CFG bit 31. */
    if (snapshot->chip != GP_HIDREV_MAJOR_T210B01 ||
        (snapshot->emem_cfg != 4096 && snapshot->emem_cfg != 8192))
        return EXO_LD16_CONTRACT;
    struct exo_ld16_reservations result = {
        .dram_end = DRAM_START + (uint64_t)snapshot->emem_cfg * SZ_1M
    };
    for (unsigned i = 0; i < EXO_LD16_MC_REGIONS; ++i) {
        const struct exo_ld16_mc_range *r = &snapshot->region[i];
        /* T210B01 LP0 packing in modules/hekate_libsys_lp0/sys_sdramlp0.c
         * lines 1897-1921 and 1990-2021 keeps HI[1:0], size[11:0],
         * BOM[31:20] for VPR/SEC/MTS and BOM[31:17] for GEN1-5. */
        const uint32_t unit = i < EXO_LD16_MC_GEN1 ? SZ_1M : SZ_128K;
        if (r->base_hi > 3u || r->size_units > 0xfffu)
            return EXO_LD16_CONTRACT;
        if (r->base_lo & (unit - 1u))
            return EXO_LD16_UNALIGNED;
        /* Disabled VPR/SEC/MTS may retain a programmed base. See
         * bdk/mem/sdram_config_t210b01.inl:594-596,618-620,710-712. */
        if (!r->size_units) continue;
        const uint64_t begin = ((uint64_t)r->base_hi << 32) | r->base_lo;
        const uint64_t bytes = (uint64_t)r->size_units * unit;
        struct skr_r228_profile13_physical_span *span = &result.active[result.active_count];
        if (begin < DRAM_START || bytes > SIZE_MAX ||
            !skr_r228_profile13_span_make(begin, (size_t)bytes, span) ||
            span->end > result.dram_end)
            return EXO_LD16_RANGE;
        ++result.active_count;
    }
    *out = result;
    return EXO_LD16_MATCH;
}

#endif
