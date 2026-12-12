/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_R228_PROFILE13_LIVE_LAYOUT_H
#define EXOBOOT_SKRILLEX_R228_PROFILE13_LIVE_LAYOUT_H

#include "skrillex_r228_profile13_layout.h"

/*
 * Separate software-only contract for the original Arch live artifact set.
 * It deliberately does not replace or enlarge the package-kernel mailbox:
 * existing callers still own exactly 328 words and never expose an ISO.  A
 * live caller must provide 332 words and independently prove that all four
 * physical spans are exclusively leased on the target hardware.
 */
enum {
    SKR_R228_PROFILE13_LIVE_BUNDLE_SIZE = 0x06262f50u,
    SKR_R228_PROFILE13_LIVE_APERTURE_SIZE = 0x20000000u,
    SKR_R228_PROFILE13_LIVE_ISO_SIZE = 0x4f754000u,
    SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD = 328u,
    SKR_R228_PROFILE13_LIVE_ISO_SIZE_WORD = 330u,
    SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS = 332u
};

_Static_assert((unsigned)SKR_R228_PROFILE13_MAILBOX_WORDS ==
               (unsigned)SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD,
               "live extension must follow the package mailbox");
_Static_assert(SKR_R228_PROFILE13_LIVE_ISO_SIZE_WORD ==
               SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD + 2u,
               "live ISO mailbox pairs must be contiguous");
_Static_assert(SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS ==
               SKR_R228_PROFILE13_LIVE_ISO_SIZE_WORD + 2u,
               "live ISO size pair must end the mailbox");

static const unsigned char skr_r228_profile13_live_bundle_sha256[32] = {
    0x67, 0xbd, 0x87, 0xeb, 0x3e, 0xad, 0x72, 0xcd,
    0x2e, 0xe8, 0xbc, 0xd3, 0xf3, 0x9b, 0xc4, 0x94,
    0x1c, 0x35, 0x71, 0x62, 0xd0, 0xc2, 0x25, 0x04,
    0x67, 0x23, 0xe9, 0x96, 0x92, 0x58, 0x8c, 0x35
};

static const unsigned char skr_r228_profile13_live_iso_sha256[32] = {
    0xf8, 0xaf, 0xae, 0xfe, 0x7d, 0xb7, 0xf3, 0x30,
    0x17, 0xf6, 0xb5, 0x10, 0x52, 0x6f, 0x56, 0x58,
    0x67, 0xb4, 0x48, 0x29, 0x77, 0xc6, 0x8e, 0x8b,
    0x2d, 0x3b, 0x64, 0x71, 0xf2, 0x74, 0xf4, 0x68
};

/* Appended live-only result; base enum values and header stay unchanged. */
#define SKR_R228_PROFILE13_LAYOUT_ISO_SHA_MISMATCH \
    ((enum skr_r228_profile13_layout_result) \
     (SKR_R228_PROFILE13_LAYOUT_MAILBOX_TOO_SMALL + 1))

struct skr_r228_profile13_live_layout_inputs {
    uint64_t runtime_address;
    size_t runtime_size;
    uint64_t bundle_address;
    size_t bundle_size;
    const unsigned char *bundle_sha256;
    uint64_t external_aperture_address;
    size_t external_aperture_size;
    uint64_t iso_address;
    size_t iso_size;
    const unsigned char *iso_sha256;
    unsigned physical_spans_exclusive;
    unsigned storage_dma_quiesced;
    unsigned payload_chainloader_inactive;
    unsigned iso_media_immutable;
};

/*
 * Validate only the live artifact identities, mailbox geometry, and the
 * caller-supplied non-overlapping spans.  This routine intentionally has no
 * fixed live physical addresses: no 512 MiB Switch lease has been proven.
 * A VALID result is therefore preparation evidence, not a hardware-boot
 * claim, and is conditional on the four exact boolean attestations below.
 */
static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_live_layout_validate(
    const struct skr_r228_profile13_live_layout_inputs *inputs)
{
    struct skr_r228_profile13_physical_span runtime, bundle, aperture, iso;

    if (!inputs || !inputs->bundle_sha256 || !inputs->iso_sha256)
        return SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT;
    if (inputs->runtime_size != SKR_R228_PROFILE13_RUNTIME_SIZE ||
        inputs->bundle_size != SKR_R228_PROFILE13_LIVE_BUNDLE_SIZE ||
        inputs->external_aperture_size !=
            SKR_R228_PROFILE13_LIVE_APERTURE_SIZE ||
        inputs->iso_size != SKR_R228_PROFILE13_LIVE_ISO_SIZE)
        return SKR_R228_PROFILE13_LAYOUT_BAD_SIZE;
    if ((inputs->runtime_address & (SKR_R228_PROFILE13_ALIGNMENT - 1u)) ||
        (inputs->bundle_address & (SKR_R228_PROFILE13_ALIGNMENT - 1u)) ||
        (inputs->external_aperture_address &
         (SKR_R228_PROFILE13_ALIGNMENT - 1u)) ||
        (inputs->iso_address & (SKR_R228_PROFILE13_ALIGNMENT - 1u)))
        return SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT;
    if (!skr_r228_profile13_span_make(inputs->runtime_address,
                                      inputs->runtime_size, &runtime) ||
        !skr_r228_profile13_span_make(inputs->bundle_address,
                                      inputs->bundle_size, &bundle) ||
        !skr_r228_profile13_span_make(inputs->external_aperture_address,
                                      inputs->external_aperture_size,
                                      &aperture) ||
        !skr_r228_profile13_span_make(inputs->iso_address,
                                      inputs->iso_size, &iso))
        return SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW;
    if (skr_r228_profile13_spans_overlap(&runtime, &bundle) ||
        skr_r228_profile13_spans_overlap(&runtime, &aperture) ||
        skr_r228_profile13_spans_overlap(&runtime, &iso) ||
        skr_r228_profile13_spans_overlap(&bundle, &aperture) ||
        skr_r228_profile13_spans_overlap(&bundle, &iso) ||
        skr_r228_profile13_spans_overlap(&aperture, &iso))
        return SKR_R228_PROFILE13_LAYOUT_OVERLAP;
    if (inputs->physical_spans_exclusive != 1u ||
        inputs->storage_dma_quiesced != 1u ||
        inputs->payload_chainloader_inactive != 1u ||
        inputs->iso_media_immutable != 1u)
        return SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED;
    if (!skr_r228_profile13_digest_matches(
            inputs->bundle_sha256,
            skr_r228_profile13_live_bundle_sha256))
        return SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH;
    if (!skr_r228_profile13_digest_matches(
            inputs->iso_sha256, skr_r228_profile13_live_iso_sha256))
        return SKR_R228_PROFILE13_LAYOUT_ISO_SHA_MISMATCH;
    return SKR_R228_PROFILE13_LAYOUT_VALID;
}

static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_live_prepare(
    const struct skr_r228_profile13_live_layout_inputs *inputs,
    volatile uint32_t *mailbox, size_t mailbox_words)
{
    enum skr_r228_profile13_layout_result result;
    uintptr_t mailbox_address;
    uint64_t value;

    result = skr_r228_profile13_live_layout_validate(inputs);
    if (result != SKR_R228_PROFILE13_LAYOUT_VALID)
        return result;
    if (!mailbox)
        return SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT;
    if (mailbox_words < SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS)
        return SKR_R228_PROFILE13_LAYOUT_MAILBOX_TOO_SMALL;
    mailbox_address = (uintptr_t)mailbox;
    if ((mailbox_address & (sizeof *mailbox - 1u)) != 0)
        return SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT;
    if ((uintptr_t)(SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS *
                    sizeof *mailbox) > UINTPTR_MAX - mailbox_address)
        return SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW;

    mailbox[16] = SKR_R228_PROFILE13_LOADER_SIZE;
    mailbox[33] = SKR_R228_PROFILE13_NUMBER;
    value = inputs->bundle_address;
    mailbox[320] = (uint32_t)value;
    mailbox[321] = (uint32_t)(value >> 32);
    value = (uint64_t)inputs->bundle_size;
    mailbox[322] = (uint32_t)value;
    mailbox[323] = (uint32_t)(value >> 32);
    value = inputs->external_aperture_address;
    mailbox[324] = (uint32_t)value;
    mailbox[325] = (uint32_t)(value >> 32);
    value = (uint64_t)inputs->external_aperture_size;
    mailbox[326] = (uint32_t)value;
    mailbox[327] = (uint32_t)(value >> 32);
    value = inputs->iso_address;
    mailbox[SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD] = (uint32_t)value;
    mailbox[SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD + 1u] =
        (uint32_t)(value >> 32);
    value = (uint64_t)inputs->iso_size;
    mailbox[SKR_R228_PROFILE13_LIVE_ISO_SIZE_WORD] = (uint32_t)value;
    mailbox[SKR_R228_PROFILE13_LIVE_ISO_SIZE_WORD + 1u] =
        (uint32_t)(value >> 32);
    return SKR_R228_PROFILE13_LAYOUT_VALID;
}

#endif
