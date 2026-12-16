/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/core/linux_direct16_ownership.h"

#include <assert.h>
#include <stdio.h>

static const struct exo_ld16_bank virt[] = {
    { 0,          0x80000000, SZ_512M, 0, 0 },
    { 0x20200000, 0xc0000000, SZ_512M, 0, 0 },
    { 0x40400000, 0xe0000000, SZ_512M, 0, 0 }
};

static void check_switch_windows(void)
{
    struct skr_r228_profile13_physical_span span;
    /* Each virt bank is unsafe independently, even though the last ends
     * exactly at 4 GiB. Caller-supplied receipts cannot authorize them. */
    for (size_t i = 0; i < 3; ++i)
        assert(exo_ld16_physical_span(virt[i].backing_physical, virt[i].bytes,
                                     1, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(UINT64_MAX - SZ_2M + 1, SZ_2M, 1, &span) == EXO_LD16_RANGE);
    assert(exo_ld16_physical_span(0x100000000ULL, SZ_2M, 1, &span) == EXO_LD16_RANGE);
    assert(exo_ld16_physical_span(0xffe00000, SZ_4M, 1, &span) == EXO_LD16_RANGE);
    assert(exo_ld16_physical_span(0x100000, SZ_2M, 1, &span) == EXO_LD16_RANGE);
    assert(exo_ld16_physical_span(PSTORE_ADDR - SZ_2M, SZ_4M, 1, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(NX_BIS_CACHE_ADDR, SZ_2M, 1, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(NX_BIS_LOOKUP_ADDR, SZ_2M, 1, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(SDMMC_ALT_DMA_BUFFER, SZ_2M, 0, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(SDMMC_ALT_DMA_BUFFER - SZ_2M, SZ_4M, 1, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(NYX_STORAGE_ADDR - SZ_2M, SZ_4M, 1, &span) == EXO_LD16_RESERVED);
    assert(exo_ld16_physical_span(RAM_DISK_ADDR, SZ_2M, 1, &span) == EXO_LD16_MATCH);
    assert(exo_ld16_physical_span(PSTORE_ADDR - SZ_2M, SZ_2M, 1, &span) == EXO_LD16_MATCH);
    assert(exo_ld16_physical_span(SDMMC_ALT_DMA_BUFFER, SZ_128M, 1, &span) == EXO_LD16_MATCH);
    assert(span.end == NYX_STORAGE_ADDR);
}

/* Enumerate complete aligned blocks, without accessing the physical addresses. */
static void check_capacity(const struct exo_ld16_plan *plan)
{
    struct skr_r228_profile13_physical_span span;
    uint64_t available = 0;
    for (uint64_t p = DRAM_START; p < SKR_R228_PROFILE13_PHYSICAL_END; p += SZ_2M) {
        if (exo_ld16_physical_span(p, SZ_2M, 1, &span) == EXO_LD16_MATCH)
            available += SZ_2M;
    }
    /* The first 128 KiB after NX_BIS_CACHE_ADDR + 256 MiB exclude a
     * complete 2 MiB block. The maximum ignores any other active users. */
    assert(available == UINT64_C(1020) * SZ_1M);
    assert(available < EXO_LD16_MIN_RAM);
    uint64_t fixed = SZ_2M + SZ_8M + plan->kernel.reservation + plan->initramfs.reservation;
    assert(available - fixed == UINT64_C(976) * SZ_1M);
    printf("Nyx MiB: eligible %u, after reservations %u, required %u\n",
           (unsigned)(available / SZ_1M), (unsigned)((available - fixed) / SZ_1M),
           (unsigned)(EXO_LD16_MIN_RAM / SZ_1M));
}

int main(void)
{
    check_switch_windows();
    struct exo_ld16_plan plan = {
        .generation = 1, .lease_generation = 17, .lease_digest = {0x42},
        .kernel = { 0xb4000000, 0x100001, SZ_32M },
        .initramfs = { 0xb6000000, 209, SZ_2M },
        .banks = virt, .bank_count = 3
    };
    assert(exo_ld16_check_ownership(&plan, NULL) == EXO_LD16_RESERVED);

    check_capacity(&plan);

    /* Synthetic evidence for two small spans exercises individual checks.
     * Even with every record present, this fixture must fail capacity. */
    struct exo_ld16_bank banks[] = {
        { 0,          0x96000000, SZ_256M, 0, 0 },
        { 0x10200000, 0xe5000000, SZ_128M, 0, 0 }
    };
    struct exo_ld16_receipt owned[] = {
        { 0xb0200000, SZ_2M,   1 }, { 0xb0400000, SZ_8M,   1 },
        { 0xb4000000, SZ_32M,  1 }, { 0xb6000000, SZ_2M,   1 },
        { 0x96000000, SZ_256M, 1 }, { 0xe5000000, SZ_128M, 1 }
    };
    struct skr_r228_profile13_physical_span active = {0xb6200000, 0xb6200001};
    struct exo_ld16_observation observed = {
        .generation = 17, .digest = {0x42},
        .ram_disk_exclusive = 1, .storage_dma_quiesced = 1, .chainloader_inactive = 1,
        .owned = owned, .owned_count = 6, .active = &active, .active_count = 1
    };
    plan.banks = banks;
    plan.bank_count = 2;
    banks[0].guest_base = SZ_2M;
    assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_CONTRACT);
    banks[0].guest_base = 0;
    plan.lease_digest[0] = observed.digest[0] = 0;
    assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_UNCONFIRMED);
    plan.lease_digest[0] = observed.digest[0] = 0x42;
    assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_CAPACITY);
    assert(exo_ld16_check_ownership(NULL, &observed) == EXO_LD16_CONTRACT);
    assert(exo_ld16_check_ownership(&plan, NULL) == EXO_LD16_UNCONFIRMED);

#define BAD_PLAN(member, value, reason) do { \
    struct exo_ld16_plan bad = plan; \
    bad.member = (value); \
    assert(exo_ld16_check_ownership(&bad, &observed) == EXO_LD16_##reason); \
} while (0)
    BAD_PLAN(bank_count, 0, CONTRACT);
    BAD_PLAN(bank_count, 17, CONTRACT);
    BAD_PLAN(banks, NULL, CONTRACT);
    BAD_PLAN(generation, 2, CONTRACT);
    BAD_PLAN(flags, 1, CONTRACT);
    BAD_PLAN(storage_generation, 1, CONTRACT);
    BAD_PLAN(lease_generation, 0, UNCONFIRMED);
    BAD_PLAN(lease_digest[0], 0, UNCONFIRMED);
    BAD_PLAN(kernel.bytes, SZ_32M + 1, CONTRACT);
    BAD_PLAN(initramfs.bytes, 0, CONTRACT);
    BAD_PLAN(kernel.address, 0xb0200000, OVERLAP);
    BAD_PLAN(initramfs.address, 0xb0a00000, OVERLAP);
    BAD_PLAN(kernel.reservation, SZ_32M + SZ_2M, OVERLAP);
    BAD_PLAN(kernel.address, 0xb4000001, UNALIGNED);
    BAD_PLAN(kernel.reservation, SZ_32M - 1, UNALIGNED);
    BAD_PLAN(initramfs.reservation, UINT64_MAX, RANGE);
    BAD_PLAN(initramfs.address, UINT64_MAX - SZ_2M + 1, RANGE);
#undef BAD_PLAN

#define BAD_BANK(member, value, reason) do { \
    struct exo_ld16_bank bad[] = {banks[0], banks[1]}; \
    bad[1].member = (value); \
    plan.banks = bad; \
    assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_##reason); \
    plan.banks = banks; \
} while (0)
    BAD_BANK(flags, 1, CONTRACT);
    BAD_BANK(reserved, 1, CONTRACT);
    BAD_BANK(bytes, 0, CONTRACT);
    BAD_BANK(guest_base, SZ_256M, OVERLAP);
    BAD_BANK(guest_base, SZ_256M + 1, UNALIGNED);
    BAD_BANK(guest_base, UINT64_MAX - SZ_2M + 1, RANGE);
    BAD_BANK(guest_base, 0xe0000000, RANGE);
    BAD_BANK(backing_physical, 0x96000000, OVERLAP);
    BAD_BANK(backing_physical, 0xb5e00000, OVERLAP);
    BAD_BANK(backing_physical, 0xe5000001, UNALIGNED);
    BAD_BANK(backing_physical, UINT64_MAX - SZ_2M + 1, RANGE);
    BAD_BANK(bytes, SZ_128M - 1, UNALIGNED);
#undef BAD_BANK

#define UNCONFIRMED(member, value) do { \
    struct exo_ld16_observation bad = observed; \
    bad.member = (value); \
    assert(exo_ld16_check_ownership(&plan, &bad) == EXO_LD16_UNCONFIRMED); \
} while (0)
    UNCONFIRMED(generation, 16);
    UNCONFIRMED(digest[31], 1);
    UNCONFIRMED(ram_disk_exclusive, 0);
    UNCONFIRMED(storage_dma_quiesced, 2);
    UNCONFIRMED(chainloader_inactive, 0);
    UNCONFIRMED(owned, NULL);
    UNCONFIRMED(owned_count, 5);
    UNCONFIRMED(active, NULL);
    UNCONFIRMED(active_count, 65);
#undef UNCONFIRMED
    for (size_t i = 0; i < observed.owned_count; ++i) {
        owned[i].exclusive = 0;
        assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_UNCONFIRMED);
        owned[i].exclusive = 1;
        ++owned[i].address;
        assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_UNCONFIRMED);
        --owned[i].address;
        --owned[i].bytes;
        assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_UNCONFIRMED);
        ++owned[i].bytes;
        active.end = owned[i].address + owned[i].bytes;
        active.begin = active.end - 1;
        assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_ACTIVE);
        active.begin = active.end = 0xb6200000;
        assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_RANGE);
        ++active.end;
    }
    assert(exo_ld16_check_ownership(&plan, &observed) == EXO_LD16_CAPACITY);
    puts("LD16 ownership preflight: virt banks rejected, incomplete leases rejected, Nyx capacity insufficient");
    return 0;
}
