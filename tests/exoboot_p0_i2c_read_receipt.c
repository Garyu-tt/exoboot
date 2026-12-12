/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_i2c_read_receipt.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d\n", __LINE__); return 1; } } while (0)
int main(void)
{
    unsigned cases = 0;
    for (unsigned cfg = EXO_P0_WAIT_READY; cfg <= EXO_P0_WAIT_POLL_LIMIT; ++cfg)
        for (unsigned transfer = EXO_P0_WAIT_READY; transfer <= EXO_P0_WAIT_POLL_LIMIT; ++transfer)
            for (unsigned bits = 0; bits < 8; ++bits)
                for (unsigned n = 0; n < 3; ++n) {
                    const bool acked = (bits & 1) != 0, stop = (bits & 2) != 0, idle = (bits & 4) != 0;
                    struct exo_p0_i2c_read_receipt r = {0};
                    uint8_t out = 0x27;
                    CHECK(!exo_p0_i2c_read_begin(&r, 0, EXO_P0_WAIT_READY));
                    CHECK(exo_p0_i2c_read_begin(&r, 42, cfg) == (cfg == EXO_P0_WAIT_READY));
                    CHECK(!exo_p0_i2c_read_capture(&r, 41, EXO_P0_WAIT_READY, true, 1, 0xff));
                    CHECK(!exo_p0_i2c_read_publish(&r, 42, true, true, &out));
                    CHECK(out == 0x27);
                    const bool valid_rx = cfg == EXO_P0_WAIT_READY && transfer == EXO_P0_WAIT_READY && acked && n == 1;
                    CHECK(exo_p0_i2c_read_capture(&r, 42, transfer, acked, n, 0xff) == valid_rx);
                    CHECK(!exo_p0_i2c_read_publish(&r, 41, true, true, &out));
                    CHECK(out == 0x27);
                    CHECK(exo_p0_i2c_read_publish(&r, 42, stop, idle, &out) == (valid_rx && stop && idle));
                    CHECK(out == (valid_rx && stop && idle ? 0xff : 0x27));
                    CHECK(!exo_p0_i2c_read_publish(&r, 42, true, true, &out));
                    if (cfg == EXO_P0_WAIT_READY) {
                        CHECK(r.staged == 0 && !exo_p0_i2c_read_begin(&r, 43, EXO_P0_WAIT_READY));
                    }
                    ++cases;
                }
    printf("P0 I2C staged receipt: %u synthetic cases, no premature output or replay.\n", cases);
    return 0;
}
