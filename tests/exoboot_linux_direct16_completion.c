/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/linux_direct16_completion.h"
#include "../exoboot/remote/usb_command.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32) && !defined(__CYGWIN__)
#include <fcntl.h>
#include <io.h>
#endif

/* Same synthetic plan as exoboot_linux_direct16.c --emit. The high bank
 * exercises wire addresses only. The fixture is not a Switch RAM lease. */
static const struct exo_ld16_bank high_bank = {
    0, UINT64_C(0x100000000), EXO_LD16_MIN_RAM, 0, 0
};
static const struct exo_ld16_plan sent = {
    .generation = 1, .lease_generation = UINT64_C(0x100000011),
    .lease_digest = {
         1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15, 16,
        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32
    },
    .kernel = {0xb4000000, 15128968, SZ_32M},
    .initramfs = {0xb6000000, 209, SZ_2M},
    .banks = &high_bank, .bank_count = 1
};
static const uint64_t ttbr0 = UINT64_C(0xb0229000);

static uint32_t crc_bytes(const uint8_t *bytes, size_t count)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < count; ++i)
        crc = linux_direct14_crc32c_octet(crc, bytes[i]);
    return ~crc;
}

static void seal_report(uint8_t *page)
{
    exo_cmd_put(page + 127 * 4, crc_bytes(page, 127 * 4));
}

static void make_terminal(uint8_t *page, const struct exo_ld16_plan *plan)
{
    assert(exo_ld16_encode_inputs(plan, page, 4096) == EXO_LD16_MATCH);
    /* ABI2 report, one bank with physical end 0x160000000. */
    const uint32_t report[127] = {
        0x36524b53, 2, 128, 16, 1, 0, 3, 1,
        [10] = 0x60000000, 0, 0x60000000, 0, 0x04c00000, 0,
        [16] = 0x5ffff000, 209, 3, 4,
        [33] = 2, 0, 2, 0x80813519, 0, 0xb0229000, 0, 0x44ff, 0, 0x30c51835, 0,
        [44] = 0xf0000, 0xef000, 0x12000, 1, 0, 4,
        [50] = 0x70000, 0x71000, 0x72000, 0x74000, 0x75000, 0x76000,
        [56] = 0x60000000, 1
    };
    for (unsigned i = 0; i < 127; ++i)
        exo_cmd_put(page + 4 * i, report[i]);
    memcpy(page + 8 * 4, page + 172 * 4, 8);    /* descriptor and input CRCs */
    memcpy(page + 20 * 4, page + 174 * 4, 40);  /* lease generation and digest */
    seal_report(page);

    const uint32_t telemetry[32] = {
        [0] = 4, 12,            /* terminal, CurrentEL */
        [11] = 12, 32, 0, 1, 0, /* HLT, retired, calls */
        [16] = 0x01000220, 0,
        [20] = 3, 0, 0x12000, 1,
        [27] = 0x411fd071, 0, 0x40, 0
    };
    for (unsigned i = 0; i < 32; ++i)
        exo_cmd_put(page + (336 + i) * 4, telemetry[i]);
    memcpy(page + 0x600, "OK\n", 3);
    exo_cmd_put(page + 357 * 4, crc_bytes(page + 0x600, 0xa00));
    exo_cmd_put(page + 368 * 4, 0x504f5453);
}

static void check_rejections(const uint8_t *accepted)
{
    uint8_t page[4096];
    assert(!exo_ld16_terminal_halt(NULL, ttbr0, accepted, sizeof page));
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, NULL, sizeof page));
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, accepted, 4095));
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, accepted, 4097));
    assert(!exo_ld16_terminal_halt(&sent, ttbr0 + 4096, accepted, sizeof page));
    assert(!exo_ld16_terminal_halt(&sent, ttbr0 + UINT64_C(0x100000000), accepted, sizeof page));

    /* Corrupt the original checksum, then supply internally consistent but
     * impossible reports. A 32-bit physical-end comparison misses word 57. */
    memcpy(page, accepted, sizeof page);
    page[127 * 4] ^= 1;
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));
    static const struct { unsigned word; uint32_t value; } changes[] = {
        {0, 0}, {1, 1}, {2, 127}, {3, 14}, {4, 2}, {5, 1}, {6, 11}, {7, 2},
        {8, 0}, {9, 0}, {10, 0x60200000}, {13, 1}, {14, 1}, {16, 0x5ffff001},
        {16, 0x1000000}, {16, 0x60000000},
        {17, 210}, {18, 0}, {19, 3}, {21, 0}, {29, 0}, {30, 1}, {32, 1},
        {33, 0}, {33, 0xf0000002}, {35, 1}, {36, 0x80803519}, {38, 0xb022a000}, {39, 1},
        {40, 0xff}, {42, 0x30c51834}, {44, 0}, {45, 0}, {46, 0}, {46, 0xef001},
        {47, 0}, {48, 1}, {49, 3}, {50, 0}, {55, 0}, {56, 0x60200000}, {57, 0},
        {58, 1}, {126, 1}
    };
    for (size_t i = 0; i < sizeof changes / sizeof changes[0]; ++i) {
        memcpy(page, accepted, sizeof page);
        exo_cmd_put(page + changes[i].word * 4, changes[i].value);
        seal_report(page);
        if (exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page)) {
            fprintf(stderr, "Unexpected acceptance of report word %u\n", changes[i].word);
            assert(0);
        }
    }
    /* Even matching TTBR0 values must leave room for every table before
     * the start of the stack guard. The last legal page fits exactly. */
    const uint32_t table_bases[] = {0xb0201000, 0xb0229001, 0xb02fb000, 0xb02fa000};
    for (unsigned i = 0; i < sizeof table_bases / sizeof *table_bases; ++i) {
        memcpy(page, accepted, sizeof page);
        exo_cmd_put(page + 38 * 4, table_bases[i]);
        seal_report(page);
        assert(exo_ld16_terminal_halt(&sent, table_bases[i], page, sizeof page) ==
               (table_bases[i] == 0xb02fa000));
    }
    memcpy(page, accepted, sizeof page);
    exo_cmd_put(page + 46 * 4, 0xef001);
    exo_cmd_put(page + 358 * 4, 0xef001);
    seal_report(page);
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));
    /* Include the unused descriptor slots, exception record, guard echo,
     * accounting, STOP and both ends of the complete serial ring. */
    for (unsigned i = 160; i < 336; ++i) {
        memcpy(page, accepted, sizeof page);
        page[4 * i] ^= 1;
        assert(!exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));
    }
    const unsigned offsets[] = {
        336 * 4, 337 * 4, 338 * 4, 344 * 4, 345 * 4, 346 * 4, 347 * 4,
        357 * 4, 358 * 4, 359 * 4, 362 * 4, 363 * 4 + 3, 365 * 4,
        367 * 4, 368 * 4, 0x600, 4095
    };
    for (size_t i = 0; i < sizeof offsets / sizeof offsets[0]; ++i) {
        memcpy(page, accepted, sizeof page);
        page[offsets[i]] ^= offsets[i] == 365 * 4 ? 0x40 : 1;
        assert(!exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));
    }
    memcpy(page, accepted, sizeof page);
    exo_cmd_put(page + 356 * 4, 2); /* The third byte cannot exist yet. */
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));
    exo_cmd_put(page + 356 * 4, 0xa03); /* A full wrap can leave zeros. */
    assert(exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));
    /* Replacing both the request and the report keeps every CRC valid.
     * Only the saved plan can distinguish these two complete snapshots. */
    struct exo_ld16_plan other = sent;
    other.lease_generation += UINT64_C(0x100000000);
    other.lease_digest[31] ^= 1;
    make_terminal(page, &other);
    assert(exo_ld16_terminal_halt(&other, ttbr0, page, sizeof page));
    assert(!exo_ld16_terminal_halt(&sent, ttbr0, page, sizeof page));

    /* Move the bank itself. PS=2 still cannot extend the 39-bit VA window. */
    struct exo_ld16_bank moved = high_bank;
    other = sent;
    other.banks = &moved;
    for (unsigned i = 0; i < 2; ++i) {
        const uint64_t end = (UINT64_C(1) << 39) + (uint64_t)i * SZ_2M;
        moved.backing_physical = end - moved.bytes;
        make_terminal(page, &other);
        exo_cmd_put(page + 36 * 4, 0x80823519);
        exo_cmd_put(page + 56 * 4, (uint32_t)end);
        exo_cmd_put(page + 57 * 4, (uint32_t)(end >> 32));
        seal_report(page);
        assert(exo_ld16_terminal_halt(&other, ttbr0, page, sizeof page) == (i == 0));
    }
    /* Cross three GiB windows with one high bank, then require a fifth
     * window for a relocated low asset. No fifth L2 page is available. */
    moved.backing_physical = UINT64_C(0x130000000);
    for (unsigned i = 0; i < 2; ++i) {
        if (i) other.kernel.address = 0xc0000000;
        make_terminal(page, &other);
        exo_cmd_put(page + 56 * 4, 0x90000000);
        seal_report(page);
        assert(exo_ld16_terminal_halt(&other, ttbr0, page, sizeof page) == (i == 0));
    }
}

int main(int argc, char **argv)
{
    uint8_t buffer[4098], *page = buffer + 1;
    if (argc == 2 && !strcmp(argv[1], "--check")) {
#if defined(_WIN32) && !defined(__CYGWIN__)
        if (_setmode(_fileno(stdin), _O_BINARY) == -1) return 1;
#endif
        if (fread(page, 1, 4096, stdin) != 4096 || fgetc(stdin) != EOF || ferror(stdin))
            return 1;
        return exo_ld16_terminal_halt(&sent, ttbr0, page, 4096) ? 0 : 1;
    }
    if (argc != 1) return 2;
    make_terminal(page, &sent);
    assert(exo_cmd_get(page + 172 * 4) == 0xb7a08e9d);
    assert(exo_cmd_get(page + 173 * 4) == 0xaaa7a2c7);
    assert(exo_ld16_terminal_halt(&sent, ttbr0, page, 4096));
    check_rejections(page);
    puts("LD16 synthetic terminal HLT, input binding, stack, serial and high PA passed");
    return 0;
}
