/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/core/linux_direct16_pool.h"
#include "../exoboot/remote/linux_direct16_completion.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct skr_r228_profile13_physical_span span;
#define HIGH UINT64_C(0x100000000)
#define TOP UINT64_C(0x180000000)
#define MAX_TOP UINT64_C(0x280000000)
#define BLOCK UINT64_C(0x200000)

static const span whole = {HIGH, TOP};
static const struct exo_ld16_pool fixture = {
    .dram_end = TOP, .allocated = &whole, .allocated_count = 1,
    .kernel = {0xb4000000, 15128968, SZ_32M},
    .initramfs = {0xb6000000, 209, SZ_2M}
};

static void reject(const struct exo_ld16_pool *p, enum exo_ld16_check rc)
{
    struct exo_ld16_pool_layout out, before;
    memset(&out, 0xa5, sizeof out);
    out.bank_count = 0;
    memcpy(&before, &out, sizeof out);
    assert(exo_ld16_pool_plan(p, &out) == rc);
    assert(!memcmp(&out, &before, sizeof out));
}

/* Cross-check every backing block directly against the provider's input
 * and count L2 windows independently with the ABI2 completion checker. */
static size_t verify(const struct exo_ld16_pool *p)
{
    struct exo_ld16_pool_layout out = {0};
    assert(exo_ld16_pool_plan(p, &out) == EXO_LD16_MATCH);
    assert(out.bank_count && out.bank_count <= 16);
    uint16_t windows[4];
    unsigned n = 0;
    assert(exo_ld16_add_windows(windows, &n, PSTORE_ADDR + PSTORE_SZ,
        PSTORE_ADDR + PSTORE_SZ + SZ_2M + SZ_8M));
    assert(exo_ld16_add_windows(windows, &n, p->kernel.address,
        p->kernel.address + p->kernel.reservation));
    assert(exo_ld16_add_windows(windows, &n, p->initramfs.address,
        p->initramfs.address + p->initramfs.reservation));
    uint64_t total = 0;
    for (size_t i = 0; i < out.bank_count; ++i) {
        const struct exo_ld16_bank *b = &out.banks[i];
        assert(b->guest_base == total + i * BLOCK && !b->flags && !b->reserved);
        assert(b->bytes && !(b->bytes % BLOCK) && !(b->backing_physical % BLOCK));
        assert(b->backing_physical >= HIGH && b->backing_physical < p->dram_end);
        assert(b->bytes <= p->dram_end - b->backing_physical);
        const uint64_t end = b->backing_physical + b->bytes;
        assert(exo_ld16_add_windows(windows, &n, b->backing_physical, end));
        for (size_t j = 0; j < i; ++j) {
            const struct exo_ld16_bank *a = &out.banks[j];
            assert(a->backing_physical >= end || a->backing_physical + a->bytes <= b->backing_physical);
        }
        for (uint64_t pos = b->backing_physical; pos < end; pos += BLOCK) {
            unsigned owners = 0;
            for (size_t j = 0; j < p->allocated_count; ++j)
                owners += p->allocated[j].begin <= pos && pos + BLOCK <= p->allocated[j].end;
            assert(owners == 1);
            for (size_t j = 0; j < p->excluded_count; ++j)
                assert(pos >= p->excluded[j].end || pos + BLOCK <= p->excluded[j].begin);
        }
        total += b->bytes;
    }
    assert(total == 1536u * SZ_1M && n <= 4);
    struct exo_ld16_plan plan = {.generation=1, .kernel=p->kernel, .initramfs=p->initramfs,
        .banks=out.banks, .bank_count=out.bank_count};
    assert(exo_ld16_check_ownership(&plan, NULL) == EXO_LD16_RANGE);
    struct exo_ld16_pool_layout saved;
    memcpy(&saved, &out, sizeof out);
    assert(exo_ld16_pool_plan(p, &out) == EXO_LD16_CONTRACT);
    assert(!memcmp(&out, &saved, sizeof out));
    return out.bank_count;
}

static void bounds(void)
{
    struct exo_ld16_pool p = fixture;
    reject(NULL, EXO_LD16_CONTRACT);
    assert(exo_ld16_pool_plan(&p, NULL) == EXO_LD16_CONTRACT);
    assert(verify(&p) == 1);
    p.allocated = NULL;
    reject(&p, EXO_LD16_CONTRACT);
    p.allocated_count = 0;
    reject(&p, EXO_LD16_UNCONFIRMED);
    p = fixture;
    p.allocated_count = EXO_LD16_MAX_ACTIVE + 1;
    reject(&p, EXO_LD16_CONTRACT);
    p = fixture;
    p.excluded_count = 1;
    reject(&p, EXO_LD16_CONTRACT);
    p.excluded = &whole;
    p.excluded_count = SIZE_MAX;
    reject(&p, EXO_LD16_CONTRACT);
    p = fixture;
    p.dram_end = TOP - 1;
    reject(&p, EXO_LD16_RANGE);
    p.dram_end = UINT64_MAX;
    reject(&p, EXO_LD16_RANGE);
    p = fixture;
    span ranges[] = {{HIGH, TOP}, {HIGH + BLOCK, TOP}};
    p.allocated = ranges;
    p.allocated_count = 2;
    reject(&p, EXO_LD16_OVERLAP);
    p.allocated_count = 1;
    ranges[0] = (span){HIGH - 1, TOP};
    reject(&p, EXO_LD16_RANGE);
    ranges[0] = (span){HIGH, UINT64_MAX};
    reject(&p, EXO_LD16_RANGE);
    ranges[0] = (span){TOP, HIGH};
    reject(&p, EXO_LD16_RANGE);
    ranges[0] = (span){HIGH + 1, HIGH + BLOCK + EXO_LD16_MIN_RAM - 1};
    reject(&p, EXO_LD16_CAPACITY);
    ++ranges[0].end;
    assert(verify(&p) == 1);
    p = fixture;
    p.initramfs.address = p.kernel.address + SZ_2M;
    reject(&p, EXO_LD16_OVERLAP);
    p.initramfs.address = UINT64_MAX - SZ_1M;
    reject(&p, EXO_LD16_RANGE);
}

static void exclusions(void)
{
    struct exo_ld16_pool p = fixture;
    span cut[] = {{TOP - BLOCK, UINT64_MAX}, {HIGH - 1, HIGH + 1},
                  {HIGH + SZ_1G - 1, HIGH + SZ_1G + 1}, {HIGH, HIGH + BLOCK}};
    p.excluded = cut;
    p.excluded_count = 4;
    assert(verify(&p) == 2);
    cut[0] = (span){HIGH + EXO_LD16_MIN_RAM, UINT64_MAX};
    reject(&p, EXO_LD16_CAPACITY);
    cut[0] = (span){p.kernel.address + p.kernel.reservation - 1, HIGH};
    reject(&p, EXO_LD16_ACTIVE);
    cut[0] = (span){TOP, TOP};
    reject(&p, EXO_LD16_RANGE);
}

static void fragmentation(void)
{
    span runs[17];
    struct exo_ld16_pool p = fixture;
    p.allocated = runs;
    p.allocated_count = 17;
    runs[0] = (span){HIGH, HIGH + BLOCK};
    for (unsigned i = 1; i <= 16; ++i) {
        uint64_t start = HIGH + (2 + (16 - i) * 49) * BLOCK;
        runs[i] = (span){start, start + 48 * BLOCK};
    }
    assert(verify(&p) == 16); /* Must skip the first small fragment. */
    runs[1].end -= BLOCK;
    reject(&p, EXO_LD16_CAPACITY); /* Exactly 1536 MiB but 17 banks. */
    runs[0].end += BLOCK;
    assert(verify(&p) == 16); /* Adjacent allocations coalesce. */
}

static void windows(void)
{
    span ranges[4];
    for (unsigned i = 0; i < 3; ++i) {
        uint64_t base = HIGH + (uint64_t)i * 2 * SZ_1G;
        ranges[i] = (span){base, base + SZ_512M};
    }
    struct exo_ld16_pool p = fixture;
    p.dram_end = MAX_TOP;
    p.allocated = ranges;
    p.allocated_count = 3;
    assert(verify(&p) == 3); /* One fixed window and three high windows. */
    p.kernel.address = UINT64_C(0xc0000000);
    reject(&p, EXO_LD16_CAPACITY); /* Two low windows leave just two L2 pages. */
    ranges[3] = (span){MAX_TOP - SZ_1G, MAX_TOP};
    p.allocated_count = 4;
    assert(verify(&p) == 2); /* A later window supplies a complete GiB. */
}

int main(void)
{
    bounds();
    exclusions();
    fragmentation();
    windows();
    puts("LD16 pool placement passed (synthetic allocations, no memory grants)");
    return 0;
}
