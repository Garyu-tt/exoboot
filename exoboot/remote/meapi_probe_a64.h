/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_PROBE_A64_H
#define MEAPI_PROBE_A64_H
#include <stdint.h>
/* Trusted preboot caller supplies an already reserved, ordered,
 * non-cacheable mapping, a private stack, and a monotonic clock.
 * No physical address is embedded. This is a callable test, not a reset
 * vector or a replacement for BPMP firmware. */
struct meapi_probe_report {
    uint32_t phase, completed, pause_delta, error;
};
int meapi_a64_probe(volatile uint32_t *mailbox, uint32_t generation,
                    uint32_t (*clock_ms)(void *), void *clock_ctx,
                    struct meapi_probe_report *out);
#endif
