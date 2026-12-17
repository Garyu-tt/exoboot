/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_REMOTE_LINUX_DIRECT16_H
#define EXOBOOT_REMOTE_LINUX_DIRECT16_H

#include "../core/linux_direct16_ownership.h"
#include "linux_direct14.h" /* Exoboot's little-endian word CRC32C */

/* LD16 ABI2, no storage service. A fresh 4 KiB page contains a 48-word
 * request at word 160 followed by sixteen 8-word bank slots. All integers
 * are little endian, the lease digest is an opaque sequence of octets.
 * The STOP address is request metadata. The STOP word itself stays zero. */
enum {
    EXO_LD16_PAGE_BYTES = 4096,
    EXO_LD16_INPUT_WORD = 160,
    EXO_LD16_HEADER_WORDS = 48,
    EXO_LD16_BANK_WORDS = 8,
    EXO_LD16_INPUT_WORDS = EXO_LD16_HEADER_WORDS + EXO_LD16_MAX_BANKS * EXO_LD16_BANK_WORDS,
    EXO_LD16_STOP_WORD = 368
};

static inline void exo_ld16_word_pair(uint32_t *pair, uint64_t value)
{
    pair[0] = (uint32_t)value;
    pair[1] = (uint32_t)(value >> 32);
}

/* Compare full reservations, including slack. Physical addresses here are
 * 64-bit wire values, even on a 32-bit producer. Never map them as pointers. */
static inline enum exo_ld16_check exo_ld16_reservation(
    struct skr_r228_profile13_physical_span *ranges, size_t index,
    uint64_t base, uint64_t size)
{
    if (!base || !size || size > UINT64_MAX - base)
        return EXO_LD16_RANGE;
    if ((base | size) & (EXO_LD16_ALIGNMENT - 1u))
        return EXO_LD16_UNALIGNED;
    ranges[index].begin = base;
    ranges[index].end = base + size;
    for (size_t i = 0; i < index; ++i)
        if (skr_r228_profile13_spans_overlap(ranges + i, ranges + index))
            return EXO_LD16_OVERLAP;
    return EXO_LD16_MATCH;
}

/* Scratch is private to the encoder or completion checker. Use the words
 * only on success. No pointers from the returned page are trusted. */
static inline enum exo_ld16_check exo_ld16_build_request(
    const struct exo_ld16_plan *plan, uint32_t request[EXO_LD16_INPUT_WORDS])
{
    static const unsigned char empty_digest[32] = {0};
    if (!request || !plan || plan->generation != 1 ||
        plan->flags || plan->storage_address || plan->storage_reservation ||
        plan->storage_generation || !plan->banks || !plan->bank_count ||
        plan->bank_count > EXO_LD16_MAX_BANKS)
        return EXO_LD16_CONTRACT;
    if (!plan->lease_generation ||
        skr_r228_profile13_digest_matches(plan->lease_digest, empty_digest))
        return EXO_LD16_UNCONFIRMED;

    /* Offsets below are relative to the start of the immutable request. */
    for (size_t i = 0; i < EXO_LD16_INPUT_WORDS; ++i) request[i] = 0;
    request[0] = UINT32_C(0x3631444c);
    request[1] = 2;
    request[2] = EXO_LD16_HEADER_WORDS;
    request[3] = 16;
    request[4] = plan->generation;
    request[6] = (uint32_t)plan->bank_count;
    request[7] = EXO_LD16_BANK_WORDS;
    exo_ld16_word_pair(request + 14, plan->lease_generation);
    for (unsigned i = 0; i < sizeof plan->lease_digest; ++i)
        request[16 + i / 4] |= (uint32_t)plan->lease_digest[i] << (8 * (i % 4));

    /* The 2 MiB runtime and adjacent 8 MiB Fixed128 arena form one span. */
    const uint64_t runtime = PSTORE_ADDR + PSTORE_SZ;
    struct skr_r228_profile13_physical_span ranges[3 + EXO_LD16_MAX_BANKS];
    ranges[0].begin = runtime;
    ranges[0].end = runtime + SZ_2M + SZ_8M;
    const struct exo_ld16_asset *assets[] = { &plan->kernel, &plan->initramfs };
    for (unsigned i = 0; i < 2; ++i) {
        const struct exo_ld16_asset *a = assets[i];
        if (!a->bytes || a->bytes > a->reservation)
            return EXO_LD16_CONTRACT;
        enum exo_ld16_check check = exo_ld16_reservation(
            ranges, 1 + i, a->address, a->reservation);
        if (check != EXO_LD16_MATCH)
            return check;
        uint32_t *slot = request + 24 + 6 * i;
        exo_ld16_word_pair(slot, a->address);
        exo_ld16_word_pair(slot + 2, a->bytes);
        exo_ld16_word_pair(slot + 4, a->reservation);
    }
    exo_ld16_word_pair(request + 42, runtime + SZ_4K + 4 * EXO_LD16_STOP_WORD);
    request[44] = UINT32_C(0x504f5453);

    uint64_t total = 0, end = 0;
    uint32_t *table = request + EXO_LD16_HEADER_WORDS;
    for (size_t i = 0; i < plan->bank_count; ++i) {
        const struct exo_ld16_bank *b = plan->banks + i;
        if (b->flags || b->reserved || (!i && b->guest_base))
            return EXO_LD16_CONTRACT;
        if (b->guest_base & (EXO_LD16_ALIGNMENT - 1u))
            return EXO_LD16_UNALIGNED;
        if (i && b->guest_base < end + EXO_LD16_ALIGNMENT)
            return EXO_LD16_OVERLAP;
        if (b->guest_base > UINT64_C(0xe0000000) ||
            b->bytes > UINT64_C(0xe0000000) - b->guest_base)
            return EXO_LD16_RANGE;
        enum exo_ld16_check check = exo_ld16_reservation(
            ranges, 3 + i, b->backing_physical, b->bytes);
        if (check != EXO_LD16_MATCH)
            return check;
        end = b->guest_base + b->bytes;
        total += b->bytes;
        uint32_t *slot = table + EXO_LD16_BANK_WORDS * i;
        exo_ld16_word_pair(slot, b->guest_base);
        exo_ld16_word_pair(slot + 2, b->backing_physical);
        exo_ld16_word_pair(slot + 4, b->bytes);
    }
    if (total < EXO_LD16_MIN_RAM)
        return EXO_LD16_CAPACITY;
    exo_ld16_word_pair(request + 8, total);
    exo_ld16_word_pair(request + 10, end);
    /* CRC of active banks, then the entire request including unused slots
     * with the second CRC field still zero. */
    request[12] = linux_direct14_crc32c(table, plan->bank_count * EXO_LD16_BANK_WORDS);
    request[13] = linux_direct14_crc32c(request, EXO_LD16_INPUT_WORDS);
    return EXO_LD16_MATCH;
}

/* Serialize into caller-owned scratch memory only. MATCH means encodable.
 * Asset identity, independent board ownership and power admission remain
 * separate checks. No output byte changes on failure. */
static inline enum exo_ld16_check exo_ld16_encode_inputs(
    const struct exo_ld16_plan *plan, uint8_t *page, size_t size)
{
    if (!page || size != EXO_LD16_PAGE_BYTES) return EXO_LD16_CONTRACT;
    uint32_t request[EXO_LD16_INPUT_WORDS];
    enum exo_ld16_check result = exo_ld16_build_request(plan, request);
    if (result != EXO_LD16_MATCH) return result;
    for (size_t i = 0; i < size; ++i)
        page[i] = 0;
    for (size_t i = 0; i < EXO_LD16_INPUT_WORDS; ++i)
        for (unsigned j = 0; j < 4; ++j)
            page[4 * (EXO_LD16_INPUT_WORD + i) + j] = (uint8_t)(request[i] >> (8 * j));
    return EXO_LD16_MATCH;
}

#endif
