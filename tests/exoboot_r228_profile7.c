#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/r228_profile7.h"

int main(void)
{
    static const char transcript[] =
        "../systemd/src/boot/boot.c:3469@run: No loader found. "
        "Configuration files in \\loader\\entries\\*.conf are needed.\r\n";
    static const uint8_t snapshot_sha[32] = {
        0xfd,0x55,0x80,0xd4,0xc5,0x38,0x30,0x8b,
        0xc4,0x8e,0x09,0x07,0x40,0x5e,0x72,0xf8,
        0xe2,0x58,0xef,0x06,0x60,0xcc,0x90,0x18,
        0x31,0x2b,0xc2,0x52,0x7a,0xcd,0x23,0x5d
    };
    uint32_t sample[R228_PROFILE7_MAILBOX_WORDS];

    assert(R228_PROFILE7_VERSION == 2);
    assert(R228_PROFILE7_TIMEOUT_MS == 30000);
    assert(r228_profile7_start_request_allowed(12, 2, 30000));
    assert(!r228_profile7_start_request_allowed(4, 2, 30000));
    assert(!r228_profile7_start_request_allowed(16, 2, 30000));
    assert(!r228_profile7_start_request_allowed(12, 1, 30000));
    assert(!r228_profile7_start_request_allowed(12, 2, 15000));
    assert(!r228_profile7_start_request_allowed(12, 3, 30000));
    assert(!r228_profile7_start_request_allowed(12, 2, 45000));
    assert(sizeof r228_profile7_expected == 1280);
    assert(sizeof transcript - 1 == 113);
    assert(r228_profile7_expected[128] == sizeof transcript - 1);
    assert(!memcmp(r228_profile7_expected + 129, transcript,
                   sizeof transcript - 1));
    assert(!memcmp(r228_profile7_snapshot_sha256, snapshot_sha,
                   sizeof snapshot_sha));
    assert(r228_profile7_expected[18] == 12);
    assert(r228_profile7_expected[28] == UINT32_C(0x400));
    assert(r228_profile7_expected[30] == 1);
    assert(r228_profile7_verify(r228_profile7_expected,
                                R228_PROFILE7_MAILBOX_WORDS));
    assert(!r228_profile7_verify(NULL, R228_PROFILE7_MAILBOX_WORDS));
    assert(!r228_profile7_verify(r228_profile7_expected,
                                 R228_PROFILE7_MAILBOX_WORDS - 1));
    assert(r228_profile7_trial_allowed(1, 0, UINT32_C(0xa0)));
    for (uint32_t good = 0; good < 3; ++good)
        for (uint32_t trial = 0; trial < 3; ++trial)
            for (uint32_t marker = UINT32_C(0x9f); marker <= UINT32_C(0xa2); ++marker)
                if (good != 1 || trial != 0 || marker != UINT32_C(0xa0))
                    assert(!r228_profile7_trial_allowed(good, trial, marker));

    memcpy(sample, r228_profile7_expected, sizeof sample);
    for (unsigned i = 0; i < R228_PROFILE7_MAILBOX_WORDS; ++i) {
        sample[i] ^= UINT32_C(1);
        assert(!r228_profile7_verify(sample, R228_PROFILE7_MAILBOX_WORDS));
        sample[i] ^= UINT32_C(1);
    }

    puts("R228 profile7 exact 320-word checkpoint PASS");
    return 0;
}
