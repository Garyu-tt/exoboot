/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/linux_direct16.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32) && !defined(__CYGWIN__)
#include <fcntl.h>
#include <io.h>
#endif

/* A synthetic high bank deliberately outside the current Nyx aperture. */
static const struct exo_ld16_bank high = {
    0, UINT64_C(0x100000000), EXO_LD16_MIN_RAM, 0, 0
};
static const struct exo_ld16_plan sample = {
    .generation = 1, .lease_generation = UINT64_C(0x100000011),
    .lease_digest = {
         1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15, 16,
        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32
    },
    .kernel = { 0xb4000000, 15128968, SZ_32M },
    .initramfs = { 0xb6000000, 209, SZ_2M },
    .banks = &high, .bank_count = 1
};

static uint32_t word(const uint8_t *page, unsigned index)
{
    const uint8_t *p = page + 4 * index;
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void check_page(void)
{
    uint8_t buffer[4098], *page = buffer + 1;
    memset(buffer, 0xa5, sizeof buffer);
    assert(exo_ld16_encode_inputs(&sample, page, 4096) == EXO_LD16_MATCH);
    assert(buffer[0] == 0xa5 && buffer[4097] == 0xa5);
    assert(exo_ld16_check_ownership(&sample, NULL) == EXO_LD16_RANGE);
    /* Golden CRCs computed independently over the byte-level fixture. */
    const uint32_t expected[] = {
        0x3631444c, 2, 48, 16, 1, 0, 1, 8,
        0x60000000, 0, 0x60000000, 0, 0xb7a08e9d, 0xaaa7a2c7, 17, 1,
        0x04030201, 0x08070605, 0x0c0b0a09, 0x100f0e0d,
        0x14131211, 0x18171615, 0x1c1b1a19, 0x201f1e1d,
        0xb4000000, 0, 15128968, 0, 0x02000000, 0, 0xb6000000, 0,
        209, 0, 0x00200000, 0, 0, 0, 0, 0,
        0, 0, 0xb02015c0, 0, 0x504f5453, 0, 0, 0,
        0, 0, 0, 1, 0x60000000, 0, 0, 0
    };
    for (unsigned i = 0; i < 1024; ++i)
        assert(word(page, i) == (i >= 160 && i < 216 ? expected[i - 160] : 0));
}

static void reject(const struct exo_ld16_plan *plan, size_t size, enum exo_ld16_check why)
{
    uint8_t page[4097];
    memset(page, 0x5a, sizeof page);
    assert(exo_ld16_encode_inputs(plan, page, size) == why);
    for (size_t i = 0; i < sizeof page; ++i)
        assert(page[i] == 0x5a);
}

static void check_bounds(void)
{
    assert(exo_ld16_encode_inputs(&sample, NULL, 4096) == EXO_LD16_CONTRACT);
    reject(NULL, 4096, EXO_LD16_CONTRACT);
    reject(&sample, 4095, EXO_LD16_CONTRACT);
    reject(&sample, 4097, EXO_LD16_CONTRACT);
#define BAD(field, value, why) do { \
    struct exo_ld16_plan bad = sample; \
    bad.field = (value); \
    reject(&bad, 4096, EXO_LD16_##why); \
} while (0)
    BAD(generation, 2, CONTRACT);
    BAD(flags, 1, CONTRACT);
    BAD(storage_address, SZ_2M, CONTRACT);
    BAD(storage_reservation, SZ_2M, CONTRACT);
    BAD(storage_generation, 1, CONTRACT);
    BAD(lease_generation, 0, UNCONFIRMED);
    BAD(banks, NULL, CONTRACT);
    BAD(bank_count, 0, CONTRACT);
    BAD(bank_count, 17, CONTRACT);
    BAD(kernel.address, 0xb0200000, OVERLAP);
    BAD(kernel.address, 0xb0400000, OVERLAP);
    BAD(kernel.reservation, SZ_32M + SZ_2M, OVERLAP);
    BAD(kernel.bytes, SZ_32M + 1, CONTRACT);
    BAD(kernel.address, 0, RANGE);
    BAD(initramfs.address, 0xb6000001, UNALIGNED);
    BAD(initramfs.address, UINT64_MAX - SZ_2M + 1, RANGE);
    BAD(initramfs.bytes, 0, CONTRACT);
#undef BAD
    struct exo_ld16_plan plan = sample;
    memset(plan.lease_digest, 0, sizeof plan.lease_digest);
    reject(&plan, 4096, EXO_LD16_UNCONFIRMED);
}

static void check_scatter(void)
{
    struct exo_ld16_plan plan = sample;
    struct exo_ld16_bank banks[16];
    for (unsigned i = 0; i < 16; ++i) {
        banks[i] = (struct exo_ld16_bank){
            i * 0x06200000u, high.backing_physical + i * 0x06000000u, 0x06000000, 0, 0
        };
    }
    plan.banks = banks;
    plan.bank_count = 16;
    uint8_t page[4096];
    assert(exo_ld16_encode_inputs(&plan, page, sizeof page) == EXO_LD16_MATCH);
    assert(word(page, 168) == 0x60000000 && word(page, 170) == 0x61e00000);
    assert(word(page, 172) == 0x4ffd786a && word(page, 173) == 0x7e508d94);
    banks[0].guest_base = SZ_2M;
    reject(&plan, 4096, EXO_LD16_CONTRACT);
    banks[0].guest_base = 0;
    const struct exo_ld16_bank last = banks[15];
#define BAD(field, value, why) do { \
    banks[15] = last; \
    banks[15].field = (value); \
    reject(&plan, 4096, EXO_LD16_##why); \
} while (0)
    BAD(flags, 1, CONTRACT);
    BAD(reserved, 1, CONTRACT);
    BAD(bytes, 0, RANGE);
    BAD(bytes, last.bytes - SZ_2M, CAPACITY);
    BAD(guest_base, last.guest_base - SZ_2M, OVERLAP);
    BAD(guest_base, last.guest_base + 1, UNALIGNED);
    BAD(guest_base, UINT64_C(0xe0000000), RANGE);
    BAD(backing_physical, banks[0].backing_physical, OVERLAP);
    BAD(backing_physical, 0xb5000000, OVERLAP);
    BAD(backing_physical, UINT64_MAX - SZ_2M + 1, RANGE);
#undef BAD
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--emit")) {
        uint8_t page[4096];
#if defined(_WIN32) && !defined(__CYGWIN__)
        if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 1;
#endif
        return exo_ld16_encode_inputs(&sample, page, sizeof page) != EXO_LD16_MATCH ||
               fwrite(page, 1, sizeof page, stdout) != sizeof page || fflush(stdout) != 0;
    }
    if (argc != 1) return 2;
    check_page();
    check_bounds();
    check_scatter();
    puts("LD16 ABI2 page, CRCs, exclusions and atomic refusal passed");
    return 0;
}
