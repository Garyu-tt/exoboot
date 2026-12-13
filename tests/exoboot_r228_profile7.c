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
        0xc4,0x39,0xc7,0xa4,0x86,0x7a,0x85,0x80,
        0xd6,0x4f,0x62,0xd5,0x32,0x6f,0x7a,0xa9,
        0xb8,0x8e,0x98,0xa9,0x3b,0x02,0x0a,0x04,
        0xf8,0x1d,0x6d,0x68,0x4e,0xba,0x70,0xad
    };
    uint32_t sample[R228_PROFILE7_MAILBOX_WORDS];

    assert(sizeof r228_profile7_expected == 1280);
    assert(sizeof transcript - 1 == 113);
    assert(r228_profile7_expected[128] == sizeof transcript - 1);
    assert(!memcmp(r228_profile7_expected + 129, transcript,
                   sizeof transcript - 1));
    assert(!memcmp(r228_profile7_snapshot_sha256, snapshot_sha,
                   sizeof snapshot_sha));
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
