/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/linux_direct16_lease_wire.h"
#include "exoboot_linux_direct16_fragments.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#define HIGH UINT64_C(0x100000000)
#define TOP  UINT64_C(0x180000000)
#define STEP UINT64_C(0x6200000)

/* Synthetic owner fields. Never use an ABI2 plan or mailbox as evidence. */
static int fixture(struct exo_ld16_lease_source *owner, struct exo_ld16_pool_layout *layout)
{
    struct skr_r228_profile13_physical_span runs[17];
    struct exo_ld16_pool pool = {
        .dram_end = TOP, .kernel = {0xb4000000, 15128968, SZ_32M},
        .initramfs = {0xb6000000, 209, SZ_2M}
    };
    ld16_fragmented_pool(&pool, runs);
    *layout = (struct exo_ld16_pool_layout){0};
    if (exo_ld16_pool_plan(&pool, layout) != EXO_LD16_MATCH || layout->bank_count != 16)
        return 0;
    *owner = (struct exo_ld16_lease_source){
        .generation = UINT64_C(0x100000011), .dram_end = TOP,
        .runtime = {0xb0200000, 0xb0400000}, .arena = {0xb0400000, 0xb0c00000},
        .kernel = pool.kernel, .initramfs = pool.initramfs, .layout = layout,
        .kernel_sha256 = {1}, .initramfs_sha256 = {2}
    };
    for (unsigned i = 0; i < 32; ++i) owner->digest[i] = (uint8_t)(i + 1);
    return 1;
}

static int encode_snapshot(uint8_t *out)
{
    struct exo_ld16_lease_source owner;
    struct exo_ld16_pool_layout layout;
    return fixture(&owner, &layout) &&
        exo_ld16_encode_lease(&owner, out, 1024) == EXO_LD16_MATCH;
}

static void check_record(const uint8_t *p)
{
    static const uint64_t low[] = {0xb0200000, 0xb0400000, 0xb4000000, 0xb6000000};
    static const uint64_t sizes[] = {SZ_2M, SZ_8M, SZ_32M, SZ_2M};
    assert(!memcmp(p, "L16G", 4) && exo_cmd_get(p + 4) == 1);
    assert(exo_cmd_get(p + 8) == 1024 && exo_cmd_get(p + 12) == 20);
    assert(exo_ld16_pair(p, 4) == UINT64_C(0x100000011));
    assert(exo_ld16_pair(p, 14) == 15128968 && exo_ld16_pair(p, 16) == 209);
    for (unsigned i = 0; i < 32; ++i) {
        assert(p[24+i] == i + 1 && p[72+i] == (i == 0) && p[104+i] == (i ? 0 : 2));
    }
    for (unsigned i = 136; i < 160; ++i) assert(!p[i]);
    for (unsigned i = 0; i < 20; ++i) {
        const uint8_t *slot = p + 160 + 24*i;
        const uint64_t offset = i < 4 ? 0 : (i - 4) * STEP;
        assert(exo_ld16_pair(slot, 0) == (i < 4 ? low[i] : HIGH + SZ_4M + offset));
        assert(exo_ld16_pair(slot, 2) == (i < 4 ? sizes[i] : UINT64_C(0x6000000)));
        assert(exo_cmd_get(slot + 16) == (i < 2) && !exo_cmd_get(slot + 20));
        if (i >= 4) assert(exo_ld16_pair(p + 640, 2*(i - 4)) == offset);
    }
    for (unsigned i = 768; i < 1020; ++i) assert(!p[i]);
    /* Independently packed LE fixture, reflected Castagnoli polynomial. */
    assert(exo_cmd_get(p + 1020) == UINT32_C(0xa5e3fa70));
    assert(exo_ld16_crc_bytes(p, 1020) == exo_cmd_get(p + 1020));
}

static void reject(const struct exo_ld16_lease_source *owner, enum exo_ld16_check result)
{
    uint8_t out[1024];
    memset(out, 0xa5, sizeof out);
    assert(exo_ld16_encode_lease(owner, out, sizeof out) == result);
    for (unsigned i = 0; i < sizeof out; ++i) assert(out[i] == 0xa5);
}

static void check_bounds(void)
{
    struct exo_ld16_lease_source o;
    struct exo_ld16_pool_layout l;
    uint8_t out[1025];
    assert(fixture(&o, &l));
    reject(NULL, EXO_LD16_CONTRACT);
    assert(exo_ld16_encode_lease(&o, NULL, 1024) == EXO_LD16_CONTRACT);
    assert(exo_ld16_encode_lease(&o, out, 1023) == EXO_LD16_CONTRACT);
    assert(exo_ld16_encode_lease(&o, out, 1025) == EXO_LD16_CONTRACT);
#define BAD(change, error) do { assert(fixture(&o, &l)); change; reject(&o, error); } while (0)
    BAD(o.layout = NULL, EXO_LD16_CONTRACT);
    BAD(l.bank_count = 0, EXO_LD16_CONTRACT);
    BAD(l.bank_count = 17, EXO_LD16_CONTRACT);
    BAD(o.generation = 0, EXO_LD16_UNCONFIRMED);
    BAD(memset(o.digest, 0, sizeof o.digest), EXO_LD16_UNCONFIRMED);
    BAD(o.kernel_sha256[0] = 0, EXO_LD16_UNCONFIRMED);
    BAD(o.initramfs_sha256[0] = 0, EXO_LD16_UNCONFIRMED);
    BAD(o.dram_end = UINT64_MAX, EXO_LD16_RANGE);
    BAD(o.runtime.end += SZ_2M, EXO_LD16_RANGE);
    BAD(o.arena.begin -= SZ_2M, EXO_LD16_RANGE);
    BAD(o.kernel.bytes = 0, EXO_LD16_CONTRACT);
    BAD(o.initramfs.bytes = SZ_2M + 1, EXO_LD16_CONTRACT);
    BAD(o.kernel.address = HIGH, EXO_LD16_RANGE);
    BAD(o.kernel.address = PSTORE_ADDR, EXO_LD16_RESERVED);
    BAD(o.kernel.address = o.arena.begin, EXO_LD16_OVERLAP);
    BAD(o.initramfs.address -= SZ_2M, EXO_LD16_OVERLAP);
    BAD(l.banks[0].flags = 1, EXO_LD16_CONTRACT);
    BAD(l.banks[1].reserved = 1, EXO_LD16_CONTRACT);
    BAD(l.banks[0].guest_base = SZ_2M, EXO_LD16_CONTRACT);
    BAD(l.banks[1].guest_base -= SZ_2M, EXO_LD16_OVERLAP);
    BAD(l.banks[1].guest_base++, EXO_LD16_UNALIGNED);
    BAD(l.banks[15].guest_base = UINT64_C(0xe0000000), EXO_LD16_RANGE);
    BAD(l.banks[15].backing_physical = TOP - SZ_2M, EXO_LD16_RANGE);
    BAD(l.banks[0].backing_physical = HIGH - SZ_2M, EXO_LD16_RANGE);
    BAD(l.banks[0].backing_physical++, EXO_LD16_UNALIGNED);
    BAD(l.banks[1].backing_physical = l.banks[0].backing_physical, EXO_LD16_OVERLAP);
    BAD(l.banks[0].bytes = UINT64_MAX, EXO_LD16_RANGE);
    BAD(l.banks[0].bytes = 0, EXO_LD16_RANGE);
    BAD(l.banks[15].bytes -= SZ_2M, EXO_LD16_CAPACITY);
#undef BAD
    assert(fixture(&o, &l));
    o.dram_end = UINT64_C(0x280000000);
    l.banks[14].backing_physical = HIGH + 2 * (uint64_t)SZ_1G;
    l.banks[15].backing_physical = HIGH + 3 * (uint64_t)SZ_1G;
    reject(&o, EXO_LD16_CAPACITY); /* Four high windows plus fixed assets. */

    /* Inactive source entries must not leak into the canonical encoding. */
    assert(fixture(&o, &l));
    l.bank_count = 1;
    l.banks[0].bytes = EXO_LD16_MIN_RAM;
    memset(out, 0xa5, sizeof out);
    assert(exo_ld16_encode_lease(&o, out + 1, 1024) == EXO_LD16_MATCH);
    assert(out[0] == 0xa5 && exo_cmd_get(out + 13) == 5);
    for (unsigned i = 160 + 5*24; i < 1020; ++i) assert(!out[1+i]);
    assert(exo_cmd_get(out + 1021) == exo_ld16_crc_bytes(out + 1, 1020));
}

int main(int argc, char **argv)
{
    uint8_t pair[2048];
    if (!encode_snapshot(pair) || !encode_snapshot(pair + 1024) || memcmp(pair, pair + 1024, 1024))
        return 1;
    check_record(pair);
    if (argc == 2 && !strcmp(argv[1], "--emit-lease")) {
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) < 0) return 1;
#endif
        return fwrite(pair, 1, sizeof pair, stdout) != sizeof pair || fflush(stdout);
    }
    if (argc != 1) return 2;
    check_bounds();
    puts("LD16 L16G owner description passed (synthetic data, no memory grants)");
    return 0;
}
