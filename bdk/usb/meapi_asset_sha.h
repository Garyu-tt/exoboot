/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_ASSET_SHA_H
#define EXO_MEAPI_ASSET_SHA_H
#include <sec/se.h>
#include "../../exoboot/core/sha256_stream.h"

_Static_assert(EXO_SHA256_STREAM_MAX_CHUNK == SE_LL_MAX_SIZE,
    "SHA stream limit diverged from Tegra210 SE");

static int _asset_sha_oneshot(void *context, void *hash, const void *source,
    uint32_t size)
{
    (void)context;
    return se_sha_hash_256_oneshot(hash, source, (u32)size);
}

static int _asset_sha_start(void *context, void *hash, const void *source,
    uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_start(hash, source, (u32)size, true);
}

static int _asset_sha_update(void *context, void *hash, const void *source,
    uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_update(hash, source, (u32)size, true);
}

static int _asset_sha_end(void *context, void *hash, uint64_t total_size,
    const void *source, uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_end(hash, (u64)total_size, source,
        (u32)size, true);
}

static const struct exo_sha256_stream_ops asset_sha_ops = {
    _asset_sha_oneshot, _asset_sha_start, _asset_sha_update,
    _asset_sha_end, NULL
};

#endif
