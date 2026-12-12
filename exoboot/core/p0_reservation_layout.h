/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_RESERVATION_LAYOUT_H
#define EXOBOOT_P0_RESERVATION_LAYOUT_H
#include <stdint.h>

struct exo_p0_span {
    uint64_t base, length;
};

struct exo_p0_requirements {
    uint64_t executable_bytes, workspace_bytes, stack_bytes;
};

struct exo_p0_reservation_layout {
    struct exo_p0_span executable, workspace, guard, stack;
};

static inline int exo_p0_layout_take(struct exo_p0_span *out, uint64_t *cursor,
                                     uint64_t end, uint64_t bytes, uint64_t mask)
{
    if (!bytes || bytes > UINT64_MAX - mask)
        return 0;
    uint64_t length = (bytes + mask) & ~mask;
    if (length > end - *cursor)
        return 0;
    *out = (struct exo_p0_span){*cursor, length};
    *cursor += length;
    return 1;
}

/* Geometry only: the platform supplies an already-owned, page-aligned span,
 * the mapping granule, and independently justified size requirements. Output
 * is unchanged on refusal. No physical address selection, lease, mapping,
 * W^X transition, cache operation, or authority to run/release resources.
 * The guard below the downward-growing stack must be left unmapped later.
 * Workspace bytes include any writable result storage required by the caller. */
static inline int exo_p0_plan_reservation(struct exo_p0_span owned, uint64_t granule,
    struct exo_p0_requirements required, struct exo_p0_reservation_layout *out)
{
    if (!out || !granule || (granule & (granule - 1)) || !owned.length ||
        owned.length > UINT64_MAX - owned.base)
        return 0;
    uint64_t mask = granule - 1;
    if ((owned.base & mask) || (owned.length & mask))
        return 0;

    uint64_t cursor = owned.base;
    uint64_t end = owned.base + owned.length;
    struct exo_p0_reservation_layout staged;
    if (!exo_p0_layout_take(&staged.executable, &cursor, end, required.executable_bytes, mask) ||
        !exo_p0_layout_take(&staged.workspace, &cursor, end, required.workspace_bytes, mask) ||
        !exo_p0_layout_take(&staged.guard, &cursor, end, granule, mask) ||
        !exo_p0_layout_take(&staged.stack, &cursor, end, required.stack_bytes, mask))
        return 0;
    *out = staged;
    return 1;
}
#endif
