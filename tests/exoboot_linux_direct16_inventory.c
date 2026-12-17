/* SPDX-License-Identifier: GPL-2.0-only */
#include "../bdk/usb/meapi_linux_direct16_inventory.h"
#include <assert.h>
#include <stdio.h>

static unsigned reads, changed, fail;
static unsigned observations, busy_first, busy_second;
static int disabled;

static uint32_t sample_busy(void)
{
    return observations++ ? busy_second : busy_first;
}

static int fixture(uint32_t offset, uint32_t *value)
{
    /* Independent offsets in MC, no device access. */
    static const uint32_t regs[] = {
        0x50, 0x648,0x978,0x64c, 0x670,0x9d4,0x674, 0x9a0,0x9a8,0x9a4,
        0xc0c,0xc10,0xc14, 0xc5c,0xc60,0xc64, 0xcac,0xcb0,0xcb4,
        0xcfc,0xd00,0xd04, 0xd4c,0xd50,0xd54
    };
    unsigned i = reads++ % 25;
    assert(offset == regs[i]);
    if (reads == fail) return 0;
    if (disabled) {
        /* Same disabled intervals, with or without retained base words.
         * GEN1 has only its upper address word set. */
        *value = i == 0 ? 4096 : disabled == 1 ? 0 :
                 (i == 1 || i == 4 || i == 7) ? 0xfff00000 : i == 11 ? 1 : 0;
        return 1;
    }
    *value = i == 0 ? 4096 : i == 4 ? 0xfff00000 : i == 6 ? 2 :
             i == 22 ? 0x7ffe0000 : (i == 23 || i == 24) ? 1 : 0;
    if (reads == changed) *value ^= 1;
    return 1;
}

static void check_observation(uint8_t out[160])
{
    uint8_t saved[160];
    memset(out, 0x5a, 160);
    memcpy(saved, out, 160);
    reads = observations = 0;
    assert(!exo_ld16_inventory_version(2, 7, 2, fixture, NULL, out, 160));
    assert(!exo_ld16_inventory_version(2, 7, 2, fixture, sample_busy, out, 159));
    assert(!exo_ld16_inventory_version(2, 7, 3, fixture, sample_busy, out, 160));
    assert(!reads && !observations && !memcmp(out, saved, 160));
    for (unsigned i = 0; i < 32; ++i) {
        reads = observations = 0;
        busy_first = 0;
        busy_second = UINT32_C(1) << i;
        assert(!exo_ld16_inventory_version(2, 7, 2, fixture, sample_busy, out, 160));
        assert(!memcmp(saved, out, 160));
        if (i < 5) continue;
        reads = observations = 0;
        busy_first = busy_second;
        assert(!exo_ld16_inventory_version(2, 7, 2, fixture, sample_busy, out, 160));
        assert(!memcmp(saved, out, 160));
    }
    busy_first = busy_second = 16;
    for (unsigned i = 1; i <= 50; ++i) {
        reads = observations = 0;
        changed = i;
        assert(!exo_ld16_inventory_version(2, 7, 2, fixture, sample_busy, out, 160));
        assert(!memcmp(saved, out, 160));
    }
    changed = 0;
    for (unsigned i = 0; i <= 31; ++i) {
        reads = observations = 0;
        busy_first = busy_second = i;
        assert(exo_ld16_inventory_version(2, 7, 2, fixture, sample_busy, out, 160) == 160);
        assert(observations == 2 && reads == 50);
        assert(exo_cmd_get(out) == 2 && exo_cmd_get(out + 156) == i);
        assert(exo_cmd_get(out + 152) == 0x82);
    }
}

int main(int argc, char **argv)
{
    uint8_t out[152], saved[152];
    memset(out, 0xa5, sizeof out);
    memcpy(saved, out, sizeof out);
    for (unsigned i = 1; i <= 50; ++i) {
        reads = 0;
        fail = i;
        assert(!exo_ld16_inventory(2, 7, fixture, out, sizeof out));
        assert(!memcmp(saved, out, sizeof out));
        reads = fail = 0;
        changed = i;
        assert(!exo_ld16_inventory(2, 7, fixture, out, sizeof out));
        assert(!memcmp(saved, out, sizeof out));
        changed = 0;
    }
    reads = 0;
    assert(!exo_ld16_inventory(1, 7, fixture, out, sizeof out));
    assert(!exo_ld16_inventory(2, 7, fixture, out, sizeof out - 1));
    assert(!exo_ld16_inventory(2, 7, NULL, out, sizeof out));
    assert(!exo_ld16_inventory(2, 7, fixture, NULL, sizeof out));
    assert(!reads && !memcmp(saved, out, sizeof out));
    assert(exo_ld16_inventory(2, 7, fixture, out, sizeof out) == sizeof out);
    assert(reads == 50);
    const uint32_t expected[38] = {
        1,2,7,4096,8,0, [10]=0xfff00000,0,0x100000,1, [34]=0x7ffe0000,1,0x80000000,1
    };
    for (unsigned i = 0; i < 38; ++i)
        assert(exo_cmd_get(out + 4 * i) == expected[i]);
    if (argc == 2 && !strcmp(argv[1], "--emit"))
        return fwrite(out, 1, sizeof out, stdout) != sizeof out;
    uint8_t observation[160];
    check_observation(observation);
    assert(!memcmp(observation + 4, out + 4, sizeof out - 4));
    if (argc == 2 && !strcmp(argv[1], "--emit-observation"))
        return fwrite(observation, 1, sizeof observation, stdout) != sizeof observation;
    for (disabled = 1; disabled <= 2; ++disabled) {
        reads = observations = 0;
        busy_first = busy_second = 18;
        assert(exo_ld16_inventory(2, 7, fixture, out, sizeof out) == sizeof out);
        assert(!observations && reads == 50);
        assert(exo_ld16_inventory_version(2, 7, 2, fixture, sample_busy,
            observation, sizeof observation) == sizeof observation);
        assert(!memcmp(observation + 4, out + 4, sizeof out - 4));
        for (unsigned i = 24; i < sizeof out; ++i) assert(out[i] == 0);
        assert(exo_cmd_get(observation + 152) == (disabled == 1 ? 0u : 15u));
        assert(exo_cmd_get(observation + 156) == 18);
    }
    if (argc == 2 && !strcmp(argv[1], "--emit-disabled"))
        return fwrite(observation, 1, sizeof observation, stdout) != sizeof observation;
    puts("LD16 disabled ranges retain no addresses, low/high base presence distinguished");
    puts("LD16 v2 stable busy flags before/after sampling, atomic failure and v1 parity passed");
    puts("LD16 MC inventory stable pair, 100 read failures and changes, T210B01 bounds passed");
    return 0;
}
