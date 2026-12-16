/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_OWNERSHIP_H
#define EXOBOOT_LINUX_DIRECT16_OWNERSHIP_H

#include "../../bdk/utils/types.h"
#include "../../bdk/memory_map.h"
#include "../../bootloader/skrillex_r228_profile13_layout.h"

/* Pure preflight of decoded LD16 ABI2 memory claims. No address is
 * dereferenced. The board must supply an independent, current observation
 * of exclusive ownership, never a copy of the requested descriptors.
 * A matching observation does not authorize launch or prove asset identity.
 * The current Nyx windows cannot fit the installer even before exclusions. */
enum {
    EXO_LD16_MAX_BANKS = 16,
    EXO_LD16_MAX_ACTIVE = 64,
    EXO_LD16_FIXED_SPANS = 4, /* runtime, native arena, kernel, initramfs */
    EXO_LD16_ALIGNMENT = SZ_2M,
    EXO_LD16_MIN_RAM = 0x60000000
};

struct exo_ld16_bank {
    uint64_t guest_base, backing_physical, bytes;
    uint32_t flags, reserved;
};

_Static_assert(sizeof(struct exo_ld16_bank) == 32, "ABI2 descriptor size");
_Static_assert((uint64_t)RAM_DISK_ADDR + RAM_DISK_SZ == SDMMC_ALT_DMA_BUFFER &&
    (uint64_t)SDMMC_ALT_DMA_BUFFER + SDMMC_ALT_DMA_BUF_SZ == NYX_STORAGE_ADDR,
    "review the Nyx ownership windows");
_Static_assert((uint64_t)PSTORE_ADDR + PSTORE_SZ == UINT64_C(0xb0200000),
    "review the fixed runtime address");

struct exo_ld16_asset {
    uint64_t address, bytes, reservation;
};

struct exo_ld16_plan {
    uint32_t generation, flags;
    uint64_t lease_generation;
    unsigned char lease_digest[32];
    struct exo_ld16_asset kernel, initramfs;
    uint64_t storage_address, storage_reservation, storage_generation;
    const struct exo_ld16_bank *banks;
    size_t bank_count;
};

struct exo_ld16_receipt {
    uint64_t address, bytes;
    unsigned exclusive;
};

struct exo_ld16_observation {
    uint64_t generation;
    unsigned char digest[32];
    unsigned ram_disk_exclusive, storage_dma_quiesced, chainloader_inactive;
    /* Fixed spans in the order above, then one receipt per bank in ABI order. */
    const struct exo_ld16_receipt *owned;
    size_t owned_count;
    /* Additional occupied physical intervals [begin, end). */
    const struct skr_r228_profile13_physical_span *active;
    size_t active_count;
};

enum exo_ld16_check {
    EXO_LD16_MATCH = 0,
    EXO_LD16_CONTRACT,
    EXO_LD16_UNALIGNED,
    EXO_LD16_RANGE,
    EXO_LD16_OVERLAP,
    EXO_LD16_RESERVED,
    EXO_LD16_UNCONFIRMED,
    EXO_LD16_ACTIVE,
    EXO_LD16_CAPACITY
};

/* Only the retired RAM disk and (for guest backing) alternate SD DMA
 * window are candidates. This excludes HOS_RSVD, Nyx, heaps, framebuffers,
 * USB buffers and any unverified high memory regardless of caller claims. */
static inline enum exo_ld16_check exo_ld16_physical_span(
    uint64_t address, uint64_t bytes, int guest,
    struct skr_r228_profile13_physical_span *span)
{
    static const struct skr_r228_profile13_physical_span reserved[] = {
        { PSTORE_ADDR, (uint64_t)PSTORE_ADDR + PSTORE_SZ },
        { NX_BIS_CACHE_ADDR, (uint64_t)NX_BIS_CACHE_ADDR + NX_BIS_CACHE_SZ },
        { NX_BIS_LOOKUP_ADDR, (uint64_t)NX_BIS_LOOKUP_ADDR + NX_BIS_LOOKUP_SZ }
    };
    if (bytes > SIZE_MAX ||
        !skr_r228_profile13_span_make(address, (size_t)bytes, span) ||
        span->begin < DRAM_START || span->end > SKR_R228_PROFILE13_PHYSICAL_END)
        return EXO_LD16_RANGE;
    if ((address | bytes) & (EXO_LD16_ALIGNMENT - 1u))
        return EXO_LD16_UNALIGNED;
    if (!(span->begin >= RAM_DISK_ADDR && span->end <= SDMMC_ALT_DMA_BUFFER) &&
        !(guest && span->begin >= SDMMC_ALT_DMA_BUFFER && span->end <= NYX_STORAGE_ADDR))
        return EXO_LD16_RESERVED;
    for (size_t i = 0; i < sizeof reserved / sizeof *reserved; ++i)
        if (skr_r228_profile13_spans_overlap(span, &reserved[i]))
            return EXO_LD16_RESERVED;
    return EXO_LD16_MATCH;
}

static inline enum exo_ld16_check exo_ld16_check_ownership(
    const struct exo_ld16_plan *plan, const struct exo_ld16_observation *observed)
{
    static const unsigned char empty[32] = {0};
    struct skr_r228_profile13_physical_span spans[EXO_LD16_FIXED_SPANS + EXO_LD16_MAX_BANKS];
    /* This first, no-storage profile has no backing-service owner. */
    if (!plan || plan->generation != 1 || plan->flags || !plan->banks ||
        !plan->bank_count || plan->bank_count > EXO_LD16_MAX_BANKS ||
        plan->storage_address || plan->storage_reservation || plan->storage_generation ||
        !plan->kernel.bytes || plan->kernel.bytes > plan->kernel.reservation ||
        !plan->initramfs.bytes || plan->initramfs.bytes > plan->initramfs.reservation)
        return EXO_LD16_CONTRACT;

    const struct exo_ld16_asset fixed[EXO_LD16_FIXED_SPANS] = {
        { PSTORE_ADDR + PSTORE_SZ, SZ_2M, SZ_2M },
        { PSTORE_ADDR + PSTORE_SZ + SZ_2M, SZ_8M, SZ_8M },
        plan->kernel, plan->initramfs
    };
    const size_t count = EXO_LD16_FIXED_SPANS + plan->bank_count;
    uint64_t previous_end = 0, total = 0;
    for (size_t i = 0; i < count; ++i) {
        uint64_t address, bytes;
        if (i < EXO_LD16_FIXED_SPANS) {
            address = fixed[i].address;
            bytes = fixed[i].reservation;
        } else {
            const struct exo_ld16_bank *bank = &plan->banks[i - EXO_LD16_FIXED_SPANS];
            if (bank->flags || bank->reserved || !bank->bytes ||
                (!previous_end && bank->guest_base))
                return EXO_LD16_CONTRACT;
            if (bank->guest_base & (EXO_LD16_ALIGNMENT - 1u))
                return EXO_LD16_UNALIGNED;
            if (bank->bytes > UINT64_MAX - bank->guest_base ||
                bank->guest_base + bank->bytes > UINT64_C(0xe0000000))
                return EXO_LD16_RANGE;
            if (previous_end && bank->guest_base < previous_end + EXO_LD16_ALIGNMENT)
                return EXO_LD16_OVERLAP;
            previous_end = bank->guest_base + bank->bytes;
            total += bank->bytes; /* Ordered disjoint banks below the guest policy limit. */
            address = bank->backing_physical;
            bytes = bank->bytes;
        }
        enum exo_ld16_check result = exo_ld16_physical_span(
            address, bytes, i >= EXO_LD16_FIXED_SPANS, &spans[i]);
        if (result != EXO_LD16_MATCH)
            return result;
        for (size_t j = 0; j < i; ++j)
            if (skr_r228_profile13_spans_overlap(&spans[i], &spans[j]))
                return EXO_LD16_OVERLAP;
    }

    if (!observed || !plan->lease_generation ||
        observed->generation != plan->lease_generation ||
        skr_r228_profile13_digest_matches(plan->lease_digest, empty) ||
        !skr_r228_profile13_digest_matches(plan->lease_digest, observed->digest) ||
        observed->ram_disk_exclusive != 1 || observed->storage_dma_quiesced != 1 ||
        observed->chainloader_inactive != 1 || !observed->owned ||
        observed->owned_count != count || observed->active_count > EXO_LD16_MAX_ACTIVE ||
        (observed->active_count && !observed->active))
        return EXO_LD16_UNCONFIRMED;
    for (size_t i = 0; i < count; ++i) {
        const struct exo_ld16_receipt *receipt = &observed->owned[i];
        if (receipt->exclusive != 1 || receipt->address != spans[i].begin ||
            receipt->bytes != spans[i].end - spans[i].begin)
            return EXO_LD16_UNCONFIRMED;
    }
    for (size_t i = 0; i < observed->active_count; ++i) {
        const struct skr_r228_profile13_physical_span *active = &observed->active[i];
        if (active->begin >= active->end)
            return EXO_LD16_RANGE;
        for (size_t j = 0; j < count; ++j)
            if (skr_r228_profile13_spans_overlap(active, &spans[j]))
                return EXO_LD16_ACTIVE;
    }
    return total < EXO_LD16_MIN_RAM ? EXO_LD16_CAPACITY : EXO_LD16_MATCH;
}

#endif
