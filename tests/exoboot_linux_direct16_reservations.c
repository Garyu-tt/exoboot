/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/core/linux_direct16_reservations.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const struct exo_ld16_mc_snapshot empty = {
    .present = EXO_LD16_MC_COMPLETE, .chip = GP_HIDREV_MAJOR_T210B01,
    .emem_cfg = 4096, .region = {
        [EXO_LD16_MC_VPR] = {0xfff00000, 0, 0},
        [EXO_LD16_MC_SEC] = {0xfff00000, 0, 0},
        [EXO_LD16_MC_MTS] = {0xfff00000, 0, 0}
    }
};

static void reject(const struct exo_ld16_mc_snapshot *input, enum exo_ld16_check reason)
{
    struct exo_ld16_reservations out;
    unsigned char saved[sizeof out];
    memset(&out, 0xa5, sizeof out);
    memcpy(saved, &out, sizeof out);
    assert(exo_ld16_decode_reservations(input, &out) == reason);
    assert(!memcmp(saved, &out, sizeof out));
}

static void check_fields(void)
{
    struct exo_ld16_reservations out;
    assert(exo_ld16_decode_reservations(&empty, &out) == EXO_LD16_MATCH);
    assert(out.dram_end == UINT64_C(0x180000000) && !out.active_count);
    reject(NULL, EXO_LD16_CONTRACT);
    assert(exo_ld16_decode_reservations(&empty, NULL) == EXO_LD16_CONTRACT);
    for (unsigned bit = 0; bit < 32; ++bit) {
        struct exo_ld16_mc_snapshot input = empty;
        input.present ^= UINT32_C(1) << bit;
        reject(&input, bit < 26 ? EXO_LD16_UNCONFIRMED : EXO_LD16_CONTRACT);
    }
    struct exo_ld16_mc_snapshot input = empty;
    input.chip = GP_HIDREV_MAJOR_T210;
    reject(&input, EXO_LD16_CONTRACT);
    const uint32_t bad_cfg[] = {0, 4095, 4097, 8193, 0x80001000, UINT32_MAX};
    for (size_t i = 0; i < sizeof bad_cfg / sizeof bad_cfg[0]; ++i) {
        input = empty;
        input.emem_cfg = bad_cfg[i];
        reject(&input, EXO_LD16_CONTRACT);
    }
    for (unsigned i = 0; i < EXO_LD16_MC_REGIONS; ++i) {
        const uint32_t unit = i < 3 ? 0x100000 : 0x20000;
        struct exo_ld16_mc_range *r = &input.region[i];
        input = empty;
        *r = (struct exo_ld16_mc_range){0x80000000 + unit, 0, 0xfff};
        assert(exo_ld16_decode_reservations(&input, &out) == EXO_LD16_MATCH);
        assert(out.active_count == 1 && out.active[0].begin == 0x80000000u + unit);
        assert(out.active[0].end == UINT64_C(0x80000000) + UINT64_C(4096) * unit);
        r->size_units = 0x1000;
        reject(&input, EXO_LD16_CONTRACT);
        r->size_units = 0;
        r->base_hi = 4;
        reject(&input, EXO_LD16_CONTRACT);
        r->base_hi = 0;
        r->base_lo |= unit >> 1;
        reject(&input, EXO_LD16_UNALIGNED);
        *r = (struct exo_ld16_mc_range){0x80000000 - unit, 0, 2};
        reject(&input, EXO_LD16_RANGE);
    }
}

static void check_high_addresses(void)
{
    struct exo_ld16_mc_snapshot input = empty;
    struct exo_ld16_reservations out;
    for (unsigned i = 0; i < EXO_LD16_MC_REGIONS; ++i)
        input.region[i] = (struct exo_ld16_mc_range){0xfff00000, 0, 2};
    input.region[EXO_LD16_MC_GEN4] = (struct exo_ld16_mc_range){0, 1, 1};
    struct exo_ld16_mc_range *last = &input.region[EXO_LD16_MC_GEN5];
    *last = (struct exo_ld16_mc_range){0x7ffe0000, 1, 1};
    assert(exo_ld16_decode_reservations(&input, &out) == EXO_LD16_MATCH);
    assert(out.active_count == 8);
    assert(out.active[0].begin == 0xfff00000 && out.active[0].end == UINT64_C(0x100100000));
    assert(out.active[3].end == UINT64_C(0xfff40000));
    assert(out.active[6].begin == UINT64_C(0x100000000));
    assert(out.active[7].end == out.dram_end);
    /* An invalid final entry must not publish even the seven valid entries. */
    last->size_units = 2;
    reject(&input, EXO_LD16_RANGE);
    *last = (struct exo_ld16_mc_range){0xfffe0000, 3, 2};
    reject(&input, EXO_LD16_RANGE);
    input.emem_cfg = 8192;
    *last = (struct exo_ld16_mc_range){0x7ffe0000, 2, 1};
    assert(exo_ld16_decode_reservations(&input, &out) == EXO_LD16_MATCH);
    assert(out.dram_end == UINT64_C(0x280000000) && out.active[7].end == out.dram_end);
}

static void check_preflight(void)
{
    const struct exo_ld16_bank bank = {0, 0x96000000, SZ_2M, 0, 0};
    const struct exo_ld16_plan plan = {
        .generation = 1, .lease_generation = 17, .lease_digest = {1},
        .kernel = {0xb4000000, 1, SZ_32M}, .initramfs = {0xb6000000, 1, SZ_2M},
        .banks = &bank, .bank_count = 1
    };
    const struct exo_ld16_receipt receipts[] = {
        {0xb0200000, SZ_2M, 1}, {0xb0400000, SZ_8M, 1},
        {0xb4000000, SZ_32M, 1}, {0xb6000000, SZ_2M, 1}, {0x96000000, SZ_2M, 1}
    };
    struct exo_ld16_reservations out;
    struct exo_ld16_mc_snapshot input = empty;
    input.region[EXO_LD16_MC_GEN1] = (struct exo_ld16_mc_range){0x961e0000, 0, 1};
    assert(exo_ld16_decode_reservations(&input, &out) == EXO_LD16_MATCH);
    struct exo_ld16_observation observation = {
        .generation = 17, .digest = {1}, .ram_disk_exclusive = 1,
        .storage_dma_quiesced = 1, .chainloader_inactive = 1,
        .owned = receipts, .owned_count = sizeof receipts / sizeof receipts[0],
        .active = out.active, .active_count = out.active_count
    };
    assert(exo_ld16_check_ownership(&plan, &observation) == EXO_LD16_ACTIVE);
    input.region[EXO_LD16_MC_GEN1].base_lo = 0x96200000;
    assert(exo_ld16_decode_reservations(&input, &out) == EXO_LD16_MATCH);
    assert(exo_ld16_check_ownership(&plan, &observation) == EXO_LD16_CAPACITY);
}

int main(void)
{
    check_fields();
    check_high_addresses();
    check_preflight();
    puts("LD16 T210B01 snapshot decoding, 64-bit exclusions and atomic refusals passed");
    return 0;
}
