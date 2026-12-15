/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "minerva_reader.h"
static unsigned chip, calls;
static int count, absent;
static emc_table_t table[2] = {{800000, 1}, {1600000, 0}};
unsigned hw_get_chip_id(void) { ++calls; return chip; }
emc_table_t *minerva_get_mtc_table(void) { ++calls; return absent ? NULL : table; }
int minerva_get_mtc_table_entries(void) { ++calls; return count; }
int main(void)
{
    unsigned checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    for (chip = 0; chip < 4; ++chip)
        for (int phase = 0; phase <= 3; ++phase)
            for (int ready = 0; ready <= 1; ++ready) {
                calls = 0; count = 2; absent = 0;
                struct as_cap_memory r = as_minerva_read(phase, ready);
                int active = phase == AS_CAP_PREBOOT && ready;
                int supported = active && chip == GP_HIDREV_MAJOR_T210;
                CHECK(calls == (unsigned)(supported ? 3 : active ? 1 : 0));
                CHECK(r.state == (supported ? AS_CAP_READ_ONLY : AS_CAP_UNAVAILABLE));
                CHECK(r.count == (supported ? 2u : 0u));
                if (supported) CHECK(r.points[0].rate_khz == 800000 && r.points[1].trained == 0);
            }
    chip = GP_HIDREV_MAJOR_T210; absent = 1; count = 2;
    CHECK(as_minerva_read(AS_CAP_PREBOOT,1).state == AS_CAP_INVALID);
    absent = 0; count = 12;
    CHECK(as_minerva_read(AS_CAP_PREBOOT,1).state == AS_CAP_INVALID);
    count = 0;
    CHECK(as_minerva_read(AS_CAP_PREBOOT,1).state == AS_CAP_UNAVAILABLE);
    printf("ASMODEUS native adapter mock: %u checks PASS\n", checks);
    return 0;
}
