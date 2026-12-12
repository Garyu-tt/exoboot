/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_pmic_config_receipt.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d\n", __LINE__); return 1; } } while (0)
int main(void)
{
    /* Synthetic identities: the real selector is compile-checked separately. */
    const struct exo_p0_pmic_field fields[] = {{1,4,0x11,0,0x80,0x80}, {2,4,0x12,1,0xc0,0x40}};
    unsigned cases = 0;
    for (unsigned i = 0; i < 2; ++i) {
        const struct exo_p0_pmic_field *f = &fields[i];
        for (unsigned value = 0; value < 256; ++value)
            for (unsigned bad = 0; bad < 64; ++bad) {
                const struct exo_p0_pmic_readback sample = {
                    f->chip + !!(bad & 1), 912 + !!(bad & 2),
                    f->bus + !!(bad & 4), f->address + !!(bad & 8),
                    f->reg + !!(bad & 16), value,
                    (bad & 32) ? EXO_P0_I2C_READ_STAGED : EXO_P0_I2C_READ_PUBLISHED
                };
                const unsigned mode = value & f->mask;
                const enum exo_p0_pmic_config expected = bad ? EXO_P0_PMIC_UNREADABLE :
                    mode == f->enabled ? EXO_P0_PMIC_CONFIG_ENABLED :
                    !mode ? EXO_P0_PMIC_CONFIG_DISABLED : EXO_P0_PMIC_UNREADABLE;
                CHECK(exo_p0_pmic_enable_config(f, 912, &sample) == expected);
                ++cases;
            }
    }
    const struct exo_p0_pmic_readback r = {1,0,4,0x11,0,0x80,EXO_P0_I2C_READ_PUBLISHED};
    const struct exo_p0_pmic_field f = {1,4,0x11,0,0x80,0x20};
    CHECK(exo_p0_pmic_enable_config(&f, 0, &r) == EXO_P0_PMIC_UNREADABLE);
    CHECK(exo_p0_pmic_enable_config(&f, 912, &r) == EXO_P0_PMIC_UNREADABLE);
    puts(cases == 32768 ? "P0 PMIC: 32768 identity/byte checks; configuration is not power-good." : "count mismatch");
    return cases != 32768;
}
