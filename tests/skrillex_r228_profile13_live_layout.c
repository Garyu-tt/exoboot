/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../bootloader/skrillex_r228_profile13_live_layout.h"

#define MAILBOX_SENTINEL UINT32_C(0xa5a5a5a5)

_Static_assert(SKR_R228_PROFILE13_MAILBOX_WORDS == 328u,
               "package mailbox ABI changed");
_Static_assert(SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD == 328u,
               "live ISO pointer ABI changed");
_Static_assert(SKR_R228_PROFILE13_LIVE_ISO_SIZE_WORD == 330u,
               "live ISO size ABI changed");
_Static_assert(SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS == 332u,
               "live mailbox ABI changed");
_Static_assert(SKR_R228_PROFILE13_LIVE_BUNDLE_SIZE == 103165776u,
               "live bundle size changed");
_Static_assert(SKR_R228_PROFILE13_LIVE_APERTURE_SIZE == 0x20000000u,
               "live software aperture changed");
_Static_assert(SKR_R228_PROFILE13_LIVE_ISO_SIZE == 1333084160u,
               "official ISO size changed");

static const unsigned char expected_bundle_sha256[32] = {
    0x67, 0xbd, 0x87, 0xeb, 0x3e, 0xad, 0x72, 0xcd,
    0x2e, 0xe8, 0xbc, 0xd3, 0xf3, 0x9b, 0xc4, 0x94,
    0x1c, 0x35, 0x71, 0x62, 0xd0, 0xc2, 0x25, 0x04,
    0x67, 0x23, 0xe9, 0x96, 0x92, 0x58, 0x8c, 0x35
};

static const unsigned char expected_iso_sha256[32] = {
    0xf8, 0xaf, 0xae, 0xfe, 0x7d, 0xb7, 0xf3, 0x30,
    0x17, 0xf6, 0xb5, 0x10, 0x52, 0x6f, 0x56, 0x58,
    0x67, 0xb4, 0x48, 0x29, 0x77, 0xc6, 0x8e, 0x8b,
    0x2d, 0x3b, 0x64, 0x71, 0xf2, 0x74, 0xf4, 0x68
};

static uint64_t mailbox_pair(
    const volatile uint32_t *mailbox, size_t low)
{
    return (uint64_t)mailbox[low] |
           (uint64_t)mailbox[low + 1u] << 32;
}

static int is_live_prepare_word(size_t index)
{
    return index == 16u || index == 33u ||
           (index >= 320u && index <= 331u);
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

static void expect_rejected(
    const struct skr_r228_profile13_live_layout_inputs *inputs,
    enum skr_r228_profile13_layout_result expected,
    volatile uint32_t *mailbox, size_t mailbox_words)
{
    reset_mailbox(mailbox, mailbox_words);
    assert(skr_r228_profile13_live_layout_validate(inputs) == expected);
    assert(skr_r228_profile13_live_prepare(
               inputs, mailbox, mailbox_words) == expected);
    assert_mailbox_untouched(mailbox, mailbox_words);
}

static void expect_success(
    const struct skr_r228_profile13_live_layout_inputs *inputs,
    volatile uint32_t *mailbox, size_t mailbox_words)
{
    size_t index;
    reset_mailbox(mailbox, mailbox_words);
    assert(skr_r228_profile13_live_layout_validate(inputs) ==
           SKR_R228_PROFILE13_LAYOUT_VALID);
    assert(skr_r228_profile13_live_prepare(inputs, mailbox, mailbox_words) ==
           SKR_R228_PROFILE13_LAYOUT_VALID);
    assert(mailbox[16] == SKR_R228_PROFILE13_LOADER_SIZE);
    assert(mailbox[33] == SKR_R228_PROFILE13_NUMBER);
    assert(mailbox_pair(mailbox, 320) == inputs->bundle_address);
    assert(mailbox_pair(mailbox, 322) == (uint64_t)inputs->bundle_size);
    assert(mailbox_pair(mailbox, 324) ==
           inputs->external_aperture_address);
    assert(mailbox_pair(mailbox, 326) ==
           (uint64_t)inputs->external_aperture_size);
    assert(mailbox_pair(mailbox, 328) == inputs->iso_address);
    assert(mailbox_pair(mailbox, 330) == (uint64_t)inputs->iso_size);
    for (index = 0; index < mailbox_words; ++index)
        if (!is_live_prepare_word(index))
            assert(mailbox[index] == MAILBOX_SENTINEL);
}

int main(void)
{
    unsigned char bundle_digest[32], iso_digest[32];
    volatile uint32_t mailbox[SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u];
    struct skr_r228_profile13_layout_inputs package = {
        .runtime_address = SKR_R228_PROFILE13_RUNTIME_BEGIN,
        .runtime_size = SKR_R228_PROFILE13_RUNTIME_SIZE,
        .bundle_address = SKR_R228_PROFILE13_BUNDLE_BEGIN,
        .bundle_size = SKR_R228_PROFILE13_BUNDLE_SIZE,
        .bundle_sha256 = skr_r228_profile13_canonical_bundle_sha256,
        .external_aperture_address = SKR_R228_PROFILE13_APERTURE_BEGIN,
        .external_aperture_size = SKR_R228_PROFILE13_APERTURE_SIZE,
        .ram_disk_exclusive = 1,
        .storage_dma_quiesced = 1,
        .payload_chainloader_inactive = 1,
        .artifact_id = SKR_R228_PROFILE13_ARTIFACT_CANONICAL
    };
    struct skr_r228_profile13_live_layout_inputs live = {
        /* Synthetic non-overlapping spans: no Switch lease is claimed. */
        .runtime_address = UINT64_C(0x812a5000),
        .runtime_size = SKR_R228_PROFILE13_RUNTIME_SIZE,
        .bundle_address = UINT64_C(0x90000000),
        .bundle_size = SKR_R228_PROFILE13_LIVE_BUNDLE_SIZE,
        .bundle_sha256 = bundle_digest,
        .external_aperture_address = UINT64_C(0x200000000),
        .external_aperture_size = SKR_R228_PROFILE13_LIVE_APERTURE_SIZE,
        .iso_address = UINT64_C(0x100000000),
        .iso_size = SKR_R228_PROFILE13_LIVE_ISO_SIZE,
        .iso_sha256 = iso_digest,
        .physical_spans_exclusive = 1,
        .storage_dma_quiesced = 1,
        .payload_chainloader_inactive = 1,
        .iso_media_immutable = 1
    };
    unsigned negative_cases = 0;

    memcpy(bundle_digest, expected_bundle_sha256, sizeof bundle_digest);
    memcpy(iso_digest, expected_iso_sha256, sizeof iso_digest);
    assert(memcmp(skr_r228_profile13_live_bundle_sha256,
                  expected_bundle_sha256, sizeof expected_bundle_sha256) == 0);
    assert(memcmp(skr_r228_profile13_live_iso_sha256,
                  expected_iso_sha256, sizeof expected_iso_sha256) == 0);

    /* The old helper remains a 328-word contract even when given capacity
     * for the live extension; it must not manufacture ISO mailbox words. */
    reset_mailbox(mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_prepare(
               &package, mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_VALID);
    assert(mailbox[328] == MAILBOX_SENTINEL);
    assert(mailbox[329] == MAILBOX_SENTINEL);
    assert(mailbox[330] == MAILBOX_SENTINEL);
    assert(mailbox[331] == MAILBOX_SENTINEL);

    reset_mailbox(mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    expect_success(&live, mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS);
    assert(mailbox[SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS] ==
           MAILBOX_SENTINEL);

    expect_rejected(NULL, SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT,
                    mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    ++negative_cases;

#define EXPECT(member, replacement, result) do { \
        struct skr_r228_profile13_live_layout_inputs bad = live; \
        bad.member = (replacement); \
        expect_rejected(&bad, (result), mailbox, \
                        SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u); \
        ++negative_cases; \
    } while (0)

    EXPECT(bundle_sha256, NULL, SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    EXPECT(iso_sha256, NULL, SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    EXPECT(runtime_size, SKR_R228_PROFILE13_RUNTIME_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(bundle_size, SKR_R228_PROFILE13_LIVE_BUNDLE_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(external_aperture_size,
           SKR_R228_PROFILE13_LIVE_APERTURE_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(iso_size, SKR_R228_PROFILE13_LIVE_ISO_SIZE - 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_SIZE);
    EXPECT(runtime_address, live.runtime_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(bundle_address, live.bundle_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(external_aperture_address, live.external_aperture_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(iso_address, live.iso_address + 1u,
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    EXPECT(runtime_address, UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    EXPECT(bundle_address, UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    EXPECT(external_aperture_address, UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    EXPECT(iso_address, UINT64_MAX & ~UINT64_C(0xfff),
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);

    EXPECT(bundle_address, live.runtime_address,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(external_aperture_address, live.runtime_address,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(iso_address, live.runtime_address,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(external_aperture_address, live.bundle_address,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(iso_address, live.bundle_address,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);
    EXPECT(iso_address, live.external_aperture_address,
           SKR_R228_PROFILE13_LAYOUT_OVERLAP);

    EXPECT(physical_spans_exclusive, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(physical_spans_exclusive, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(storage_dma_quiesced, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(storage_dma_quiesced, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(payload_chainloader_inactive, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(payload_chainloader_inactive, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(iso_media_immutable, 0,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
    EXPECT(iso_media_immutable, 2,
           SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
#undef EXPECT

    bundle_digest[17] ^= 1u;
    expect_rejected(&live, SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH,
                    mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    bundle_digest[17] ^= 1u;
    ++negative_cases;

    iso_digest[17] ^= 1u;
    expect_rejected(&live, SKR_R228_PROFILE13_LAYOUT_ISO_SHA_MISMATCH,
                    mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    iso_digest[17] ^= 1u;
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_live_prepare(
               &live, NULL, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT);
    assert_mailbox_untouched(
        mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_live_prepare(
               &live, mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS - 1u) ==
           SKR_R228_PROFILE13_LAYOUT_MAILBOX_TOO_SMALL);
    assert_mailbox_untouched(
        mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_live_prepare(
               &live,
               (volatile uint32_t *)((volatile unsigned char *)mailbox + 1u),
               SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT);
    assert_mailbox_untouched(
        mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    ++negative_cases;

    reset_mailbox(mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    assert(skr_r228_profile13_live_prepare(
               &live,
               (volatile uint32_t *)(UINTPTR_MAX & ~(uintptr_t)3u),
               SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
           SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW);
    assert_mailbox_untouched(
        mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    ++negative_cases;

    expect_success(&live, mailbox,
                   SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS + 1u);
    printf("R228 profile13 live bundle+ISO mailbox: PASS "
           "(%u negative cases); synthetic spans only, no physical lease "
           "or boot claim\n", negative_cases);
    return 0;
}
