/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_I2C_READ_RECEIPT_H
#define EXOBOOT_P0_I2C_READ_RECEIPT_H
#include <stdbool.h>
#include "p0_bounded_wait.h"

enum exo_p0_i2c_read_phase {
    EXO_P0_I2C_READ_NEW, EXO_P0_I2C_READ_CONFIGURED, EXO_P0_I2C_READ_STAGED,
    EXO_P0_I2C_READ_QUARANTINED, EXO_P0_I2C_READ_PUBLISHED
};
struct exo_p0_i2c_read_receipt {
    uint32_t generation;
    enum exo_p0_i2c_read_phase phase;
    uint8_t staged;
};

/* One use per owned controller generation. This model does no I/O and cannot
 * prove bus ownership, freshness, STOP, quiescence or regulator state. The
 * owner supplies independently verified observations; it is also responsible
 * for rollback/quiescence before creating a new generation. */
static inline bool exo_p0_i2c_read_begin(struct exo_p0_i2c_read_receipt *r, uint32_t generation,
                                         enum exo_p0_wait_result cfg)
{
    if (!r || r->phase != EXO_P0_I2C_READ_NEW || !generation || cfg != EXO_P0_WAIT_READY)
        return false;
    *r = (struct exo_p0_i2c_read_receipt){ generation, EXO_P0_I2C_READ_CONFIGURED, 0 };
    return true;
}

static inline bool exo_p0_i2c_read_capture(struct exo_p0_i2c_read_receipt *r, uint32_t generation,
    enum exo_p0_wait_result transfer, bool acked, uint32_t size, uint8_t value)
{
    if (!r || r->phase != EXO_P0_I2C_READ_CONFIGURED || generation != r->generation)
        return false;
    if (transfer != EXO_P0_WAIT_READY || !acked || size != 1) {
        r->phase = EXO_P0_I2C_READ_QUARANTINED;
        return false;
    }
    r->staged = value;
    r->phase = EXO_P0_I2C_READ_STAGED;
    return true;
}

static inline bool exo_p0_i2c_read_publish(struct exo_p0_i2c_read_receipt *r, uint32_t generation,
    bool observed_stop, bool bus_idle, uint8_t *output)
{
    if (!r || r->phase != EXO_P0_I2C_READ_STAGED || generation != r->generation || !output)
        return false;
    const uint8_t byte = r->staged;
    r->staged = 0;
    if (!observed_stop || !bus_idle) {
        r->phase = EXO_P0_I2C_READ_QUARANTINED;
        return false;
    }
    r->phase = EXO_P0_I2C_READ_PUBLISHED;
    *output = byte;
    return true;
}
#endif
