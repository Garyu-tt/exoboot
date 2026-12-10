/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../bootloader/skrillex_r228_profile13_layout.h"

static void expect_result(
    const struct skr_r228_profile13_layout_inputs *inputs,
    enum skr_r228_profile13_layout_result expected)
{
    assert(skr_r228_profile13_layout_validate(inputs) == expected);
}

int main(void)
{
    unsigned char digest[32];
    struct skr_r228_profile13_layout_inputs inputs = {
        .runtime_address = SKR_R228_PROFILE13_RUNTIME_BEGIN,
        .runtime_size = SKR_R228_PROFILE13_RUNTIME_SIZE,
        .bundle_address = SKR_R228_PROFILE13_BUNDLE_BEGIN,
        .bundle_size = SKR_R228_PROFILE13_BUNDLE_SIZE,
        .bundle_sha256 = digest,
        .external_aperture_address = SKR_R228_PROFILE13_APERTURE_BEGIN,
        .external_aperture_size = SKR_R228_PROFILE13_APERTURE_SIZE,
        .ram_disk_exclusive = 1,
        .storage_dma_quiesced = 1,
        .payload_chainloader_inactive = 1,
    };
    unsigned negative_cases = 0;

    memcpy(digest, skr_r228_profile13_bundle_sha256, sizeof digest);
    expect_result(&inputs, SKR_R228_PROFILE13_LAYOUT_VALID);
    assert(SKR_R228_PROFILE13_BUNDLE_BEGIN +
           SKR_R228_PROFILE13_BUNDLE_CAPACITY == UINT64_C(0xb8000000));
    assert(SKR_R228_PROFILE13_RUNTIME_BEGIN +
           SKR_R228_PROFILE13_RUNTIME_SIZE ==
           SKR_R228_PROFILE13_RUNTIME_END);
    assert(SKR_R228_PROFILE13_APERTURE_BEGIN +
           SKR_R228_PROFILE13_APERTURE_SIZE ==
           SKR_R228_PROFILE13_APERTURE_END);

    expect_result(NULL, SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    ++negative_cases;

#define EXPECT(member, replacement, result) do { \
        struct skr_r228_profile13_layout_inputs bad = inputs; \
        bad.member = (replacement); \
        expect_result(&bad, (result)); \
        ++negative_cases; \
    } while (0)

    EXPECT(bundle_sha256, NULL,
           SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    EXPECT(runtime_size, SKR_R228_PROFILE13_RUNTIME_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(bundle_size, SKR_R228_PROFILE13_BUNDLE_SIZE + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(external_aperture_size,
           SKR_R228_PROFILE13_APERTURE_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(runtime_address, inputs.runtime_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(bundle_address, inputs.bundle_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(external_aperture_address,
           inputs.external_aperture_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(runtime_address, UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    EXPECT(bundle_address, UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    EXPECT(external_aperture_address,
           UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    EXPECT(runtime_address, SKR_R228_PROFILE13_BUNDLE_BEGIN,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(bundle_address, SKR_R228_PROFILE13_APERTURE_BEGIN,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(external_aperture_address, SKR_R228_PROFILE13_BUNDLE_BEGIN,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(runtime_address, UINT64_C(0x80e00000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(runtime_address, UINT64_C(0x81000000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(runtime_address, UINT64_C(0x81f00000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(bundle_address, UINT64_C(0xb3000000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(bundle_address, UINT64_C(0xb8000000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(external_aperture_address, UINT64_C(0xdd000000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(external_aperture_address, UINT64_C(0xe5100000),
           SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE);
    EXPECT(ram_disk_exclusive, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(ram_disk_exclusive, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(storage_dma_quiesced, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(storage_dma_quiesced, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(payload_chainloader_inactive, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(payload_chainloader_inactive, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
#undef EXPECT

    digest[17] ^= 1u;
    expect_result(&inputs,
                  SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH);
    digest[17] ^= 1u;
    ++negative_cases;
    expect_result(&inputs, SKR_R228_PROFILE13_LAYOUT_VALID);

    printf("R228 profile13 proposed 128MiB physical lease: PASS "
           "(%u negative cases); layout only, no hardware or boot claim\n",
           negative_cases);
    return 0;
}
