/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ASMODEUS_BOARD_MEMORY_H
#define ASMODEUS_BOARD_MEMORY_H
#include <stdint.h>
#include "capability.h"

enum as_board_state { AS_BOARD_UNOBSERVED, AS_BOARD_INVALID, AS_BOARD_IDENTIFIED };
struct as_board_memory {
    enum as_board_state state;
    enum as_cap_soc soc;
    uint32_t raw_id, effective_id;
};
/* IDs describe the native BDK selection, not a validated DRAM part or OPP.
 * Effective ID may differ from fuse ID due to native fallback/override. */
static inline struct as_board_memory as_board_observe(enum as_cap_soc soc,
    uint32_t raw, uint32_t effective)
{
    struct as_board_memory v = {0};
    v.soc = soc;
    if (soc != AS_CAP_ERISTA && soc != AS_CAP_MARIKO) return v;
    if (raw > (soc == AS_CAP_ERISTA ? 31u : 255u) ||
        effective > (soc == AS_CAP_ERISTA ? 7u : 34u)) {
        v.state = AS_BOARD_INVALID;
        return v;
    }
    v.state = AS_BOARD_IDENTIFIED;
    v.raw_id = raw;
    v.effective_id = effective;
    return v;
}
#endif
