/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/core/linux_direct16_ipl_trace.h"
#include <assert.h>
#include <stdio.h>

enum { MARK_B = 0xa1 };

static void put32(uint8_t *p, uint32_t x)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(x >> (8*i));
}

/* Independent byte-oriented checksum to exercise malformed but intact frames. */
static void seal(uint8_t *p)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < 60; ++i) hash = (hash ^ p[i]) * 16777619u;
    put32(p + 60, hash);
}

static void reject(const uint8_t *p, const struct ab_state *state, uint32_t marker)
{
    uint32_t rails[] = {11, 12, 13, 14};
    assert(!exo_ld16_ipl_read(p, state, marker, rails));
    for (unsigned i = 0; i < 4; ++i) assert(rails[i] == 11 + i);
}

int main(void)
{
    struct ab_state good = {.magic=AB_MAGIC, .seq=118, .trial=AB_NONE,
                            .digest={{1}}}, arm, first, second, bad;
    const uint8_t candidate[32] = {2};
    good.checksum = ab_checksum(&good);
    assert(ab_arm(&arm, &good, candidate));
    assert(ab_attempt(&first, &arm) && ab_attempt(&second, &first));

    /* Unaligned base and sentinels around the complete 192..255 interval. */
    uint8_t buf[258], saved[258], *base = buf + 1, *wire = base + 192;
    memset(buf, 0xa5, sizeof buf);
    struct exo_ld16_ipl_samples samples = {0};
    const uint32_t status[] = {0x200, 1, 0x8000, 0x4000};
    const uint32_t expected[] = {0, 1, 2, 4};
    for (unsigned i = 0; i < 4; ++i)
        exo_ld16_ipl_sample(&samples, i, status[i], status[i]);
    assert(exo_ld16_ipl_publish(base, &first, MARK_B, &samples));
    assert(!memcmp(wire, "IPL1", 4));
    for (unsigned i = 0; i <= 192; ++i) assert(buf[i] == 0xa5);
    assert(buf[257] == 0xa5);
    memcpy(saved, buf, sizeof buf);
    seal(wire);
    uint32_t rails[4];
    assert(exo_ld16_ipl_read(base, &first, MARK_B, rails));
    assert(!memcmp(rails, expected, sizeof rails) && !memcmp(buf, saved, sizeof buf));
    assert(!exo_ld16_ipl_read(base, &first, MARK_B, NULL));
    reject(NULL, &first, MARK_B);
    reject(base, NULL, MARK_B);
    reject(base, &first, 0xa0);
    reject(base, &good, 0xa0);
    reject(base, &arm, MARK_B);
    reject(base, &second, MARK_B);
    assert(!exo_ld16_ipl_publish(base, &second, MARK_B, &samples));
    bad = first;
    bad.good = 1;
    bad.trial = 0;
    bad.checksum = ab_checksum(&bad);
    assert(ab_trial_running(&bad, 0xa0));
    assert(!exo_ld16_ipl_publish(base, &bad, 0xa0, &samples));
    assert(!memcmp(buf, saved, sizeof buf));
    bad = first;
    ++bad.seq;
    reject(base, &bad, MARK_B);
    bad.checksum = ab_checksum(&bad);
    reject(base, &bad, MARK_B);
    bad = first;
    ++bad.digest[1][0];
    bad.checksum = ab_checksum(&bad);
    reject(base, &bad, MARK_B);

    for (unsigned bit = 0; bit < 512; ++bit) {
        wire[bit/8] ^= 1u << (bit%8);
        reject(base, &first, MARK_B);
        memcpy(buf, saved, sizeof buf);
    }
    for (unsigned word = 0; word < 15; ++word) {
        wire[word*4] ^= 1;
        seal(wire);
        reject(base, &first, MARK_B);
        memcpy(buf, saved, sizeof buf);
    }
    put32(wire + 52, 8);
    put32(wire + 56, 8);
    seal(wire);
    reject(base, &first, MARK_B);

    for (unsigned fault = 0; fault < 4; ++fault) {
        struct exo_ld16_ipl_samples invalid = {0};
        assert(exo_ld16_ipl_publish(base, &first, MARK_B, &samples));
        for (unsigned i = 0; i < 4; ++i) {
            if (i == 2 && fault == 0) continue;
            if (i == 2 && fault == 1) exo_ld16_ipl_sample(&invalid, i, 0, 0);
            uint32_t raw = i == 2 && fault == 2 ? UINT32_MAX : 0;
            exo_ld16_ipl_sample(&invalid, i, raw, i == 2 && fault == 3 ? 0x200 : raw);
        }
        assert(!exo_ld16_ipl_publish(base, &first, MARK_B, &invalid));
        reject(base, &first, MARK_B);
    }
    puts("LD16 IPL trace: first B, rail order, sample failures, stale identity, integrity and bounds PASS");
    return 0;
}
