/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_REMOTE_LINUX_DIRECT16_LEASE_WIRE_H
#define EXOBOOT_REMOTE_LINUX_DIRECT16_LEASE_WIRE_H

#include "../core/linux_direct16_pool.h"
#include "linux_direct16_wire.h"
#include "linux_direct16_completion.h" /* reservation and L2 window checks */

/* L16G describes a stable snapshot supplied by the independent owner.
 * Neither an ABI2 request nor a mailbox is an input. MATCH means encodable
 * only. This code never acquires, maps or reads any described range. */
struct exo_ld16_lease_source {
    uint64_t generation, dram_end;
    uint8_t digest[32], kernel_sha256[32], initramfs_sha256[32];
    struct skr_r228_profile13_physical_span runtime, arena;
    struct exo_ld16_asset kernel, initramfs;
    const struct exo_ld16_pool_layout *layout;
};

enum {
    EXO_LD16_LEASE_BYTES = 1024, EXO_LD16_LEASE_SPANS = 160,
    EXO_LD16_LEASE_GPAS = 640, EXO_LD16_LEASE_CRC = 1020
};
_Static_assert(EXO_LD16_FIXED_SPANS == 4 && EXO_LD16_MAX_BANKS == 16 &&
    EXO_LD16_LEASE_SPANS + 24 * (EXO_LD16_FIXED_SPANS + EXO_LD16_MAX_BANKS)
        == EXO_LD16_LEASE_GPAS, "L16G v1 slot layout");

static inline void exo_ld16_lease_put64(uint8_t *p, uint64_t value)
{
    exo_cmd_put(p, (uint32_t)value);
    exo_cmd_put(p + 4, (uint32_t)(value >> 32));
}

/* The caller serializes access to both inputs and supplies private output
 * scratch. No byte of the destination changes on rejection. */
static inline enum exo_ld16_check exo_ld16_encode_lease(
    const struct exo_ld16_lease_source *src, uint8_t *out, size_t size)
{
    static const uint8_t empty[32] = {0};
    if (!src || !out || size != EXO_LD16_LEASE_BYTES || !src->layout ||
        !src->layout->bank_count || src->layout->bank_count > EXO_LD16_MAX_BANKS)
        return EXO_LD16_CONTRACT;
    if (!src->generation || skr_r228_profile13_digest_matches(src->digest, empty) ||
        skr_r228_profile13_digest_matches(src->kernel_sha256, empty) ||
        skr_r228_profile13_digest_matches(src->initramfs_sha256, empty))
        return EXO_LD16_UNCONFIRMED;
    if (src->dram_end != DRAM_START + UINT64_C(4) * SZ_1G &&
        src->dram_end != DRAM_START + UINT64_C(8) * SZ_1G)
        return EXO_LD16_RANGE;
    const uint64_t runtime = PSTORE_ADDR + PSTORE_SZ;
    if (src->runtime.begin != runtime || src->runtime.end != runtime + SZ_2M ||
        src->arena.begin != src->runtime.end || src->arena.end != runtime + SZ_2M + SZ_8M)
        return EXO_LD16_RANGE;

    const struct exo_ld16_asset fixed[] = {
        {src->runtime.begin, SZ_2M, SZ_2M}, {src->arena.begin, SZ_8M, SZ_8M},
        src->kernel, src->initramfs
    };
    struct skr_r228_profile13_physical_span ranges[EXO_LD16_FIXED_SPANS + EXO_LD16_MAX_BANKS];
    uint16_t windows[4];
    unsigned window_count = 0;
    const size_t count = EXO_LD16_FIXED_SPANS + src->layout->bank_count;
    uint64_t total = 0, previous_end = 0;
    uint8_t record[EXO_LD16_LEASE_BYTES] = {0};
    for (size_t i = 0; i < count; ++i) {
        uint64_t base, bytes;
        if (i < EXO_LD16_FIXED_SPANS) {
            base = fixed[i].address;
            bytes = fixed[i].reservation;
            if (!fixed[i].bytes || fixed[i].bytes > bytes) return EXO_LD16_CONTRACT;
            enum exo_ld16_check rc = exo_ld16_physical_span(base, bytes, 0, ranges + i);
            if (rc != EXO_LD16_MATCH) return rc;
        } else {
            const size_t index = i - EXO_LD16_FIXED_SPANS;
            const struct exo_ld16_bank *bank = &src->layout->banks[index];
            const uint64_t guest = bank->guest_base;
            base = bank->backing_physical;
            bytes = bank->bytes;
            if (bank->flags || bank->reserved || (!index && guest)) return EXO_LD16_CONTRACT;
            if (guest & (EXO_LD16_ALIGNMENT - 1u)) return EXO_LD16_UNALIGNED;
            if (index && guest < previous_end + EXO_LD16_ALIGNMENT) return EXO_LD16_OVERLAP;
            if (guest >= UINT64_C(0xe0000000) || bytes > UINT64_C(0xe0000000) - guest ||
                base < SKR_R228_PROFILE13_PHYSICAL_END || base >= src->dram_end ||
                bytes > src->dram_end - base)
                return EXO_LD16_RANGE;
            previous_end = guest + bytes;
            total += bytes; /* Ordered guest ranges bound the sum. */
            exo_ld16_lease_put64(record + EXO_LD16_LEASE_GPAS + 8 * index, guest);
        }
        enum exo_ld16_check rc = exo_ld16_reservation(ranges, i, base, bytes);
        if (rc != EXO_LD16_MATCH) return rc;
        if (!exo_ld16_add_windows(windows, &window_count, base, ranges[i].end))
            return EXO_LD16_CAPACITY;
        uint8_t *slot = record + EXO_LD16_LEASE_SPANS + 24 * i;
        exo_ld16_lease_put64(slot, base);
        exo_ld16_lease_put64(slot + 8, bytes);
        exo_cmd_put(slot + 16, i < 2); /* Only the runtime and Fixed128 arena execute. */
    }
    if (total < EXO_LD16_MIN_RAM) return EXO_LD16_CAPACITY;
    exo_cmd_put(record, UINT32_C(0x4736314c));
    exo_cmd_put(record + 4, 1);
    exo_cmd_put(record + 8, EXO_LD16_LEASE_BYTES);
    exo_cmd_put(record + 12, (uint32_t)count);
    exo_ld16_lease_put64(record + 16, src->generation);
    memcpy(record + 24, src->digest, 32);
    exo_ld16_lease_put64(record + 56, src->kernel.bytes);
    exo_ld16_lease_put64(record + 64, src->initramfs.bytes);
    memcpy(record + 72, src->kernel_sha256, 32);
    memcpy(record + 104, src->initramfs_sha256, 32);
    exo_cmd_put(record + EXO_LD16_LEASE_CRC, exo_ld16_crc_bytes(record, EXO_LD16_LEASE_CRC));
    memcpy(out, record, sizeof record);
    return EXO_LD16_MATCH;
}

#endif
