/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_R228_PROFILE10_H
#define EXOBOOT_SKRILLEX_R228_PROFILE10_H

#include <stddef.h>
#include <stdint.h>

/*
 * Additive R228 profile-10 wire helper.  Profile 7/no-loader users keep their
 * existing mailbox ABI; this header neither prepares nor classifies it.
 *
 * The SHA-256 digest is supplied by the caller after hashing the immutable
 * bundle with its trusted platform facility.  This freestanding helper does
 * not implement SHA-256, allocate memory, perform I/O, or launch a CPU.
 */
enum {
    SKR_R228_RUNTIME_SIZE = 0x200000u,
    SKR_R228_RUNTIME_ALIGN = 0x1000u,
    SKR_R228_PROFILE10_LOADER_SIZE = 160256u,
    SKR_R228_PROFILE10_NUMBER = 10u,
    SKR_R228_PROFILE10_BUNDLE_SIZE = 171264u,
    SKR_R228_PROFILE10_APERTURE_SIZE = 0x200000u,
    SKR_R228_PROFILE10_APERTURE_ALIGN = 0x1000u,
    SKR_R228_PROFILE10_MAILBOX_OFFSET = 0x1000u,
    SKR_R228_PROFILE10_TRANSCRIPT_CAP = 507u
};

static const unsigned char skr_r228_profile10_bundle_sha256[32] = {
    0x3c, 0x00, 0x09, 0x49, 0x2e, 0x07, 0xfa, 0x50,
    0xfa, 0xb9, 0xd6, 0xe4, 0xa6, 0x61, 0xca, 0x8c,
    0x0c, 0x35, 0x5e, 0x76, 0x69, 0x4d, 0xd9, 0xbf,
    0x4c, 0xdd, 0x9b, 0x80, 0x1e, 0x2c, 0x5e, 0x1a
};

enum skr_r228_profile10_prepare_result {
    SKR_R228_PROFILE10_PREPARED = 0,
    SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT,
    SKR_R228_PROFILE10_PREPARE_BAD_SIZE,
    SKR_R228_PROFILE10_PREPARE_BAD_ALIGNMENT,
    SKR_R228_PROFILE10_PREPARE_POINTER_OVERFLOW,
    SKR_R228_PROFILE10_PREPARE_OVERLAP,
    SKR_R228_PROFILE10_PREPARE_BUNDLE_SHA_MISMATCH
};

enum skr_r228_profile10_proof {
    SKR_R228_PROFILE10_INVALID_RESULT = -1,
    SKR_R228_PROFILE10_NOT_PROVEN = 0,
    /* Bounded EFI child executed, returned EFI_SUCCESS, and was unloaded. */
    SKR_R228_PROFILE10_CHILD_RETURN_PROVEN = 1
};

struct skr_r228_profile10_inputs {
    void *runtime;
    size_t runtime_size;
    const void *bundle;
    size_t bundle_size;
    const unsigned char *bundle_sha256;
    void *external_aperture;
    size_t external_aperture_size;
};

struct skr_r228_profile10_span {
    uintptr_t begin;
    uintptr_t end;
};

static inline int skr_r228_profile10_span_make(const void *pointer, size_t size,
                                                struct skr_r228_profile10_span *span)
{
    uintptr_t begin;
    if (!pointer || !size || !span)
        return 0;
    begin = (uintptr_t)pointer;
    if ((uintptr_t)size > UINTPTR_MAX - begin)
        return 0;
    span->begin = begin;
    span->end = begin + (uintptr_t)size;
    return 1;
}

static inline int skr_r228_profile10_spans_overlap(
    const struct skr_r228_profile10_span *left,
    const struct skr_r228_profile10_span *right)
{
    return left->begin < right->end && right->begin < left->end;
}

static inline int skr_r228_profile10_digest_equal(const unsigned char *digest)
{
    size_t index;
    unsigned difference = 0;
    if (!digest)
        return 0;
    for (index = 0; index < sizeof skr_r228_profile10_bundle_sha256; ++index)
        difference |= (unsigned)(digest[index] ^
            skr_r228_profile10_bundle_sha256[index]);
    return difference == 0;
}

/* Validate every input before the first runtime write. */
static inline enum skr_r228_profile10_prepare_result
skr_r228_profile10_prepare(const struct skr_r228_profile10_inputs *inputs)
{
    struct skr_r228_profile10_span runtime_span, bundle_span, aperture_span;
    volatile uint32_t *mailbox;
    uint64_t address;

    if (!inputs || !inputs->runtime || !inputs->bundle ||
        !inputs->bundle_sha256 || !inputs->external_aperture)
        return SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT;
    if (inputs->runtime_size != SKR_R228_RUNTIME_SIZE ||
        inputs->bundle_size != SKR_R228_PROFILE10_BUNDLE_SIZE ||
        inputs->external_aperture_size != SKR_R228_PROFILE10_APERTURE_SIZE)
        return SKR_R228_PROFILE10_PREPARE_BAD_SIZE;
    if (((uintptr_t)inputs->runtime & (SKR_R228_RUNTIME_ALIGN - 1u)) != 0 ||
        ((uintptr_t)inputs->external_aperture &
         (SKR_R228_PROFILE10_APERTURE_ALIGN - 1u)) != 0)
        return SKR_R228_PROFILE10_PREPARE_BAD_ALIGNMENT;
    if (!skr_r228_profile10_span_make(inputs->runtime, inputs->runtime_size,
                                      &runtime_span) ||
        !skr_r228_profile10_span_make(inputs->bundle, inputs->bundle_size,
                                      &bundle_span) ||
        !skr_r228_profile10_span_make(inputs->external_aperture,
                                      inputs->external_aperture_size,
                                      &aperture_span))
        return SKR_R228_PROFILE10_PREPARE_POINTER_OVERFLOW;
    if (skr_r228_profile10_spans_overlap(&runtime_span, &bundle_span) ||
        skr_r228_profile10_spans_overlap(&runtime_span, &aperture_span) ||
        skr_r228_profile10_spans_overlap(&bundle_span, &aperture_span))
        return SKR_R228_PROFILE10_PREPARE_OVERLAP;
    if (!skr_r228_profile10_digest_equal(inputs->bundle_sha256))
        return SKR_R228_PROFILE10_PREPARE_BUNDLE_SHA_MISMATCH;

    mailbox = (volatile uint32_t *)((uintptr_t)inputs->runtime +
                                    SKR_R228_PROFILE10_MAILBOX_OFFSET);
    mailbox[16] = SKR_R228_PROFILE10_LOADER_SIZE;
    mailbox[33] = SKR_R228_PROFILE10_NUMBER;
    address = (uint64_t)(uintptr_t)inputs->bundle;
    mailbox[320] = (uint32_t)address;
    mailbox[321] = (uint32_t)(address >> 32);
    mailbox[322] = SKR_R228_PROFILE10_BUNDLE_SIZE;
    mailbox[323] = 0;
    address = (uint64_t)(uintptr_t)inputs->external_aperture;
    mailbox[324] = (uint32_t)address;
    mailbox[325] = (uint32_t)(address >> 32);
    mailbox[326] = SKR_R228_PROFILE10_APERTURE_SIZE;
    mailbox[327] = 0;
    return SKR_R228_PROFILE10_PREPARED;
}

static inline int skr_r228_profile10_transcript_contains(
    const volatile unsigned char *text, size_t text_size,
    const unsigned char *needle, size_t needle_size)
{
    size_t offset;
    if (!needle_size || needle_size > text_size)
        return 0;
    for (offset = 0; offset <= text_size - needle_size; ++offset) {
        size_t index = 0;
        while (index < needle_size && text[offset + index] == needle[index])
            ++index;
        if (index == needle_size)
            return 1;
    }
    return 0;
}

/*
 * This is deliberately not a Linux/Arch boot classification.  It proves only
 * the pinned 3072-byte diagnostic child was loaded, returned success, and was
 * automatically unloaded while the parent stopped at its dispatch budget.
 */
static inline enum skr_r228_profile10_proof
skr_r228_profile10_classify(const void *runtime, size_t runtime_size)
{
    static const unsigned char child_transcript[] =
        "Skrillex child EFI\r\n";
    struct skr_r228_profile10_span runtime_span;
    const volatile uint32_t *mailbox;
    const volatile unsigned char *transcript;
    size_t transcript_size;

    if (!runtime || runtime_size != SKR_R228_RUNTIME_SIZE ||
        ((uintptr_t)runtime & (SKR_R228_RUNTIME_ALIGN - 1u)) != 0 ||
        !skr_r228_profile10_span_make(runtime, runtime_size, &runtime_span))
        return SKR_R228_PROFILE10_INVALID_RESULT;
    (void)runtime_span;
    mailbox = (const volatile uint32_t *)((uintptr_t)runtime +
                                          SKR_R228_PROFILE10_MAILBOX_OFFSET);
    transcript_size = mailbox[128];
    if (transcript_size > SKR_R228_PROFILE10_TRANSCRIPT_CAP)
        return SKR_R228_PROFILE10_NOT_PROVEN;
    transcript = (const volatile unsigned char *)(mailbox + 129);

    if (mailbox[0] != UINT32_C(0x534b523f) ||
        mailbox[4] != UINT32_C(0x102) ||
        mailbox[420] != 0 || mailbox[421] != 15 ||
        mailbox[427] != 3182 || mailbox[464] != 0 ||
        mailbox[465] != UINT32_C(0x00400000) ||
        mailbox[466] != UINT32_C(0x00401000) ||
        mailbox[467] != 3072 || mailbox[468] != UINT32_C(0x5000) ||
        mailbox[469] != 5 || mailbox[470] != 8 || mailbox[472] != 6 ||
        mailbox[473] != 0 || mailbox[474] != 0 || mailbox[475] != 0 ||
        mailbox[476] != 1 ||
        !skr_r228_profile10_transcript_contains(
            transcript, transcript_size, child_transcript,
            sizeof child_transcript - 1))
        return SKR_R228_PROFILE10_NOT_PROVEN;
    return SKR_R228_PROFILE10_CHILD_RETURN_PROVEN;
}

#endif
