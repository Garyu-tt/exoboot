/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_i2c_config_sample.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d\n", __LINE__); return 1; } } while (0)
struct control { uint32_t time, loading, status, samples; };
static uint32_t clock_sample(void *ctx) { return ((struct control *)ctx)->time; }
static enum exo_p0_sample observe(void *ctx)
{
    struct control *c = ctx;
    ++c->samples;
    if (c->loading == UINT32_MAX || c->loading == 0)
        return exo_p0_i2c_config_sample(c->loading, c->status, 1, 256);
    --c->loading;
    return exo_p0_i2c_config_sample(1, c->status, 1, 256);
}
int main(void)
{
    for (uint32_t cfg = 0; cfg < 16; ++cfg)
        for (uint32_t status = 0; status < 512; ++status) {
            enum exo_p0_sample want = status >= 256 ? EXO_P0_SAMPLE_UNREADABLE :
                ((cfg % 2) ? EXO_P0_SAMPLE_BUSY : EXO_P0_SAMPLE_READY);
            CHECK(exo_p0_i2c_config_sample(cfg, status, 1, 256) == want);
        }
    CHECK(exo_p0_i2c_config_sample(0, UINT32_MAX, 1, 256) == EXO_P0_SAMPLE_UNREADABLE);
    CHECK(exo_p0_i2c_config_sample(0, 0, 0, 256) == EXO_P0_SAMPLE_UNREADABLE);
    struct control fault={0, UINT32_MAX, 0, 0}, stale={0, 0, 256, 0},
        ready={0, 2, 0, 0}, stuck={0, 10, 0, 0};
    CHECK(exo_p0_wait_bounded(clock_sample, observe, &fault, 4, 8) == EXO_P0_WAIT_READ_FAULT && fault.samples == 1);
    CHECK(exo_p0_wait_bounded(clock_sample, observe, &stale, 4, 8) == EXO_P0_WAIT_READ_FAULT && stale.samples == 1);
    CHECK(exo_p0_wait_bounded(clock_sample, observe, &ready, 4, 8) == EXO_P0_WAIT_READY && ready.samples == 3);
    CHECK(exo_p0_wait_bounded(clock_sample, observe, &stuck, 4, 8) == EXO_P0_WAIT_POLL_LIMIT && stuck.samples == 8);
    puts("P0 I2C configuration: 8192 snapshots; invalid/busy refused; stuck clock reaches poll cap.");
    return 0;
}
