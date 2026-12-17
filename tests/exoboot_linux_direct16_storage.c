/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/linux_direct16_storage.h"
#include <assert.h>
#include <stdio.h>

#define GENERATION UINT64_C(0xabcdef0112345678)
#define HIGH_LBA UINT64_C(0x100000042)

static struct exo_ld16_storage service;
static uint8_t scratch[65536], bounce[2][65536], request[64], response[64];

struct backend {
    unsigned reads, writes, flushes, fail, mutate, reenter;
    uint64_t off;
    size_t bytes;
    uint8_t data[65536];
};
static struct backend disk, cd;

static int read_data(void *ctx, uint64_t off, void *p, size_t n)
{
    struct backend *b = ctx;
    assert(p == scratch && n && n <= sizeof b->data);
    ++b->reads;
    b->off = off;
    b->bytes = n;
    memcpy(p, b->data, b->fail ? n / 2 : n);
    return b->fail ? -1 : 0;
}

static int write_data(void *ctx, uint64_t off, const void *p, size_t n)
{
    struct backend *b = ctx;
    assert(p == scratch && n && n <= sizeof b->data);
    ++b->writes;
    b->off = off;
    b->bytes = n;
    if (b->mutate) {
        memset(request, 0, sizeof request);
        memset(bounce, 0, sizeof bounce);
    }
    if (b->reenter)
        assert(!exo_ld16_storage_serve(&service, request, 64, response, 64));
    memcpy(b->data, p, b->fail ? n / 2 : n);
    return b->fail ? -1 : 0;
}

static int flush_data(void *ctx)
{
    struct backend *b = ctx;
    ++b->flushes;
    return b->fail ? -1 : 0;
}

static const struct exo_block_ops ops = {read_data, write_data, flush_data};
static const struct exo_block raw = {&ops, &disk, HIGH_LBA + 128, 512, 0};
static const struct exo_block iso = {&ops, &cd, HIGH_LBA + 32, 2048, 1};

static unsigned calls(void)
{
    return disk.reads + disk.writes + disk.flushes + cd.reads + cd.writes + cd.flushes;
}

static void start(const struct exo_block *a, const struct exo_block *b)
{
    memset(&service, 0, sizeof service);
    memset(&disk, 0, sizeof disk);
    memset(&cd, 0, sizeof cd);
    memset(bounce, 0xa5, sizeof bounce);
    memset(cd.data, 0x5a, sizeof cd.data);
    assert(exo_ld16_storage_init(&service, GENERATION, a, b, scratch, bounce[0], bounce[1]));
    assert(service.next_sequence == 1 && !service.busy && !service.quarantined);
}

/* Independent byte-wise CRC32C oracle, including the CRC of a reply. */
static uint32_t crc(const uint8_t *p, size_t n)
{
    uint32_t v = UINT32_MAX;
    for (size_t i = 0; i < n; ++i) {
        v ^= p[i];
        for (int j = 0; j < 8; ++j)
            v = (v & 1) ? (v >> 1) ^ UINT32_C(0x82f63b78) : v >> 1;
    }
    return ~v;
}

static void put(unsigned word, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) request[word * 4 + i] = (uint8_t)(v >> (8 * i));
}

static void frame(uint32_t seq, unsigned op, unsigned dev, uint64_t lba, uint32_t count)
{
    const uint32_t bytes = dev ? 2048 : 512;
    put(0, 0x3153444c); put(1, 1);
    put(2, (uint32_t)GENERATION); put(3, GENERATION >> 32);
    put(4, seq); put(5, op); put(6, dev); put(7, seq & 1);
    put(8, (uint32_t)lba); put(9, lba >> 32); put(10, count); put(11, bytes);
    put(12, op == 2 && count <= 65536 / bytes ? crc(bounce[seq & 1], count * bytes) : 0);
    put(13, 0); put(14, 0); put(15, crc(request, 60));
}

static void reject(void)
{
    unsigned before = calls();
    uint32_t next = service.next_sequence;
    uint8_t old[64];
    memcpy(old, response, sizeof old);
    assert(!exo_ld16_storage_serve(&service, request, 64, response, 64));
    assert(next == service.next_sequence && before == calls());
    assert(!memcmp(response, old, sizeof old));
}

static void reply(unsigned status, uint32_t checksum)
{
    unsigned before = calls();
    uint8_t saved[64];
    memcpy(saved, request, 64);
    assert(exo_ld16_storage_serve(&service, request, 64, response, 64));
    assert(calls() == before + 1 && !service.busy);
    assert(!memcmp(response, "LDR1", 4) && !memcmp(response + 4, saved + 4, 44));
    assert(exo_cmd_get(response + 48) == checksum && exo_cmd_get(response + 52) == status);
    assert(!memcmp(response + 56, saved + 60, 4));
    assert(exo_cmd_get(response + 60) == crc(response, 60));
    assert(service.next_sequence == exo_cmd_get(saved + 16) + 1);
    memcpy(request, saved, 64);
    reject(); /* A request can be committed at most once, even on failure. */
}

static void test_binding(void)
{
    struct exo_ld16_storage s = {0};
    struct exo_block a = raw, b = iso;
    struct exo_block_ops broken = ops;
    assert(!exo_ld16_storage_init(&s, 0, &raw, &iso, scratch, bounce[0], bounce[1]));
    assert(!exo_ld16_storage_init(&s, 1, NULL, NULL, scratch, bounce[0], bounce[1]));
    assert(!exo_ld16_storage_init(&s, 1, &raw, &iso, scratch, NULL, bounce[1]));
    assert(!exo_ld16_storage_init(&s, 1, &raw, &iso, scratch, scratch + 1, bounce[1]));
    assert(!exo_ld16_storage_init(&s, 1, &raw, &iso, scratch, bounce[0], bounce[0]));
    assert(!exo_ld16_storage_init(&s, 1, &raw, &iso, (uint8_t *)&s, bounce[0], bounce[1]));
    assert(!exo_ld16_storage_init(&s, 1, &iso, &raw, scratch, bounce[0], bounce[1]));
    b.context = a.context;
    assert(!exo_ld16_storage_init(&s, 1, &a, &b, scratch, bounce[0], bounce[1]));
    b = iso; b.readonly = 0;
    assert(!exo_ld16_storage_init(&s, 1, &a, &b, scratch, bounce[0], bounce[1]));
    a.ops = &broken;
    broken.flush = NULL;
    assert(!exo_ld16_storage_init(&s, 1, &a, NULL, scratch, bounce[0], bounce[1]));
    broken = ops; broken.write = NULL;
    assert(!exo_ld16_storage_init(&s, 1, &a, NULL, scratch, bounce[0], bounce[1]));
    broken = ops; broken.read = NULL;
    assert(!exo_ld16_storage_init(&s, 1, &a, NULL, scratch, bounce[0], bounce[1]));
    a = raw; a.sectors = UINT64_MAX;
    assert(!exo_ld16_storage_init(&s, 1, &a, NULL, scratch, bounce[0], bounce[1]));
    assert(!s.generation && !s.next_sequence);
}

static void test_transfers(void)
{
    start(&raw, &iso);
    disk.mutate = 1;
    for (unsigned i = 0; i < 65536; ++i) bounce[1][i] = (uint8_t)i;
    frame(1, 2, 0, HIGH_LBA, 128);
    reply(0, 0);
    assert(disk.writes == 1 && disk.off == HIGH_LBA * 512 && disk.bytes == 65536);
    for (unsigned i = 0; i < 65536; ++i) assert(disk.data[i] == (uint8_t)i);
    assert(!exo_ld16_storage_init(&service, GENERATION, &raw, &iso, scratch, bounce[0], bounce[1]));
    frame(2, 1, 1, HIGH_LBA, 32);
    reply(0, crc(cd.data, sizeof cd.data));
    assert(cd.reads == 1 && cd.off == HIGH_LBA * 2048 && cd.bytes == 65536);
    assert(!memcmp(bounce[0], cd.data, 65536) && bounce[1][0] == 0);
    frame(3, 1, 0, HIGH_LBA, 128);
    reply(0, crc(disk.data, sizeof disk.data));
    assert(disk.reads == 1 && !memcmp(bounce[1], disk.data, 65536));
    frame(4, 3, 0, 0, 0);
    reply(0, 0);
    assert(disk.flushes == 1 && !cd.flushes);
    frame(5, 1, 1, iso.sectors - 1, 1);
    reply(0, crc(cd.data, 2048));
    assert(cd.off == (iso.sectors - 1) * 2048 && cd.bytes == 2048);
    assert(!memcmp(bounce[1], cd.data, 2048) && bounce[1][2048] == 0);
}

static void test_invalid(void)
{
    start(&raw, &iso);
    frame(1, 2, 0, 3, 1);
    assert(!exo_ld16_storage_serve(NULL, request, 64, response, 64));
    assert(!exo_ld16_storage_serve(&service, NULL, 64, response, 64));
    assert(!exo_ld16_storage_serve(&service, request, 64, NULL, 64));
    assert(!exo_ld16_storage_serve(&service, request, 63, response, 64));
    assert(!exo_ld16_storage_serve(&service, request, 64, response, 65));
    assert(!exo_ld16_storage_serve(&service, request, 64, request, 64));
    assert(!exo_ld16_storage_serve(&service, request, 64, scratch, 64));
    assert(!exo_ld16_storage_serve(&service, request, 64, bounce[0] + 1, 64));
    assert(!exo_ld16_storage_serve(&service, request, 64, (uint8_t *)&service, 64));
    assert(!exo_ld16_storage_serve(&service, request, 64, (uint8_t *)&raw, 64));
    bounce[1][511] ^= 1;
    reject(); /* Payload mismatch with an otherwise valid write. */
    static const uint32_t bad[][2] = {
        {0, 0}, {1, 2}, {2, 0}, {3, 0}, {4, 0}, {4, 3}, {4, UINT32_MAX},
        {5, 0}, {5, 4}, {6, 2}, {7, 0}, {7, 3}, {9, UINT32_MAX}, {10, 0},
        {10, 129}, {10, UINT32_MAX}, {11, 2048}, {12, 1}, {13, 1}, {14, 1}
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        frame(1, 1, 0, 3, 1);
        put(bad[i][0], bad[i][1]);
        put(15, crc(request, 60));
        reject();
    }
    frame(1, 1, 0, 0, 1); request[63] ^= 1; reject();
    frame(1, 1, 1, 0, 33); reject();
    frame(1, 1, 1, iso.sectors - 1, 2); reject();
    frame(1, 2, 0, raw.sectors, 1); reject();
    frame(1, 2, 0, 0, 129); reject();
    frame(1, 2, 1, 0, 1); reject();
    frame(1, 3, 1, 0, 0); reject();
    frame(1, 3, 0, 1, 0); reject();
    frame(1, 3, 0, 0, 1); reject();
    assert(!calls() && service.next_sequence == 1);
    frame(1, 2, 0, 0, 1); reply(0, 0);
    frame(1, 1, 1, 0, 1); reject();
    assert(disk.writes == 1 && calls() == 1);
}

static void test_single_device(void)
{
    struct exo_block ro = raw;
    ro.readonly = 1;
    start(&ro, NULL);
    frame(1, 1, 1, 0, 1); reject();
    frame(1, 2, 0, 0, 1); reject();
    frame(1, 3, 0, 0, 0); reject();
    frame(1, 1, 0, 0, 1); reply(0, crc(disk.data, 512));
    assert(disk.reads == 1 && calls() == 1);
    start(NULL, &iso);
    frame(1, 1, 0, 0, 1); reject();
    frame(1, 1, 1, 0, 1); reply(0, crc(cd.data, 2048));
    service.next_sequence = UINT32_MAX - 1;
    frame(UINT32_MAX - 1, 1, 1, 0, 1); reply(0, crc(cd.data, 2048));
    frame(UINT32_MAX, 1, 1, 0, 1); reject();
    frame(1, 1, 1, 0, 1); reject();
    assert(cd.reads == 2 && calls() == 2);
}

static void test_quarantine(void)
{
    for (unsigned op = 1; op <= 4; ++op) {
        start(&raw, &iso);
        disk.fail = cd.fail = op != 4;
        disk.reenter = op == 4;
        frame(1, op == 4 ? 2 : op, op == 1, 0, op == 3 ? 0 : 1);
        reply(1, 0);
        assert(service.quarantined && bounce[1][0] == 0xa5);
        assert(!exo_ld16_storage_init(&service, GENERATION, &raw, &iso,
                                      scratch, bounce[0], bounce[1]));
        frame(2, 1, 1, 0, 1); reject();
        frame(2, 2, 0, 0, 1); reject();
        frame(2, 3, 0, 0, 0); reject();
        assert(calls() == 1);
    }
}

int main(void)
{
    assert(crc((const uint8_t *)"123456789", 9) == UINT32_C(0xe3069283));
    test_binding();
    test_transfers();
    test_invalid();
    test_single_device();
    test_quarantine();
    puts("LD16 storage service: PASS");
    return 0;
}
