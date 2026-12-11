/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../bootloader/skrillex_r228_profile13_layout.h"

#define MAILBOX_SENTINEL UINT32_C(0xa5a5a5a5)

_Static_assert(SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE == 17641760u,
               "canonical bundle pin changed");
_Static_assert(SKR_R228_PROFILE13_PRODUCTION_NOKASLR_BUNDLE_SIZE == 17641840u,
               "production-nokaslr bundle pin changed");
_Static_assert(SKR_R228_PROFILE13_LOADER_SIZE == 160256u,
               "profile13 loader pin changed");
_Static_assert(SKR_R228_PROFILE13_NUMBER == 13u,
               "profile13 number changed");
_Static_assert(SKR_R228_PROFILE13_BUNDLE_BEGIN == UINT64_C(0xb4000000),
               "profile13 bundle address changed");
_Static_assert(SKR_R228_PROFILE13_APERTURE_BEGIN == UINT64_C(0xe5000000),
               "profile13 aperture address changed");
_Static_assert(SKR_R228_PROFILE13_APERTURE_SIZE == 0x08000000u,
               "profile13 aperture size changed");
_Static_assert(SKR_R228_PROFILE13_MAILBOX_WORDS > 327u,
               "profile13 mailbox must include word 327");

static const unsigned char expected_canonical_digest[32] = {
    0x7b, 0x38, 0xb6, 0xf5, 0x3a, 0x7f, 0xdf, 0x70,
    0x8e, 0xc5, 0xec, 0x7e, 0xdb, 0x58, 0x08, 0x29,
    0x26, 0xe8, 0x2e, 0xef, 0x55, 0x87, 0xe0, 0xb9,
    0x54, 0xc8, 0xf3, 0x44, 0x32, 0x0b, 0x78, 0x2f
};

static const unsigned char expected_production_nokaslr_digest[32] = {
    0x47, 0xbe, 0xf7, 0xf9, 0x4a, 0x30, 0x44, 0x68,
    0xa5, 0x63, 0x13, 0x98, 0xf5, 0x65, 0xe6, 0x73,
    0x4b, 0x8c, 0x83, 0x75, 0x4d, 0x0f, 0xc0, 0x0c,
    0x39, 0x93, 0x11, 0xfe, 0x8b, 0xf3, 0xa4, 0x9a
};

static void expect_result(
    const struct skr_r228_profile13_layout_inputs *inputs,
    enum skr_r228_profile13_layout_result expected)
{
    assert(skr_r228_profile13_layout_validate(inputs) == expected);
}

static int is_prepare_word(size_t index)
{
    return index == 16u || index == 33u ||
           (index >= 320u && index <= 327u);
}

static void reset_mailbox(volatile uint32_t *mailbox, size_t words)
{
    size_t index;
    for (index = 0; index < words; ++index)
        mailbox[index] = MAILBOX_SENTINEL;
}

static void assert_mailbox_untouched(
    const volatile uint32_t *mailbox, size_t words)
{
    size_t index;
    for (index = 0; index < words; ++index)
        assert(mailbox[index] == MAILBOX_SENTINEL);
}

static void assert_only_prepare_words_changed(
    const volatile uint32_t *mailbox, size_t words)
{
    size_t index;
    for (index = 0; index < words; ++index)
        if (!is_prepare_word(index))
            assert(mailbox[index] == MAILBOX_SENTINEL);
}

static uint64_t mailbox_pair(
    const volatile uint32_t *mailbox, size_t low_index)
{
    return (uint64_t)mailbox[low_index] |
           (uint64_t)mailbox[low_index + 1u] << 32;
}

static void expect_prepare_success(
    const struct skr_r228_profile13_layout_inputs *inputs,
    volatile uint32_t *mailbox, size_t mailbox_words)
{
    reset_mailbox(mailbox, mailbox_words);
    expect_result(inputs, SKR_R228_PROFILE13_LAYOUT_VALID);
    assert(skr_r228_profile13_prepare(inputs, mailbox, mailbox_words) ==
           SKR_R228_PROFILE13_LAYOUT_VALID);
    assert(mailbox[16] == SKR_R228_PROFILE13_LOADER_SIZE);
    assert(mailbox[33] == SKR_R228_PROFILE13_NUMBER);
    assert(mailbox_pair(mailbox, 320) == inputs->bundle_address);
    assert(mailbox_pair(mailbox, 322) == (uint64_t)inputs->bundle_size);
    assert(mailbox_pair(mailbox, 324) ==
           inputs->external_aperture_address);
    assert(mailbox_pair(mailbox, 326) ==
           (uint64_t)inputs->external_aperture_size);
    assert_only_prepare_words_changed(mailbox, mailbox_words);
}

static void expect_rejected_before_mailbox_write(
    const struct skr_r228_profile13_layout_inputs *inputs,
    enum skr_r228_profile13_layout_result expected,
    volatile uint32_t *mailbox, size_t mailbox_words)
{
    reset_mailbox(mailbox, mailbox_words);
    expect_result(inputs, expected);
    assert(skr_r228_profile13_prepare(inputs, mailbox, mailbox_words) ==
           expected);
    assert_mailbox_untouched(mailbox, mailbox_words);
}

int main(void)
{
    unsigned char canonical_digest[32];
    unsigned char production_nokaslr_digest[32];
    volatile uint32_t mailbox[SKR_R228_PROFILE13_MAILBOX_WORDS + 1u];
    struct skr_r228_profile13_layout_inputs canonical = {
        .runtime_address = SKR_R228_PROFILE13_RUNTIME_BEGIN,
        .runtime_size = SKR_R228_PROFILE13_RUNTIME_SIZE,
        .bundle_address = SKR_R228_PROFILE13_BUNDLE_BEGIN,
        .bundle_size = SKR_R228_PROFILE13_BUNDLE_SIZE,
        .bundle_sha256 = canonical_digest,
        .external_aperture_address = SKR_R228_PROFILE13_APERTURE_BEGIN,
        .external_aperture_size = SKR_R228_PROFILE13_APERTURE_SIZE,
        .ram_disk_exclusive = 1,
        .storage_dma_quiesced = 1,
        .payload_chainloader_inactive = 1,
        /* Deliberately omitted: zero-initialized artifact_id is canonical. */
    };
    struct skr_r228_profile13_layout_inputs production_nokaslr;
    unsigned negative_cases = 0;

    assert(memcmp(skr_r228_profile13_bundle_sha256,
                  expected_canonical_digest,
                  sizeof expected_canonical_digest) == 0);
    assert(memcmp(skr_r228_profile13_production_nokaslr_bundle_sha256,
                  expected_production_nokaslr_digest,
                  sizeof expected_production_nokaslr_digest) == 0);
    memcpy(canonical_digest, expected_canonical_digest,
           sizeof canonical_digest);
    memcpy(production_nokaslr_digest, expected_production_nokaslr_digest,
           sizeof production_nokaslr_digest);

    assert(SKR_R228_PROFILE13_BUNDLE_SIZE ==
           SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE);
    assert(skr_r228_profile13_digest_equal(canonical_digest));
    assert(skr_r228_profile13_artifact_lookup(
               SKR_R228_PROFILE13_ARTIFACT_CANONICAL) ==
           &skr_r228_profile13_canonical_artifact_set);
    assert(skr_r228_profile13_artifact_lookup(
               SKR_R228_PROFILE13_ARTIFACT_PRODUCTION_NOKASLR) ==
           &skr_r228_profile13_production_nokaslr_artifact_set);
    assert(skr_r228_profile13_artifact_lookup(
               (enum skr_r228_profile13_artifact_id)2) == NULL);

    reset_mailbox(mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    expect_prepare_success(&canonical, mailbox,
                           SKR_R228_PROFILE13_MAILBOX_WORDS);
    assert(mailbox[SKR_R228_PROFILE13_MAILBOX_WORDS] == MAILBOX_SENTINEL);

    production_nokaslr = canonical;
    production_nokaslr.artifact_id =
        SKR_R228_PROFILE13_ARTIFACT_PRODUCTION_NOKASLR;
    production_nokaslr.bundle_size =
        SKR_R228_PROFILE13_PRODUCTION_NOKASLR_BUNDLE_SIZE;
    production_nokaslr.bundle_sha256 = production_nokaslr_digest;
    expect_prepare_success(&production_nokaslr, mailbox,
                           SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);

    assert(SKR_R228_PROFILE13_BUNDLE_BEGIN +
           SKR_R228_PROFILE13_BUNDLE_CAPACITY == UINT64_C(0xb8000000));
    assert(SKR_R228_PROFILE13_RUNTIME_BEGIN +
           SKR_R228_PROFILE13_RUNTIME_SIZE ==
           SKR_R228_PROFILE13_RUNTIME_END);
    assert(SKR_R228_PROFILE13_APERTURE_BEGIN +
           SKR_R228_PROFILE13_APERTURE_SIZE ==
           SKR_R228_PROFILE13_APERTURE_END);

    expect_rejected_before_mailbox_write(
        NULL, SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT, mailbox,
        SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    ++negative_cases;

#define EXPECT(member, replacement, result) do { \
        struct skr_r228_profile13_layout_inputs bad = canonical; \
        bad.member = (replacement); \
        expect_rejected_before_mailbox_write( \
            &bad, (result), mailbox, \
            SKR_R228_PROFILE13_MAILBOX_WORDS + 1u); \
        ++negative_cases; \
    } while (0)

    EXPECT(bundle_sha256, NULL,
           SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    EXPECT(artifact_id, (enum skr_r228_profile13_artifact_id)2,
           SKR_R228_PROFILE13_LAYOUT_BAD_ARTIFACT_SET);
    EXPECT(runtime_size, SKR_R228_PROFILE13_RUNTIME_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(bundle_size, SKR_R228_PROFILE13_BUNDLE_SIZE + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(external_aperture_size,
           SKR_R228_PROFILE13_APERTURE_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(runtime_address, canonical.runtime_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(bundle_address, canonical.bundle_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(external_aperture_address,
           canonical.external_aperture_address + 1u,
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

    {
        struct skr_r228_profile13_layout_inputs bad = canonical;
        bad.bundle_sha256 = production_nokaslr_digest;
        expect_rejected_before_mailbox_write(
            &bad, SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH,
            mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
        ++negative_cases;

        bad = canonical;
        bad.bundle_size = SKR_R228_PROFILE13_PRODUCTION_NOKASLR_BUNDLE_SIZE;
        expect_rejected_before_mailbox_write(
            &bad, SKR_R228_PROFILE13_LAYOUT_BAD_SIZE,
            mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
        ++negative_cases;

        bad = production_nokaslr;
        bad.bundle_sha256 = canonical_digest;
        expect_rejected_before_mailbox_write(
            &bad, SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH,
            mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
        ++negative_cases;

        bad = production_nokaslr;
        bad.bundle_size = SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE;
        expect_rejected_before_mailbox_write(
            &bad, SKR_R228_PROFILE13_LAYOUT_BAD_SIZE,
            mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
        ++negative_cases;

        bad = canonical;
        bad.bundle_size = SKR_R228_PROFILE13_PRODUCTION_NOKASLR_BUNDLE_SIZE;
        bad.bundle_sha256 = production_nokaslr_digest;
        expect_rejected_before_mailbox_write(
            &bad, SKR_R228_PROFILE13_LAYOUT_BAD_SIZE,
            mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
        ++negative_cases;

        bad = production_nokaslr;
        bad.bundle_size = SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE;
        bad.bundle_sha256 = canonical_digest;
        expect_rejected_before_mailbox_write(
            &bad, SKR_R228_PROFILE13_LAYOUT_BAD_SIZE,
            mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
        ++negative_cases;
    }

    canonical_digest[17] ^= 1u;
    expect_rejected_before_mailbox_write(
        &canonical, SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH,
        mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    canonical_digest[17] ^= 1u;
    ++negative_cases;

    production_nokaslr_digest[17] ^= 1u;
    expect_rejected_before_mailbox_write(
        &production_nokaslr,
        SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH,
        mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    production_nokaslr_digest[17] ^= 1u;
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_prepare(
               &canonical, NULL, SKR_R228_PROFILE13_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    assert_mailbox_untouched(mailbox,
                             SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_prepare(
               &canonical, mailbox,
               SKR_R228_PROFILE13_MAILBOX_WORDS - 1u) ==
           SKR_R228_PROFILE13_LAYOUT_MAILBOX_TOO_SMALL);
    assert_mailbox_untouched(mailbox,
                             SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_prepare(
               &canonical,
               (volatile uint32_t *)((volatile unsigned char *)mailbox + 1u),
               SKR_R228_PROFILE13_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    assert_mailbox_untouched(mailbox,
                             SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_prepare(
               &canonical,
               (volatile uint32_t *)(UINTPTR_MAX & ~(uintptr_t)3u),
               SKR_R228_PROFILE13_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    assert_mailbox_untouched(mailbox,
                             SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    ++negative_cases;

    expect_prepare_success(&canonical, mailbox,
                           SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);
    expect_prepare_success(&production_nokaslr, mailbox,
                           SKR_R228_PROFILE13_MAILBOX_WORDS + 1u);

    printf("R228 profile13 canonical/nokaslr layout+mailbox: PASS "
           "(%u negative cases); pure preparation only, no hardware or "
           "boot claim\n", negative_cases);
    return 0;
}
