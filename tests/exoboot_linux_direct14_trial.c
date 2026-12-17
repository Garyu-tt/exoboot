/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/core/nyx_ab_confirm.h"
#include "../exoboot/remote/linux_direct14_assets.h"
#include "../exoboot/remote/linux_direct14_lab.h"

static unsigned observations;

static void check(const struct ab_state *state, uint32_t marker,
    int legacy_expected, int protected_a_expected)
{
#ifdef EXO_R228_PROFILE14_TRIAL_B
    const int expected = protected_a_expected;
    (void)legacy_expected;
#else
    const int expected = legacy_expected;
    (void)protected_a_expected;
#endif
    struct ab_state before = {0};
    if (state)
        before = *state;
    assert(linux_direct14_asset_trial_allowed(state, marker) == expected);
    assert(linux_direct14_lab_trial_allowed(state, marker) == expected);
    if (state)
        assert(!memcmp(state, &before, sizeof before));
    ++observations;
}

static struct ab_state confirmed(uint32_t slot, uint32_t sequence)
{
    struct ab_state state = {
        .magic = AB_MAGIC, .seq = sequence, .good = slot, .trial = AB_NONE
    };
    memset(state.digest[slot], 0x31 + slot, 32);
    state.checksum = ab_checksum(&state);
    assert(ab_valid(&state));
    return state;
}

int main(void)
{
    const uint8_t candidate[32] = {0x72};
    struct ab_state good_a = confirmed(0, 132), armed, first, second, rollback;
    check(NULL, 0xa1, 0, 0);
    check(&good_a, 0xa0, 0, 0);
    assert(ab_arm(&armed, &good_a, candidate));
    check(&armed, 0xa1, 0, 0); /* Activation is not a running trial. */
    assert(ab_attempt(&first, &armed));
    assert(first.tries == 1 && first.seq == 134);
    check(&first, 0xa1, 0, 1);
    check(&first, 0xa0, 0, 0); /* Actual running marker must match B. */
    check(&first, 0xb0, 0, 0);
    check(&first, UINT32_MAX, 0, 0);
    assert(!ab_auto_confirm_allowed(&first, 0xa1, 0u));

    assert(ab_attempt(&second, &first));
    check(&second, 0xa1, 0, 0); /* The second B boot is recovery only. */
    assert(!ab_auto_confirm_allowed(&second, 0xa1, 0u));
    assert(ab_rollback(&rollback, &second));
    assert(rollback.good == 0 && rollback.trial == AB_NONE);
    assert(!memcmp(rollback.digest[0], good_a.digest[0], 32));
    check(&rollback, 0xa0, 0, 0);

    struct ab_state corrupt = first;
    corrupt.checksum ^= 1;
    check(&corrupt, 0xa1, 0, 0);
    corrupt = first;
    memset(corrupt.digest[0], 0, 32);
    corrupt.checksum = ab_checksum(&corrupt);
    check(&corrupt, 0xa1, 0, 0); /* Confirmed A needs a journal digest. */
    corrupt = first;
    memset(corrupt.digest[1], 0, 32);
    corrupt.checksum = ab_checksum(&corrupt);
    check(&corrupt, 0xa1, 0, 0);
    corrupt = first;
    corrupt.seq = 0;
    corrupt.checksum = ab_checksum(&corrupt);
    check(&corrupt, 0xa1, 0, 0);
    corrupt = first;
    corrupt.tries = UINT32_MAX;
    corrupt.checksum = ab_checksum(&corrupt);
    check(&corrupt, 0xa1, 0, 0);

    /* The final legally armed trial still has both recovery transitions. */
    good_a = confirmed(0, UINT32_MAX - (AB_TRIES + 2u));
    assert(ab_arm(&armed, &good_a, candidate));
    assert(ab_attempt(&first, &armed));
    assert(first.seq == UINT32_MAX - 2u);
    check(&first, 0xa1, 0, 1);
    assert(ab_attempt(&second, &first));
    assert(ab_rollback(&rollback, &second));
    assert(rollback.seq == UINT32_MAX && rollback.good == 0);
    first.seq = UINT32_MAX - 1u;
    first.checksum = ab_checksum(&first);
    check(&first, 0xa1, 0, 0);
    first.seq = UINT32_MAX;
    first.checksum = ab_checksum(&first);
    check(&first, 0xa1, 0, 0);

    /* Original builds still admit either running A attempt with confirmed B. */
    const struct ab_state good_b = confirmed(1, 20);
    assert(ab_arm(&armed, &good_b, candidate));
    assert(ab_attempt(&first, &armed));
    check(&first, 0xa0, 1, 0);
    check(&first, 0xa1, 0, 0);
    assert(ab_attempt(&second, &first));
    check(&second, 0xa0, 1, 0);
    assert(!ab_auto_confirm_allowed(&second, 0xa0, 0u));
    assert(ab_rollback(&rollback, &second));
    check(&rollback, 0xa1, 0, 0);

    printf("Profile14 shared trial policy: %u observations PASS\n", observations);
    return 0;
}
