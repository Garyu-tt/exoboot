/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ASMODEUS_MEMORY_PROFILE_H
#define ASMODEUS_MEMORY_PROFILE_H
#include <stdint.h>
#include <stddef.h>

/* R02: offline representation only. Values are opaque legacy settings,
 * not hardware register values. Presence is independent of zero. */
enum as_soc { AS_ERISTA = 1, AS_MARIKO = 2 };
struct as_board { enum as_soc soc; uint32_t dram_id; uint32_t layout_id; };
struct as_field { uint32_t value; uint8_t present; };
struct as_boot_memory {
    struct as_board board;
    struct as_field core[8], primary[23], secondary[18];
};
struct as_emc_key { uint32_t rate_khz; uint32_t balance; };
struct as_emc_record {
    struct as_board board;
    struct as_emc_key key;
    struct as_field vddq, vdd2;
    /* Actual Magician timing schema is not verified yet. */
};
enum as_lookup { AS_FOUND, AS_MISSING, AS_AMBIGUOUS, AS_INVALID };
static inline int as_board_valid(struct as_board b)
{
    return (b.soc == AS_ERISTA || b.soc == AS_MARIKO) && b.layout_id != 0;
}
static inline int as_board_equal(struct as_board a, struct as_board b)
{
    return a.soc == b.soc && a.dram_id == b.dram_id && a.layout_id == b.layout_id;
}
static inline enum as_lookup as_emc_find(const struct as_emc_record *rows,
    size_t count, struct as_board board, struct as_emc_key key, size_t *index)
{
    if (!index) return AS_INVALID;
    *index = SIZE_MAX;
    if ((!rows && count) || !as_board_valid(board) || !key.rate_khz)
        return AS_INVALID;
    size_t hit = SIZE_MAX;
    for (size_t i = 0; i < count; ++i) {
        if (!as_board_valid(rows[i].board) || !rows[i].key.rate_khz ||
            rows[i].vddq.present > 1 || rows[i].vdd2.present > 1)
            return AS_INVALID;
        if (!as_board_equal(rows[i].board, board) ||
            rows[i].key.rate_khz != key.rate_khz || rows[i].key.balance != key.balance)
            continue;
        if (hit != SIZE_MAX) return AS_AMBIGUOUS;
        hit = i;
    }
    if (hit == SIZE_MAX) return AS_MISSING;
    *index = hit;
    return AS_FOUND;
}
#endif
