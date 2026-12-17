/* SPDX-License-Identifier: GPL-2.0-only */
#include "../bdk/usb/meapi_linux_direct16_sd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Each sample can change independently. T=ticks, B=busy, F=flags, C=card,
 * E=eligible, Q=ready, D=retire. The fake card goes off only on success. */
static const char success[] = "TBFCEQECBFDBFCT";
static char calls[32];
static unsigned pos, fault;
static uint32_t flip;
static int stopped, failure;
static struct ld16_sd_probe probe;
static const struct exo_ld16_release released = {
    .current=17, .released=17, .first_busy=2, .last_busy=2, .first_flags=7, .last_flags=7
};
static uint8_t wire[48];

static uint32_t sample(char op, uint32_t value)
{
    assert(pos + 1 < sizeof calls);
    calls[pos++] = op;
    calls[pos] = 0;
    return pos == fault ? value ^ flip : value;
}

static uint32_t ticks(void) { return sample('T', pos ? 0x01020340 : 0x01020304); }
static uint32_t busy(void) { return sample('B', stopped ? 0 : 2); }
static uint32_t flags(void) { return sample('F', 7); }
static uint32_t card(void) { return sample('C', stopped ? 0x100 : 0x1c1); }
static int gate(char op)
{
    sample(op, 0);
    assert(!stopped);
    assert(probe.result == (pos == 5 ? 0u : LD16_SD_UNCERTAIN));
    return pos == fault ? failure : 1;
}
static int eligible(void) { return gate('E'); }
static int ready(void) { return gate('Q'); }
static int retire(void)
{
    int result = gate('D');
    stopped = result == 1;
    return result;
}
static const struct ld16_sd_ops ops = { ticks, busy, flags, card, eligible, ready, retire };

static uint32_t trial(void)
{
    struct ab_state base = { .magic=AB_MAGIC, .seq=40, .good=0, .trial=AB_NONE,
                             .digest={{1}} }, armed, first, next;
    const uint8_t digest[32] = {2};
    base.checksum = ab_checksum(&base);
    assert(!ld16_sd_trial_sequence(NULL, 0xa1));
    assert(!ld16_sd_trial_sequence(&base, 0xa1));
    assert(ab_arm(&armed, &base, digest));
    assert(!ld16_sd_trial_sequence(&armed, 0xa1));
    assert(ab_attempt(&first, &armed));
    assert(!ld16_sd_trial_sequence(&first, 0xa0));
    assert(ld16_sd_trial_sequence(&first, 0xa1) == 42);
    assert(ab_attempt(&next, &first) && !ld16_sd_trial_sequence(&next, 0xa1));
    assert(ab_rollback(&next, &first) && !ld16_sd_trial_sequence(&next, 0xa1));
    assert(ab_confirm(&next, &first, &first) && !ld16_sd_trial_sequence(&next, 0xa1));
    next = first;
    next.good = 1;
    next.trial = 0;
    next.checksum = ab_checksum(&next);
    assert(ab_trial_running(&next, 0xa0) && !ld16_sd_trial_sequence(&next, 0xa0));
    next = first;
    next.checksum ^= 1;
    assert(!ld16_sd_trial_sequence(&next, 0xa1));
    for (unsigned i = 0; i <= 2; ++i) {
        next.seq = UINT32_MAX - i;
        next.checksum = ab_checksum(&next);
        assert(ld16_sd_trial_sequence(&next, 0xa1) == (i == 2 ? next.seq : 0u));
    }
    return ld16_sd_trial_sequence(&first, 0xa1);
}

static void absent(uint32_t current)
{
    memset(wire, 0x5a, sizeof wire);
    assert(!ld16_sd_report(&probe, current, wire, sizeof wire));
    for (size_t i = 0; i < sizeof wire; ++i) assert(wire[i] == 0x5a);
}

static void reserve(unsigned step, uint32_t mask, int error)
{
    probe = (struct ld16_sd_probe){ .sequence=42 };
    pos = stopped = 0;
    fault = step;
    flip = mask;
    failure = error;
    assert(ld16_sd_reserve(&probe, 1, 42, 17));
    assert(!ld16_sd_reserve(&probe, 1, 42, 18) && probe.session == 17);
    absent(18);
}

static void consumed(void)
{
    unsigned count = pos;
    assert(!ld16_sd_released(&probe, &released));
    assert(!ld16_sd_reserve(&probe, 1, 42, 17));
    assert(!ld16_sd_run(&probe, &released, &ops) && pos == count);
    absent(0);
    absent(17);
    absent(19);
}

static void refused(const struct exo_ld16_release *r, int reached_gate)
{
    assert(ld16_sd_run(&probe, r, &ops));
    assert(probe.result == LD16_SD_REFUSED && !stopped);
    assert(!strcmp(calls, reached_gate ? "TBFCEBFCT" : "TBFCBFCT"));
    consumed();
    if ((probe.busy_before & ~UINT32_C(31)) || (probe.flags_before & ~UINT32_C(7)) ||
        (probe.sd_before & ~UINT32_C(0x1ff))) {
        absent(18);
    } else {
        assert(ld16_sd_report(&probe, 18, wire, sizeof wire) == sizeof wire);
        assert(exo_cmd_get(wire + 12) == 2 && exo_cmd_get(wire + 44) == 0x1c1);
    }
}

static void uncertain(unsigned count)
{
    assert(!ld16_sd_run(&probe, &released, &ops));
    assert(probe.result == LD16_SD_UNCERTAIN);
    assert(pos == count && !strncmp(calls, success, count));
    consumed();
    absent(18);
}

int main(int argc, char **argv)
{
    for (unsigned i = 0; i < 2; ++i) {
        probe.sequence = UINT32_MAX - i;
        assert(!ld16_sd_reserve(&probe, 1, probe.sequence, 17));
        assert(!probe.session);
    }
    probe.sequence = trial();
    assert(!ld16_sd_reserve(NULL, 1, 42, 17));
    assert(!ld16_sd_reserve(&probe, 0, 42, 17));
    assert(!ld16_sd_reserve(&probe, 1, 0, 17));
    assert(!ld16_sd_reserve(&probe, 1, 41, 17));
    assert(!ld16_sd_reserve(&probe, 1, 42, 0));
    assert(!ld16_sd_reserve(&probe, 1, 42, UINT32_MAX));
    assert(!ld16_sd_run(&probe, &released, &ops) && !pos);
    assert(ld16_sd_reserve(&probe, 1, 42, 17));
    assert(!ld16_sd_run(NULL, &released, &ops));
    assert(!ld16_sd_run(&probe, &released, NULL));
#define MISSING(member) do { struct ld16_sd_ops bad = ops; bad.member = NULL; \
    assert(!ld16_sd_run(&probe, &released, &bad) && !pos); } while (0)
    MISSING(ticks); MISSING(busy); MISSING(flags); MISSING(card);
    MISSING(eligible); MISSING(ready); MISSING(retire);
#undef MISSING
    assert(ld16_sd_released(&probe, &released));
    assert(ld16_sd_run(&probe, &released, &ops));
    assert(!strcmp(calls, success) && stopped && probe.result == LD16_SD_RETIRED);
    consumed();
    assert(!ld16_sd_report(NULL, 18, wire, sizeof wire));
    assert(!ld16_sd_report(&probe, 18, NULL, sizeof wire));
    assert(!ld16_sd_report(&probe, 18, wire, sizeof wire - 1));
    uint8_t positive[48];
    assert(ld16_sd_report(&probe, 18, positive, sizeof positive) == sizeof positive);
    const uint32_t expected[] = {1,42,17,1,0x01020304,0x01020340,2,0,7,7,0x1c1,0x100};
    for (size_t i = 0; i < sizeof positive; ++i)
        assert(positive[i] == (uint8_t)(expected[i/4] >> (8*(i%4))));
    /* Revalidate the whole retirement transition before publishing it. */
    uint32_t *masks[] = {&probe.busy_before, &probe.busy_after, &probe.flags_before,
                         &probe.flags_after, &probe.sd_before, &probe.sd_after};
    for (size_t i = 0; i < sizeof masks / sizeof *masks; ++i) {
        for (unsigned bit = 0; bit < 32; ++bit) {
            *masks[i] ^= UINT32_C(1) << bit;
            absent(18);
            *masks[i] ^= UINT32_C(1) << bit;
        }
    }

    reserve(0, 0, 0);
    refused(NULL, 0);
    /* A complete old record is still stale. A failed teardown invalidates
     * even a previous good observation in the same session. */
    struct exo_ld16_release old = released;
    old.current = old.released = 16;
    reserve(0, 0, 0);
    refused(&old, 0);
    for (int was_running = 0; was_running <= 1; ++was_running) {
        reserve(0, 0, 0);
        old = released;
        exo_ld16_release_record(&old, was_running, !was_running, 0, busy, flags);
        assert(!old.released && !pos);
        refused(&old, 0);
    }
    for (unsigned i = 0; i < 6; ++i) {
        struct exo_ld16_release r = released;
        uint32_t *field[] = {&r.current, &r.released, &r.first_busy, &r.last_busy,
                             &r.first_flags, &r.last_flags};
        for (unsigned j = 0; j < 32; ++j) {
            reserve(0, 0, 0);
            r = released;
            *field[i] ^= UINT32_C(1) << j;
            refused(&r, 0);
        }
        reserve(0, 0, 0);
        r = released;
        *field[i] = 0;
        refused(&r, 0);
    }
    for (unsigned step = 2; step <= 14; ++step) {
        if (strchr("EQD", success[step - 1])) {
            for (int rc = -1; rc <= 2; ++rc) {
                if (rc == 1) continue;
                reserve(step, 0, rc);
                if (step == 5) refused(&released, 1);
                else uncertain(step);
            }
        } else {
            for (unsigned bit = 0; bit < 32; ++bit) {
                reserve(step, UINT32_C(1) << bit, 0);
                if (step <= 4) refused(&released, 0);
                else uncertain(step <= 10 ? step : 15);
            }
        }
    }
    if (argc == 2 && !strcmp(argv[1], "--emit"))
        return fwrite(positive, 1, sizeof positive, stdout) != sizeof positive;
    puts("LD16 SD trial passed (synthetic callbacks)");
    return 0;
}
