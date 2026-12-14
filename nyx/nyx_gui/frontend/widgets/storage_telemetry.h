/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_STORAGE_TELEMETRY_H
#define EXO_STORAGE_TELEMETRY_H
#include <stdint.h>

/* 512-byte logical sectors, actual elapsed time, no synthetic I/O.
 * A stale interval or reset of the cumulative counter is unavailable. */
#define EXO_STORAGE_RATE_NA UINT32_MAX
static inline uint32_t exo_storage_rate(uint64_t prev, uint64_t now, uint32_t elapsed_ms)
{
    if (elapsed_ms < 1000u || elapsed_ms > 10000u || now < prev)
        return EXO_STORAGE_RATE_NA;
    uint64_t delta = now - prev;
    if (delta > UINT64_MAX / 500u)
        return EXO_STORAGE_RATE_NA;
    uint64_t rate = delta * 500u / elapsed_ms;
    return rate >= UINT32_MAX ? EXO_STORAGE_RATE_NA : (uint32_t)rate;
}

#endif
