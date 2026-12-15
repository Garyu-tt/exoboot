/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ASMODEUS_STARTUP_MEMORY_H
#define ASMODEUS_STARTUP_MEMORY_H
#include "capability.h"

enum as_startup_state {
    AS_STARTUP_NOT_CAPTURED, AS_STARTUP_INIT_FAILED, AS_STARTUP_UNSUPPORTED,
    AS_STARTUP_EMPTY, AS_STARTUP_INVALID, AS_STARTUP_OBSERVED
};
struct as_startup_memory {
    enum as_startup_state state;
    enum as_cap_soc soc;
    struct as_cap_memory table;
};
typedef struct as_cap_memory (*as_startup_reader)(void *ctx);

/* A single call by the serialized native boot owner. No retained pointer,
 * no sampling after handoff, and no authority to apply observed frequencies. */
static inline struct as_startup_memory as_startup_capture(enum as_cap_soc soc,
    int init_status, as_startup_reader reader, void *ctx)
{
    struct as_startup_memory v = {0};
    v.soc = soc;
    if (init_status != 0) { v.state = AS_STARTUP_INIT_FAILED; return v; }
    if (soc != AS_CAP_ERISTA) { v.state = AS_STARTUP_UNSUPPORTED; return v; }
    if (!reader) { v.state = AS_STARTUP_INVALID; return v; }
    struct as_cap_memory table = reader(ctx);
    if (table.state == AS_CAP_UNAVAILABLE && !table.count) {
        v.state = AS_STARTUP_EMPTY; return v;
    }
    if (table.state != AS_CAP_READ_ONLY || !table.count || table.count > AS_CAP_MAX_POINTS) {
        v.state = AS_STARTUP_INVALID; return v;
    }
    for (size_t i = 0; i < table.count; ++i) {
        if (!table.points[i].rate_khz) { v.state = AS_STARTUP_INVALID; return v; }
        for (size_t j = 0; j < i; ++j)
            if (table.points[i].rate_khz == table.points[j].rate_khz) {
                v.state = AS_STARTUP_INVALID; return v;
            }
    }
    v.table.state = AS_CAP_READ_ONLY;
    v.table.count = table.count;
    for (size_t i = 0; i < table.count; ++i) v.table.points[i] = table.points[i];
    v.state = AS_STARTUP_OBSERVED;
    return v;
}
#endif
