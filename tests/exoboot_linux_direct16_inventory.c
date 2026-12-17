/* SPDX-License-Identifier: GPL-2.0-only */
#include "../bdk/usb/meapi_linux_direct16_inventory.h"
#include <assert.h>
#include <stdio.h>

static unsigned reads, changed, fail;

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
    *value = i == 0 ? 4096 : i == 4 ? 0xfff00000 : i == 6 ? 2 :
             i == 22 ? 0x7ffe0000 : (i == 23 || i == 24) ? 1 : 0;
    if (reads == changed) *value ^= 1;
    return 1;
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
    puts("LD16 MC inventory stable pair, 100 read failures and changes, T210B01 bounds passed");
    return 0;
}
