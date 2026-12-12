/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_PMIC_CONFIG_RECEIPT_H
#define EXOBOOT_P0_PMIC_CONFIG_RECEIPT_H
#include <stdint.h>
#include "p0_i2c_read_phase.h"

struct exo_p0_pmic_field {
    uint32_t chip;
    uint8_t bus, address, reg, mask, enabled;
};
struct exo_p0_pmic_readback {
    uint32_t chip, generation;
    uint8_t bus, address, reg, value;
    enum exo_p0_i2c_read_phase phase;
};
enum exo_p0_pmic_config {
    EXO_P0_PMIC_UNREADABLE, EXO_P0_PMIC_CONFIG_DISABLED, EXO_P0_PMIC_CONFIG_ENABLED
};

/* Platform owner supplies the expected field and checked transfer receipt.
 * A match describes configuration only, not measured output or rail good. */
static inline enum exo_p0_pmic_config exo_p0_pmic_enable_config(
    const struct exo_p0_pmic_field *field, uint32_t generation,
    const struct exo_p0_pmic_readback *readback)
{
    if (!field || !readback || !field->chip || !generation || !field->address ||
        field->address > 0x7f || !field->mask || !field->enabled ||
        (field->enabled & ~field->mask) ||
        readback->phase != EXO_P0_I2C_READ_PUBLISHED ||
        readback->chip != field->chip || readback->generation != generation ||
        readback->bus != field->bus || readback->address != field->address ||
        readback->reg != field->reg)
        return EXO_P0_PMIC_UNREADABLE;
    const uint8_t mode = readback->value & field->mask;
    if (mode == field->enabled)
        return EXO_P0_PMIC_CONFIG_ENABLED;
    if (!mode)
        return EXO_P0_PMIC_CONFIG_DISABLED;
    return EXO_P0_PMIC_UNREADABLE;
}
#endif
