/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "memory_profile.h"
int main(void)
{
    struct as_board b = {AS_ERISTA, 0, 1};
    struct as_emc_record r[3] = {
        { {AS_ERISTA, 0, 1}, {1600000, 0}, {0, 1}, {0, 0} },
        { {AS_MARIKO, 0, 1}, {1600000, 0}, {0, 0}, {0, 0} },
        { {AS_ERISTA, 0, 1}, {1600000, 1}, {0, 0}, {0, 0} }
    };
    unsigned checks = 0;
    size_t out;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    for (unsigned soc = 1; soc <= 2; ++soc)
        for (unsigned dram = 0; dram <= 1; ++dram)
            for (unsigned layout = 1; layout <= 2; ++layout)
                for (unsigned rate = 0; rate <= 1; ++rate)
                    for (unsigned bal = 0; bal <= 2; ++bal) {
                        b = (struct as_board){soc, dram, layout};
                        int expected = -1;
                        if (!dram && layout == 1 && rate == 1) {
                            if (bal == 0) expected = soc == 1 ? 0 : 1;
                            if (bal == 1 && soc == 1) expected = 2;
                        }
                        enum as_lookup s = as_emc_find(r, 3, b,
                            (struct as_emc_key){rate ? 1600000 : 800000, bal}, &out);
                        CHECK(s == (enum as_lookup)(expected < 0 ? AS_MISSING : AS_FOUND));
                        CHECK(out == (expected < 0 ? SIZE_MAX : (size_t)expected));
                    }
    b = r[0].board;
    CHECK(r[0].vddq.present && r[0].vddq.value == 0 && !r[0].vdd2.present);
    CHECK(as_emc_find(NULL, 0, b, r[0].key, &out) == AS_MISSING && out == SIZE_MAX);
    CHECK(as_emc_find(NULL, 1, b, r[0].key, &out) == AS_INVALID && out == SIZE_MAX);
    CHECK(as_emc_find(r, 3, b, r[0].key, NULL) == AS_INVALID);
    CHECK(as_emc_find(r, 3, b, (struct as_emc_key){0, 0}, &out) == AS_INVALID && out == SIZE_MAX);
    CHECK(as_emc_find(r, 3, (struct as_board){0,0,1}, r[0].key, &out) == AS_INVALID);
    CHECK(as_emc_find(r, 3, (struct as_board){AS_ERISTA,0,0}, r[0].key, &out) == AS_INVALID);
    r[2] = r[0];
    CHECK(as_emc_find(r, 3, b, r[0].key, &out) == AS_AMBIGUOUS && out == SIZE_MAX);
    r[2].key.balance = 2; r[2].vdd2.present = 2;
    CHECK(as_emc_find(r, 3, b, r[0].key, &out) == AS_INVALID && out == SIZE_MAX);
    printf("ASMODEUS memory checks: %u PASS\n", checks);
    return 0;
}
