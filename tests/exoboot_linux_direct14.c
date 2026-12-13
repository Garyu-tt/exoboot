#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/linux_direct14.h"

static void make_valid_snapshot(uint32_t *snapshot, uint32_t high_water)
{
    memset(snapshot, 0, LINUX_DIRECT14_SNAPSHOT_BYTES);
    memcpy(snapshot, linux_direct14_expected_report,
           sizeof linux_direct14_expected_report);
    assert(linux_direct14_write_inputs(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS));
    snapshot[LINUX_DIRECT14_RT_STATE] =
        LINUX_DIRECT14_RUNTIME_STOP_REQUESTED;
    snapshot[LINUX_DIRECT14_RT_CURRENT_EL] =
        LINUX_DIRECT14_SWITCH_CURRENT_EL;
    snapshot[LINUX_DIRECT14_RT_STACK_LEASE] =
        LINUX_DIRECT14_STACK_LEASE_BYTES;
    snapshot[LINUX_DIRECT14_RT_STACK_USABLE] =
        LINUX_DIRECT14_STACK_USABLE_BYTES;
    snapshot[LINUX_DIRECT14_RT_STACK_HIGH_WATER] = high_water;
    snapshot[LINUX_DIRECT14_RT_STACK_GUARD_OK] = 1;
    snapshot[LINUX_DIRECT14_RT_STATUS] = LINUX_DIRECT14_STATUS_PASS;
    snapshot[LINUX_DIRECT14_RT_REPORT_CRC32C] =
        LINUX_DIRECT14_REPORT_CRC32C;
    snapshot[LINUX_DIRECT14_STOP_WORD] = LINUX_DIRECT14_STOP_VALUE;
}

int main(void)
{
    uint32_t accepted[LINUX_DIRECT14_SNAPSHOT_WORDS];
    uint32_t sample[LINUX_DIRECT14_SNAPSHOT_WORDS];
    static const uint32_t crc_vector[] = {
        UINT32_C(0x34333231), UINT32_C(0x38373635)
    };

    assert(LINUX_DIRECT14_RUNTIME_END == UINT32_C(0xb0400000));
    assert(LINUX_DIRECT14_KERNEL_END == UINT32_C(0xb5088200));
    assert(LINUX_DIRECT14_INITRAMFS_END == UINT32_C(0xb51000d1));
    assert(LINUX_DIRECT14_GUEST_END == UINT32_C(0xea000000));
    assert(LINUX_DIRECT14_STOP_ADDRESS == UINT32_C(0xb0201220));
    assert(linux_direct14_crc32c(NULL, 0) == 0);
    assert(linux_direct14_crc32c(NULL, 1) == 0);
    assert(linux_direct14_crc32c(crc_vector, 2) ==
        UINT32_C(0x6087809a));
    assert(linux_direct14_crc32c(linux_direct14_expected_report,
        LINUX_DIRECT14_REPORT_CRC_WORD) == LINUX_DIRECT14_REPORT_CRC32C);

    memset(sample, 0xa5, sizeof sample);
    assert(!linux_direct14_write_inputs(NULL,
        LINUX_DIRECT14_SNAPSHOT_WORDS));
    assert(!linux_direct14_write_inputs(sample,
        LINUX_DIRECT14_SNAPSHOT_WORDS - 1));
    assert(sample[LINUX_DIRECT14_INPUT_WORD] == UINT32_C(0xa5a5a5a5));
    assert(linux_direct14_write_inputs(sample,
        LINUX_DIRECT14_SNAPSHOT_WORDS));
    assert(sample[LINUX_DIRECT14_INPUT_WORD - 1] == UINT32_C(0xa5a5a5a5));
    assert(sample[LINUX_DIRECT14_STOP_WORD] == UINT32_C(0xa5a5a5a5));
    assert(!memcmp(sample + LINUX_DIRECT14_INPUT_WORD,
        linux_direct14_expected_input, sizeof linux_direct14_expected_input));

    make_valid_snapshot(accepted, UINT32_C(121840));
    assert(linux_direct14_check_snapshot_content(accepted,
        LINUX_DIRECT14_SNAPSHOT_WORDS) == LINUX_DIRECT14_CHECK_PASS);
    assert(linux_direct14_verify_snapshot_content(accepted,
        LINUX_DIRECT14_SNAPSHOT_WORDS));
    assert(!linux_direct14_verify_snapshot_content(NULL,
        LINUX_DIRECT14_SNAPSHOT_WORDS));
    assert(!linux_direct14_verify_snapshot_content(accepted,
        LINUX_DIRECT14_SNAPSHOT_WORDS - 1));
    assert(!linux_direct14_verify_snapshot_content(accepted,
        LINUX_DIRECT14_SNAPSHOT_WORDS + 1));

    make_valid_snapshot(sample, 1);
    assert(linux_direct14_verify_snapshot_content(sample,
        LINUX_DIRECT14_SNAPSHOT_WORDS));
    make_valid_snapshot(sample, LINUX_DIRECT14_STACK_USABLE_BYTES);
    assert(linux_direct14_verify_snapshot_content(sample,
        LINUX_DIRECT14_SNAPSHOT_WORDS));

    /* Every core-report word is independently fail closed. */
    for (size_t word = 0; word < LINUX_DIRECT14_REPORT_WORDS; ++word) {
        memcpy(sample, accepted, sizeof sample);
        sample[word] ^= UINT32_C(1);
        assert(!linux_direct14_verify_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS));
        assert(linux_direct14_check_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS) ==
            LINUX_DIRECT14_CHECK_REPORT_CRC);
    }

    /* A forged but internally consistent CRC cannot bless a changed report. */
    for (size_t word = 0; word < LINUX_DIRECT14_REPORT_CRC_WORD; ++word) {
        memcpy(sample, accepted, sizeof sample);
        sample[word] ^= UINT32_C(1);
        sample[LINUX_DIRECT14_REPORT_CRC_WORD] = linux_direct14_crc32c(
            sample, LINUX_DIRECT14_REPORT_CRC_WORD);
        assert(linux_direct14_check_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS) ==
            LINUX_DIRECT14_CHECK_REPORT_WORD);
        assert(!linux_direct14_verify_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS));
    }

    for (size_t word = LINUX_DIRECT14_REPORT_PADDING_WORD;
         word < LINUX_DIRECT14_INPUT_WORD; ++word) {
        memcpy(sample, accepted, sizeof sample);
        sample[word] = 1;
        assert(linux_direct14_check_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS) ==
            LINUX_DIRECT14_CHECK_REPORT_PADDING);
    }

    for (size_t word = LINUX_DIRECT14_INPUT_WORD;
         word < LINUX_DIRECT14_RUNTIME_WORD; ++word) {
        memcpy(sample, accepted, sizeof sample);
        sample[word] ^= UINT32_C(1);
        assert(linux_direct14_check_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS) ==
            LINUX_DIRECT14_CHECK_INPUT_WORD);
    }

    for (size_t word = LINUX_DIRECT14_RUNTIME_WORD;
         word < LINUX_DIRECT14_STOP_WORD; ++word) {
        memcpy(sample, accepted, sizeof sample);
        if (word == LINUX_DIRECT14_RT_STACK_HIGH_WATER)
            sample[word] = 0;
        else
            sample[word] ^= UINT32_C(1);
        assert(linux_direct14_check_snapshot_content(sample,
            LINUX_DIRECT14_SNAPSHOT_WORDS) ==
            LINUX_DIRECT14_CHECK_RUNTIME_WORD);
    }
    memcpy(sample, accepted, sizeof sample);
    sample[LINUX_DIRECT14_RT_STACK_HIGH_WATER] =
        LINUX_DIRECT14_STACK_USABLE_BYTES + 1;
    assert(linux_direct14_check_snapshot_content(sample,
        LINUX_DIRECT14_SNAPSHOT_WORDS) ==
        LINUX_DIRECT14_CHECK_RUNTIME_WORD);

    memcpy(sample, accepted, sizeof sample);
    sample[LINUX_DIRECT14_STOP_WORD] ^= UINT32_C(1);
    assert(linux_direct14_check_snapshot_content(sample,
        LINUX_DIRECT14_SNAPSHOT_WORDS) ==
        LINUX_DIRECT14_CHECK_STOP_WORD);

    puts("Linux direct profile14 fixed ABI and strict snapshot verifier: PASS");
    return 0;
}
