/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "board_memory.h"
int main(void)
{
    unsigned checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    for (int soc = 0; soc <= 3; ++soc)
        for (unsigned raw = 0; raw <= 256; ++raw)
            for (unsigned effective = 0; effective <= 35; ++effective) {
                struct as_board_memory v = as_board_observe(soc, raw, effective);
                int known = soc == AS_CAP_ERISTA || soc == AS_CAP_MARIKO;
                int good = known && raw <= (soc == AS_CAP_ERISTA ? 31u : 255u) &&
                    effective <= (soc == AS_CAP_ERISTA ? 7u : 34u);
                CHECK(v.state == (good ? AS_BOARD_IDENTIFIED : known ? AS_BOARD_INVALID : AS_BOARD_UNOBSERVED));
                CHECK(v.soc == (enum as_cap_soc)soc);
                CHECK(v.raw_id == (good ? raw : 0u));
                CHECK(v.effective_id == (good ? effective : 0u));
            }
    CHECK(as_board_observe(AS_CAP_MARIKO, UINT32_MAX, 8).state == AS_BOARD_INVALID);
    CHECK(as_board_observe(AS_CAP_ERISTA, 0, UINT32_MAX).state == AS_BOARD_INVALID);
    printf("R11 board memory: %u checks PASS\n", checks);
    return 0;
}
