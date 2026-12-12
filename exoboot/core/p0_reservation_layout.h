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
/* Plan a linked diagnostic's two file-backed spans inside an already-owned
 * window. The caller supplies the page granule and RO offset from a trusted
 * link description. Neither the gap nor the stack guard is mapped by this
 * helper. This is geometry only: no ownership, mappings or permission changes. */
struct exo_p0_linked_requirements {
    uint64_t executable_bytes, readonly_offset, readonly_bytes;
    uint64_t workspace_bytes, stack_bytes;
};

struct exo_p0_linked_layout {
    struct exo_p0_span executable, image_gap, readonly, workspace, guard, stack;
};

static inline int exo_p0_plan_linked_reservation(struct exo_p0_span owned,
    uint64_t granule, struct exo_p0_linked_requirements need,
    struct exo_p0_linked_layout *out)
{
    if (!out || !granule || (granule & (granule - 1)) || !owned.length ||
        owned.length > UINT64_MAX - owned.base)
        return 0;
    const uint64_t mask = granule - 1;
    if ((owned.base & mask) || (owned.length & mask) ||
        (need.readonly_offset & mask) || need.readonly_offset >= owned.length)
        return 0;

    uint64_t cursor = owned.base;
    const uint64_t end = owned.base + owned.length;
    const uint64_t ro = owned.base + need.readonly_offset;
    struct exo_p0_linked_layout staged;
    if (!exo_p0_layout_take(&staged.executable, &cursor, end, need.executable_bytes, mask) ||
        cursor > ro)
        return 0;
    staged.image_gap = (struct exo_p0_span){cursor, ro - cursor};
    cursor = ro;
    if (!exo_p0_layout_take(&staged.readonly, &cursor, end, need.readonly_bytes, mask) ||
        !exo_p0_layout_take(&staged.workspace, &cursor, end, need.workspace_bytes, mask) ||
        !exo_p0_layout_take(&staged.guard, &cursor, end, granule, mask) ||
        !exo_p0_layout_take(&staged.stack, &cursor, end, need.stack_bytes, mask))
        return 0;
    *out = staged;
    return 1;
}

/* Geometry of one declared fixed-address segment in an already-owned
 * window. This narrow profile is page-aligned and never permits relocation.
 * Checking the declaration does not observe a mapping, copy or zero-fill. */
struct exo_p0_fixed_load_claim {
    uint64_t linked_address, file_bytes, memory_bytes;
    struct exo_p0_span mapping, zero_tail;
};

static inline int exo_p0_check_fixed_load_claim(struct exo_p0_span owned, uint64_t granule,
    struct exo_p0_fixed_load_claim claim)
{
    if (!granule || (granule & (granule - 1)) || !owned.length ||
        owned.length > UINT64_MAX - owned.base || !claim.memory_bytes ||
        claim.file_bytes > claim.memory_bytes)
        return 0;
    const uint64_t mask = granule - 1;
    if ((owned.base & mask) || (owned.length & mask) ||
        (claim.linked_address & mask) || claim.mapping.base != claim.linked_address ||
        claim.linked_address < owned.base || claim.memory_bytes > UINT64_MAX - mask)
        return 0;
    const uint64_t offset = claim.linked_address - owned.base;
    const uint64_t rounded = (claim.memory_bytes + mask) & ~mask;
    if (offset > owned.length || rounded > owned.length - offset ||
        claim.mapping.length != rounded)
        return 0;

    /* No tail is represented by an empty span at zero. A memory-only
     * segment has a tail covering its entire unrounded memory extent. */
    if (claim.file_bytes == claim.memory_bytes)
        return claim.zero_tail.base == 0 && claim.zero_tail.length == 0;
    return claim.zero_tail.base == claim.linked_address + claim.file_bytes &&
           claim.zero_tail.length == claim.memory_bytes - claim.file_bytes;
}

/* Declaration for one fixed A57 image with RX followed by RO. These roles
 * are expected permissions, not observations of actual page-table entries. */
struct exo_p0_fixed_image_claim {
    struct exo_p0_fixed_load_claim executable, readonly;
    uint64_t linked_entry;
};

static inline int exo_p0_check_fixed_image_claim(struct exo_p0_span owned, uint64_t granule,
    struct exo_p0_fixed_image_claim image)
{
    const struct exo_p0_fixed_load_claim rx = image.executable;
    const struct exo_p0_fixed_load_claim ro = image.readonly;
    if (!exo_p0_check_fixed_load_claim(owned,granule,rx) ||
        !exo_p0_check_fixed_load_claim(owned,granule,ro))
        return 0;
    if (ro.mapping.base < rx.mapping.base + rx.mapping.length ||
        rx.file_bytes < 4 || (image.linked_entry & 3) ||
        image.linked_entry < rx.linked_address)
        return 0;
    /* The complete first A64 instruction must be file-backed, not padding
     * or a zero-initialized tail. No instruction bytes are read or authorized. */
    return image.linked_entry - rx.linked_address <= rx.file_bytes - 4;
}

/* Split a single already-mapped RW span for a platform witness call. Each
 * allocation has its own ABI alignment. The span holds no executable data
 * and this helper grants neither a mapping nor ownership. */
struct exo_p0_rw_request {
    uint64_t bytes, alignment;
};

struct exo_p0_call_storage {
    struct exo_p0_span workspace, receipt, context;
};

static inline int exo_p0_take_call_storage(struct exo_p0_span *out,
    uint64_t *cursor, uint64_t end, struct exo_p0_rw_request need)
{
    if (!need.bytes || !need.alignment || (need.alignment & (need.alignment - 1)))
        return 0;
    const uint64_t mask = need.alignment - 1;
    const uint64_t padding = (UINT64_C(0) - *cursor) & mask;
    if (*cursor > end || padding > end - *cursor || need.bytes > end - *cursor - padding)
        return 0;
    *out = (struct exo_p0_span){*cursor + padding, need.bytes};
    *cursor = out->base + out->length;
    return 1;
}

/* Pure geometry. The caller owns and synchronizes the input RW span; every
 * component is required. Failure leaves the output unchanged. */
static inline int exo_p0_plan_call_storage(struct exo_p0_span owned,
    struct exo_p0_rw_request workspace, struct exo_p0_rw_request receipt,
    struct exo_p0_rw_request context, struct exo_p0_call_storage *out)
{
    if (!out || !owned.length || owned.length > UINT64_MAX - owned.base)
        return 0;
    uint64_t cursor = owned.base;
    const uint64_t end = owned.base + owned.length;
    struct exo_p0_call_storage staged;
    if (!exo_p0_take_call_storage(&staged.workspace, &cursor, end, workspace) ||
        !exo_p0_take_call_storage(&staged.receipt, &cursor, end, receipt) ||
        !exo_p0_take_call_storage(&staged.context, &cursor, end, context))
        return 0;
    *out = staged;
    return 1;
}

#endif
