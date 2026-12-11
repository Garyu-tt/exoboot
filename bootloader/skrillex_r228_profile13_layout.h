/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_R228_PROFILE13_LAYOUT_H
#define EXOBOOT_SKRILLEX_R228_PROFILE13_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

/*
 * Proposed, non-owning physical-memory lease for the R228 Arch-kernel probe.
 *
 * The layout validator performs no allocation, I/O, cache maintenance,
 * mailbox write, or CPU launch.  The separate prepare helper writes only its
 * caller-owned mailbox array, and only after validation succeeds.  In
 * particular, successful validation is not proof that the named RAM-disk and
 * storage-DMA facilities are idle: the caller must establish those exclusive
 * leases and attest them through the three boolean fields.
 */
enum {
    SKR_R228_PROFILE13_NUMBER = 13u,
    SKR_R228_PROFILE13_LOADER_SIZE = 160256u,
    SKR_R228_PROFILE13_RUNTIME_SIZE = 0x00200000u,
    SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE = 0x010d3120u,
    SKR_R228_PROFILE13_PRODUCTION_NOKASLR_BUNDLE_SIZE = 0x010d3170u,
    /* Compatibility alias: an omitted/zero artifact selector is canonical. */
    SKR_R228_PROFILE13_BUNDLE_SIZE =
        SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE,
    SKR_R228_PROFILE13_APERTURE_SIZE = 0x08000000u,
    SKR_R228_PROFILE13_ALIGNMENT = 0x1000u,
    SKR_R228_PROFILE13_MAILBOX_OFFSET = 0x1000u,
    SKR_R228_PROFILE13_MAILBOX_WORDS = 328u
};

#define SKR_R228_PROFILE13_NYX_BEGIN UINT64_C(0x81000000)
#define SKR_R228_PROFILE13_NYX_END UINT64_C(0x82000000)
#define SKR_R228_PROFILE13_RUNTIME_BEGIN UINT64_C(0x812a5000)
#define SKR_R228_PROFILE13_RUNTIME_END UINT64_C(0x814a5000)
#define SKR_R228_PROFILE13_RAM_DISK_BEGIN UINT64_C(0x95000000)
#define SKR_R228_PROFILE13_RAM_DISK_END UINT64_C(0xe5000000)
#define SKR_R228_PROFILE13_BUNDLE_BEGIN UINT64_C(0xb4000000)
#define SKR_R228_PROFILE13_BUNDLE_CAPACITY UINT64_C(0x04000000)
#define SKR_R228_PROFILE13_PAYLOAD_BEGIN UINT64_C(0xc0000000)
#define SKR_R228_PROFILE13_APERTURE_BEGIN UINT64_C(0xe5000000)
#define SKR_R228_PROFILE13_APERTURE_END UINT64_C(0xed000000)
#define SKR_R228_PROFILE13_PHYSICAL_END UINT64_C(0x100000000)

static const unsigned char skr_r228_profile13_bundle_sha256[32] = {
    0x7b, 0x38, 0xb6, 0xf5, 0x3a, 0x7f, 0xdf, 0x70,
    0x8e, 0xc5, 0xec, 0x7e, 0xdb, 0x58, 0x08, 0x29,
    0x26, 0xe8, 0x2e, 0xef, 0x55, 0x87, 0xe0, 0xb9,
    0x54, 0xc8, 0xf3, 0x44, 0x32, 0x0b, 0x78, 0x2f
};

/* Preserve the original digest name while naming the canonical set. */
#define skr_r228_profile13_canonical_bundle_sha256 \
    skr_r228_profile13_bundle_sha256

static const unsigned char
skr_r228_profile13_production_nokaslr_bundle_sha256[32] = {
    0x47, 0xbe, 0xf7, 0xf9, 0x4a, 0x30, 0x44, 0x68,
    0xa5, 0x63, 0x13, 0x98, 0xf5, 0x65, 0xe6, 0x73,
    0x4b, 0x8c, 0x83, 0x75, 0x4d, 0x0f, 0xc0, 0x0c,
    0x39, 0x93, 0x11, 0xfe, 0x8b, 0xf3, 0xa4, 0x9a
};

enum skr_r228_profile13_artifact_id {
    SKR_R228_PROFILE13_ARTIFACT_CANONICAL = 0,
    SKR_R228_PROFILE13_ARTIFACT_PRODUCTION_NOKASLR = 1
};

struct skr_r228_profile13_artifact_set {
    size_t bundle_size;
    const unsigned char *bundle_sha256;
};

static const struct skr_r228_profile13_artifact_set
skr_r228_profile13_canonical_artifact_set = {
    SKR_R228_PROFILE13_CANONICAL_BUNDLE_SIZE,
    skr_r228_profile13_canonical_bundle_sha256
};

static const struct skr_r228_profile13_artifact_set
skr_r228_profile13_production_nokaslr_artifact_set = {
    SKR_R228_PROFILE13_PRODUCTION_NOKASLR_BUNDLE_SIZE,
    skr_r228_profile13_production_nokaslr_bundle_sha256
};

enum skr_r228_profile13_layout_result {
    SKR_R228_PROFILE13_LAYOUT_VALID = 0,
    SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT,
    SKR_R228_PROFILE13_LAYOUT_BAD_SIZE,
    SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT,
    SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW,
    SKR_R228_PROFILE13_LAYOUT_OVERLAP,
    SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE,
    SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED,
    SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH,
    SKR_R228_PROFILE13_LAYOUT_BAD_ARTIFACT_SET,
    SKR_R228_PROFILE13_LAYOUT_MAILBOX_TOO_SMALL
};

struct skr_r228_profile13_layout_inputs {
    uint64_t runtime_address;
    size_t runtime_size;
    uint64_t bundle_address;
    size_t bundle_size;
    const unsigned char *bundle_sha256;
    uint64_t external_aperture_address;
    size_t external_aperture_size;
    unsigned ram_disk_exclusive;
    unsigned storage_dma_quiesced;
    unsigned payload_chainloader_inactive;
    enum skr_r228_profile13_artifact_id artifact_id;
};

struct skr_r228_profile13_physical_span {
    uint64_t begin;
    uint64_t end;
};

static inline int skr_r228_profile13_span_make(
    uint64_t address, size_t size,
    struct skr_r228_profile13_physical_span *span)
{
    uint64_t size64 = (uint64_t)size;
    if (!address || !size || !span || size64 > UINT64_MAX - address)
        return 0;
    span->begin = address;
    span->end = address + size64;
    return 1;
}

static inline int skr_r228_profile13_spans_overlap(
    const struct skr_r228_profile13_physical_span *left,
    const struct skr_r228_profile13_physical_span *right)
{
    return left->begin < right->end && right->begin < left->end;
}

static inline const struct skr_r228_profile13_artifact_set *
skr_r228_profile13_artifact_lookup(
    enum skr_r228_profile13_artifact_id artifact_id)
{
    switch (artifact_id) {
    case SKR_R228_PROFILE13_ARTIFACT_CANONICAL:
        return &skr_r228_profile13_canonical_artifact_set;
    case SKR_R228_PROFILE13_ARTIFACT_PRODUCTION_NOKASLR:
        return &skr_r228_profile13_production_nokaslr_artifact_set;
    default:
        return NULL;
    }
}

static inline int skr_r228_profile13_digest_matches(
    const unsigned char *digest, const unsigned char *expected)
{
    size_t index;
    unsigned difference = 0;
    if (!digest || !expected)
        return 0;
    for (index = 0; index < sizeof skr_r228_profile13_bundle_sha256; ++index)
        difference |= (unsigned)(digest[index] ^ expected[index]);
    return difference == 0;
}

static inline int skr_r228_profile13_digest_equal(
    const unsigned char *digest)
{
    return skr_r228_profile13_digest_matches(
        digest, skr_r228_profile13_canonical_bundle_sha256);
}

static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_layout_validate(
    const struct skr_r228_profile13_layout_inputs *inputs)
{
    const struct skr_r228_profile13_artifact_set *artifact;
    struct skr_r228_profile13_physical_span runtime, bundle, aperture;

    if (!inputs || !inputs->bundle_sha256)
        return SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT;
    artifact = skr_r228_profile13_artifact_lookup(inputs->artifact_id);
    if (!artifact)
        return SKR_R228_PROFILE13_LAYOUT_BAD_ARTIFACT_SET;
    if (inputs->runtime_size != SKR_R228_PROFILE13_RUNTIME_SIZE ||
        inputs->bundle_size != artifact->bundle_size ||
        inputs->external_aperture_size !=
            SKR_R228_PROFILE13_APERTURE_SIZE)
        return SKR_R228_PROFILE13_LAYOUT_BAD_SIZE;
    if ((inputs->runtime_address & (SKR_R228_PROFILE13_ALIGNMENT - 1u)) ||
        (inputs->bundle_address & (SKR_R228_PROFILE13_ALIGNMENT - 1u)) ||
        (inputs->external_aperture_address &
         (SKR_R228_PROFILE13_ALIGNMENT - 1u)))
        return SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT;
    if (!skr_r228_profile13_span_make(inputs->runtime_address,
                                      inputs->runtime_size, &runtime) ||
        !skr_r228_profile13_span_make(inputs->bundle_address,
                                      inputs->bundle_size, &bundle) ||
        !skr_r228_profile13_span_make(inputs->external_aperture_address,
                                      inputs->external_aperture_size,
                                      &aperture))
        return SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW;
    if (skr_r228_profile13_spans_overlap(&runtime, &bundle) ||
        skr_r228_profile13_spans_overlap(&runtime, &aperture) ||
        skr_r228_profile13_spans_overlap(&bundle, &aperture))
        return SKR_R228_PROFILE13_LAYOUT_OVERLAP;

    if (runtime.begin != SKR_R228_PROFILE13_RUNTIME_BEGIN ||
        runtime.end != SKR_R228_PROFILE13_RUNTIME_END ||
        runtime.begin < SKR_R228_PROFILE13_NYX_BEGIN ||
        runtime.end > SKR_R228_PROFILE13_NYX_END ||
        bundle.begin != SKR_R228_PROFILE13_BUNDLE_BEGIN ||
        bundle.end > SKR_R228_PROFILE13_BUNDLE_BEGIN +
                     SKR_R228_PROFILE13_BUNDLE_CAPACITY ||
        bundle.begin < SKR_R228_PROFILE13_RAM_DISK_BEGIN ||
        bundle.end > SKR_R228_PROFILE13_RAM_DISK_END ||
        bundle.end > SKR_R228_PROFILE13_PAYLOAD_BEGIN ||
        aperture.begin != SKR_R228_PROFILE13_APERTURE_BEGIN ||
        aperture.end != SKR_R228_PROFILE13_APERTURE_END ||
        aperture.end > SKR_R228_PROFILE13_PHYSICAL_END)
        return SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE;

    if (inputs->ram_disk_exclusive != 1u ||
        inputs->storage_dma_quiesced != 1u ||
        inputs->payload_chainloader_inactive != 1u)
        return SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED;
    if (!skr_r228_profile13_digest_matches(inputs->bundle_sha256,
                                            artifact->bundle_sha256))
        return SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH;
    return SKR_R228_PROFILE13_LAYOUT_VALID;
}

/*
 * Validate the complete physical-layout/artifact/lease contract before the
 * first write, then populate only the profile-13 input words in caller-owned
 * memory.  This routine performs no I/O, allocation, cache operation, or CPU
 * launch; a hardware caller remains responsible for all ownership evidence.
 */
static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_prepare(
    const struct skr_r228_profile13_layout_inputs *inputs,
    volatile uint32_t *mailbox, size_t mailbox_words)
{
    enum skr_r228_profile13_layout_result result;
    uintptr_t mailbox_address;
    uint64_t value;

    result = skr_r228_profile13_layout_validate(inputs);
    if (result != SKR_R228_PROFILE13_LAYOUT_VALID)
        return result;
    if (!mailbox)
        return SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT;
    if (mailbox_words < SKR_R228_PROFILE13_MAILBOX_WORDS)
        return SKR_R228_PROFILE13_LAYOUT_MAILBOX_TOO_SMALL;
    mailbox_address = (uintptr_t)mailbox;
    if ((mailbox_address & (sizeof *mailbox - 1u)) != 0)
        return SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT;
    if ((uintptr_t)(SKR_R228_PROFILE13_MAILBOX_WORDS * sizeof *mailbox) >
        UINTPTR_MAX - mailbox_address)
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
    return SKR_R228_PROFILE13_LAYOUT_VALID;
}

#endif
