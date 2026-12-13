/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SHA256_STREAM_H
#define EXOBOOT_SHA256_STREAM_H

#include <stddef.h>
#include <stdint.h>

/* Tegra210 SE linked-list byte count is 24 bits and the BDK aligns its limit
 * down to a 128-byte SHA2 maximum block. Every non-final SHA256 piece must
 * additionally be a 64-byte SHA256 block multiple. */
#define EXO_SHA256_STREAM_MAX_CHUNK UINT32_C(0x00ffff80)
#define EXO_SHA256_STREAM_BLOCK_BYTES UINT32_C(64)

struct exo_sha256_stream_ops {
    int (*oneshot)(void *context, void *hash, const void *src, uint32_t size);
    int (*partial_start)(void *context, void *hash, const void *src,
        uint32_t size);
    int (*partial_update)(void *context, void *hash, const void *src,
        uint32_t size);
    int (*partial_end)(void *context, void *hash, uint64_t total_size,
        const void *src, uint32_t size);
    void *context;
};

static inline int exo_sha256_stream_ops_valid(
    const struct exo_sha256_stream_ops *ops)
{
    return ops && ops->oneshot && ops->partial_start &&
        ops->partial_update && ops->partial_end;
}

/* Hash one immutable contiguous span. Return 0 only after the provider has
 * synchronously finalized the digest. No piece exceeds SE_LL_MAX_SIZE;
 * start/update pieces are exactly MAX_CHUNK and therefore block aligned. */
static inline int exo_sha256_stream_memory(void *hash, const void *source,
    uint32_t total_size, const struct exo_sha256_stream_ops *ops)
{
    if (!hash || (!source && total_size) ||
        !exo_sha256_stream_ops_valid(ops))
        return 1;
    if (total_size <= EXO_SHA256_STREAM_MAX_CHUNK)
        return ops->oneshot(ops->context, hash, source, total_size);

    const uint8_t *cursor = source;
    uint32_t remaining = total_size;
    if (ops->partial_start(ops->context, hash, cursor,
        EXO_SHA256_STREAM_MAX_CHUNK))
        return 1;
    cursor += EXO_SHA256_STREAM_MAX_CHUNK;
    remaining -= EXO_SHA256_STREAM_MAX_CHUNK;

    while (remaining > EXO_SHA256_STREAM_MAX_CHUNK) {
        if (ops->partial_update(ops->context, hash, cursor,
            EXO_SHA256_STREAM_MAX_CHUNK))
            return 1;
        cursor += EXO_SHA256_STREAM_MAX_CHUNK;
        remaining -= EXO_SHA256_STREAM_MAX_CHUNK;
    }
    if (!remaining || remaining > EXO_SHA256_STREAM_MAX_CHUNK)
        return 1;
    return ops->partial_end(ops->context, hash, total_size, cursor,
        remaining);
}

_Static_assert(EXO_SHA256_STREAM_MAX_CHUNK %
    EXO_SHA256_STREAM_BLOCK_BYTES == 0,
    "streaming SHA non-final chunk is not block aligned");
_Static_assert(EXO_SHA256_STREAM_MAX_CHUNK ==
    (UINT32_C(0x00ffffff) & ~UINT32_C(0x7f)),
    "streaming SHA limit no longer matches Tegra210 SE LL policy");

#endif
