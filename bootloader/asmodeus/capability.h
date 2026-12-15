/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ASMODEUS_CAPABILITY_H
#define ASMODEUS_CAPABILITY_H
#include <stdint.h>
#include <stddef.h>

#define AS_CAP_MAX_POINTS 11u
enum as_cap_soc { AS_CAP_UNKNOWN, AS_CAP_ERISTA, AS_CAP_MARIKO };
enum as_cap_phase { AS_CAP_PREBOOT, AS_CAP_HANDOFF, AS_CAP_RUNTIME };
enum as_cap_state { AS_CAP_UNAVAILABLE, AS_CAP_READ_ONLY, AS_CAP_INVALID };
struct as_cap_point { uint32_t rate_khz, trained; };
struct as_cap_memory {
    enum as_cap_state state;
    size_t count;
    struct as_cap_point points[AS_CAP_MAX_POINTS];
};
typedef int (*as_cap_read_point)(void *, size_t, struct as_cap_point *);

/* Snapshot only; never an approved operating-point list. A serialized caller
 * must establish backend readiness and own the preboot read lifecycle. */
static inline struct as_cap_memory as_cap_memory_snapshot(enum as_cap_soc soc,
    enum as_cap_phase phase, int ready, int count, as_cap_read_point read, void *ctx)
{
    struct as_cap_memory result = {0};
    if (soc != AS_CAP_ERISTA || phase != AS_CAP_PREBOOT || !ready)
        return result;
    if (count == 0) return result;
    if (count < 0 || (unsigned)count > AS_CAP_MAX_POINTS || !read) {
        result.state = AS_CAP_INVALID; return result;
    }
    for (int i = 0; i < count; ++i) {
        struct as_cap_point point = {0};
        if (!read(ctx, (size_t)i, &point) || !point.rate_khz) {
            result = (struct as_cap_memory){0};
            result.state = AS_CAP_INVALID; return result;
        }
        for (int j = 0; j < i; ++j) {
            if (result.points[j].rate_khz == point.rate_khz) {
                result = (struct as_cap_memory){0};
                result.state = AS_CAP_INVALID; return result;
            }
        }
        result.points[i] = point;
    }
    result.count = (size_t)count;
    result.state = AS_CAP_READ_ONLY;
    return result;
}
#endif
