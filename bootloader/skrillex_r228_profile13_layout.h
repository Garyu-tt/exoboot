/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_R228_PROFILE13_LAYOUT_H
#define EXOBOOT_SKRILLEX_R228_PROFILE13_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

/*
 * Proposed, non-owning physical-memory lease for the R228 Arch-kernel probe.
 *
 * This helper performs no allocation, I/O, cache maintenance, mailbox write,
 * or CPU launch.  In particular, successful validation is not proof that the
 * named RAM-disk and storage-DMA facilities are idle: the caller must establish
 * those exclusive leases and attest them through the three boolean fields.
 */
enum {
    SKR_R228_PROFILE13_NUMBER = 13u,
    SKR_R228_PROFILE13_RUNTIME_SIZE = 0x00200000u,
    SKR_R228_PROFILE13_BUNDLE_SIZE = 0x010d3120u,
    SKR_R228_PROFILE13_APERTURE_SIZE = 0x08000000u,
    SKR_R228_PROFILE13_ALIGNMENT = 0x1000u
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

enum skr_r228_profile13_layout_result {
    SKR_R228_PROFILE13_LAYOUT_VALID = 0,
    SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT,
    SKR_R228_PROFILE13_LAYOUT_BAD_SIZE,
    SKR_R228_PROFILE13_LAYOUT_BAD_ALIGNMENT,
    SKR_R228_PROFILE13_LAYOUT_ADDRESS_OVERFLOW,
    SKR_R228_PROFILE13_LAYOUT_OVERLAP,
    SKR_R228_PROFILE13_LAYOUT_BAD_PHYSICAL_RANGE,
    SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED,
    SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH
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

static inline int skr_r228_profile13_digest_equal(
    const unsigned char *digest)
{
    size_t index;
    unsigned difference = 0;
    if (!digest)
        return 0;
    for (index = 0; index < sizeof skr_r228_profile13_bundle_sha256; ++index)
        difference |= (unsigned)(digest[index] ^
            skr_r228_profile13_bundle_sha256[index]);
    return difference == 0;
}

static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_layout_validate(
    const struct skr_r228_profile13_layout_inputs *inputs)
{
    struct skr_r228_profile13_physical_span runtime, bundle, aperture;

    if (!inputs || !inputs->bundle_sha256)
        return SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT;
    if (inputs->runtime_size != SKR_R228_PROFILE13_RUNTIME_SIZE ||
        inputs->bundle_size != SKR_R228_PROFILE13_BUNDLE_SIZE ||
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
    if (!skr_r228_profile13_digest_equal(inputs->bundle_sha256))
        return SKR_R228_PROFILE13_LAYOUT_BUNDLE_SHA_MISMATCH;
    return SKR_R228_PROFILE13_LAYOUT_VALID;
}

#endif
