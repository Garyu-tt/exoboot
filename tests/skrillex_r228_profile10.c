/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../bootloader/skrillex_r228_profile10.h"

struct allocation {
    void *owner;
    unsigned char *aligned;
};

static struct allocation allocate_aligned(size_t size, size_t alignment)
{
    struct allocation allocation;
    uintptr_t raw, aligned;
    allocation.owner = malloc(size + alignment - 1u);
    assert(allocation.owner);
    raw = (uintptr_t)allocation.owner;
    aligned = (raw + alignment - 1u) & ~(uintptr_t)(alignment - 1u);
    allocation.aligned = (unsigned char *)aligned;
    return allocation;
}

static volatile uint32_t *mailbox(unsigned char *runtime)
{
    return (volatile uint32_t *)((uintptr_t)runtime +
                                 SKR_R228_PROFILE10_MAILBOX_OFFSET);
}

static uint64_t mailbox_pair(const volatile uint32_t *r, size_t low_index)
{
    return (uint64_t)r[low_index] | (uint64_t)r[low_index + 1u] << 32;
}

static void assert_prepare_words_untouched(const unsigned char *runtime)
{
    const volatile uint32_t *r = (const volatile uint32_t *)(
        (uintptr_t)runtime + SKR_R228_PROFILE10_MAILBOX_OFFSET);
    const size_t indices[] = {16, 33, 320, 321, 322, 323, 324, 325, 326, 327};
    size_t index;
    for (index = 0; index < sizeof indices / sizeof indices[0]; ++index)
        assert(r[indices[index]] == UINT32_C(0xa5a5a5a5));
}

static void reset_runtime(unsigned char *runtime)
{
    memset(runtime, 0xa5, SKR_R228_RUNTIME_SIZE);
}

static void expect_prepare_failure(
    unsigned char *runtime, const struct skr_r228_profile10_inputs *inputs,
    enum skr_r228_profile10_prepare_result expected)
{
    reset_runtime(runtime);
    assert(skr_r228_profile10_prepare(inputs) == expected);
    assert_prepare_words_untouched(runtime);
}

static void make_proof(volatile uint32_t *r)
{
    static const unsigned char prefix[] = "parent: ";
    static const unsigned char message[] = "Skrillex child EFI\r\n";
    static const unsigned char suffix[] = "returned";
    volatile unsigned char *transcript = (volatile unsigned char *)(r + 129);

    r[0] = UINT32_C(0x534b523f);
    r[4] = UINT32_C(0x102);
    r[420] = 0;
    r[421] = 15;
    r[427] = 3182;
    r[464] = 0;
    r[465] = UINT32_C(0x00400000);
    r[466] = UINT32_C(0x00401000);
    r[467] = 3072;
    r[468] = UINT32_C(0x5000);
    r[469] = 5;
    r[470] = 8;
    r[472] = 6;
    r[473] = 0;
    r[474] = 0;
    r[475] = 0;
    r[476] = 1;
    r[128] = (uint32_t)(sizeof prefix - 1u + sizeof message - 1u +
                        sizeof suffix - 1u);
    memcpy((void *)transcript, prefix, sizeof prefix - 1u);
    memcpy((void *)(transcript + sizeof prefix - 1u), message,
           sizeof message - 1u);
    memcpy((void *)(transcript + sizeof prefix + sizeof message - 2u), suffix,
           sizeof suffix - 1u);
}

static void mutate_word(volatile uint32_t *r, size_t index, uint32_t value,
                        const unsigned char *runtime)
{
    uint32_t saved = r[index];
    r[index] = value;
    assert(skr_r228_profile10_classify(runtime, SKR_R228_RUNTIME_SIZE) ==
           SKR_R228_PROFILE10_NOT_PROVEN);
    r[index] = saved;
}

int main(void)
{
    struct allocation runtime_allocation = allocate_aligned(
        SKR_R228_RUNTIME_SIZE, SKR_R228_PROFILE10_APERTURE_ALIGN);
    struct allocation bundle_allocation = allocate_aligned(
        SKR_R228_PROFILE10_BUNDLE_SIZE, 16);
    struct allocation aperture_allocation = allocate_aligned(
        SKR_R228_PROFILE10_APERTURE_SIZE,
        SKR_R228_PROFILE10_APERTURE_ALIGN);
    unsigned char *runtime = runtime_allocation.aligned;
    unsigned char *bundle = bundle_allocation.aligned;
    unsigned char *aperture = aperture_allocation.aligned;
    unsigned char digest[32];
    struct skr_r228_profile10_inputs inputs;
    volatile uint32_t *r;
    size_t index;
    unsigned negative_cases = 0;

    memcpy(digest, skr_r228_profile10_bundle_sha256, sizeof digest);
    inputs.runtime = runtime;
    inputs.runtime_size = SKR_R228_RUNTIME_SIZE;
    inputs.bundle = bundle;
    inputs.bundle_size = SKR_R228_PROFILE10_BUNDLE_SIZE;
    inputs.bundle_sha256 = digest;
    inputs.external_aperture = aperture;
    inputs.external_aperture_size = SKR_R228_PROFILE10_APERTURE_SIZE;

    reset_runtime(runtime);
    assert(skr_r228_profile10_prepare(&inputs) == SKR_R228_PROFILE10_PREPARED);
    r = mailbox(runtime);
    assert(r[16] == 160256 && r[33] == 10);
    assert(mailbox_pair(r, 320) == (uint64_t)(uintptr_t)bundle);
    assert(r[322] == 171264 && r[323] == 0);
    assert(mailbox_pair(r, 324) == (uint64_t)(uintptr_t)aperture);
    assert(r[326] == 0x200000 && r[327] == 0);
    assert(r[15] == UINT32_C(0xa5a5a5a5));
    assert(r[17] == UINT32_C(0xa5a5a5a5));
    assert(r[319] == UINT32_C(0xa5a5a5a5));
    assert(r[328] == UINT32_C(0xa5a5a5a5));

#define EXPECT_FAILURE(member, replacement, result) do { \
        struct skr_r228_profile10_inputs bad = inputs; \
        bad.member = (replacement); \
        expect_prepare_failure(runtime, &bad, (result)); \
        ++negative_cases; \
    } while (0)

    reset_runtime(runtime);
    assert(skr_r228_profile10_prepare(NULL) ==
           SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT);
    assert_prepare_words_untouched(runtime);
    ++negative_cases;
    EXPECT_FAILURE(runtime, NULL, SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT);
    EXPECT_FAILURE(bundle, NULL, SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT);
    EXPECT_FAILURE(bundle_sha256, NULL,
                   SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT);
    EXPECT_FAILURE(external_aperture, NULL,
                   SKR_R228_PROFILE10_PREPARE_INVALID_ARGUMENT);
    EXPECT_FAILURE(runtime_size, SKR_R228_RUNTIME_SIZE - 1u,
                   SKR_R228_PROFILE10_PREPARE_BAD_SIZE);
    EXPECT_FAILURE(bundle_size, SKR_R228_PROFILE10_BUNDLE_SIZE + 1u,
                   SKR_R228_PROFILE10_PREPARE_BAD_SIZE);
    EXPECT_FAILURE(external_aperture_size,
                   SKR_R228_PROFILE10_APERTURE_SIZE - 1u,
                   SKR_R228_PROFILE10_PREPARE_BAD_SIZE);
    EXPECT_FAILURE(external_aperture, aperture + 1,
                   SKR_R228_PROFILE10_PREPARE_BAD_ALIGNMENT);
    EXPECT_FAILURE(runtime, runtime + 1,
                   SKR_R228_PROFILE10_PREPARE_BAD_ALIGNMENT);
    EXPECT_FAILURE(runtime,
                   (void *)(UINTPTR_MAX &
                            ~(uintptr_t)(SKR_R228_RUNTIME_ALIGN - 1u)),
                   SKR_R228_PROFILE10_PREPARE_POINTER_OVERFLOW);
    EXPECT_FAILURE(bundle,
                   (const void *)(UINTPTR_MAX -
                                  SKR_R228_PROFILE10_BUNDLE_SIZE + 2u),
                   SKR_R228_PROFILE10_PREPARE_POINTER_OVERFLOW);
    EXPECT_FAILURE(external_aperture,
                   (void *)(UINTPTR_MAX &
                            ~(uintptr_t)(SKR_R228_PROFILE10_APERTURE_ALIGN - 1u)),
                   SKR_R228_PROFILE10_PREPARE_POINTER_OVERFLOW);
    EXPECT_FAILURE(bundle, runtime + SKR_R228_PROFILE10_APERTURE_ALIGN,
                   SKR_R228_PROFILE10_PREPARE_OVERLAP);
    EXPECT_FAILURE(external_aperture, runtime,
                   SKR_R228_PROFILE10_PREPARE_OVERLAP);
    EXPECT_FAILURE(bundle, aperture + SKR_R228_PROFILE10_APERTURE_ALIGN,
                   SKR_R228_PROFILE10_PREPARE_OVERLAP);
    digest[9] ^= 1u;
    expect_prepare_failure(runtime, &inputs,
                           SKR_R228_PROFILE10_PREPARE_BUNDLE_SHA_MISMATCH);
    digest[9] ^= 1u;
    ++negative_cases;
#undef EXPECT_FAILURE

    memset(runtime, 0, SKR_R228_RUNTIME_SIZE);
    make_proof(r);
    assert(skr_r228_profile10_classify(runtime, SKR_R228_RUNTIME_SIZE) ==
           SKR_R228_PROFILE10_CHILD_RETURN_PROVEN);
    assert(skr_r228_profile10_classify(NULL, SKR_R228_RUNTIME_SIZE) ==
           SKR_R228_PROFILE10_INVALID_RESULT);
    assert(skr_r228_profile10_classify(runtime,
                                      SKR_R228_RUNTIME_SIZE - 1u) ==
           SKR_R228_PROFILE10_INVALID_RESULT);
    assert(skr_r228_profile10_classify(
               (const void *)(UINTPTR_MAX &
                              ~(uintptr_t)(SKR_R228_RUNTIME_ALIGN - 1u)),
               SKR_R228_RUNTIME_SIZE) ==
           SKR_R228_PROFILE10_INVALID_RESULT);
    negative_cases += 3;

    {
        const size_t proof_words[] = {
            0, 4, 420, 421, 427, 464, 465, 466, 467,
            468, 469, 470, 472, 473, 474, 475, 476
        };
        for (index = 0; index < sizeof proof_words / sizeof proof_words[0]; ++index) {
            size_t word = proof_words[index];
            mutate_word(r, word, r[word] ^ UINT32_C(1), runtime);
            ++negative_cases;
        }
    }
    {
        volatile unsigned char *transcript = (volatile unsigned char *)(r + 129);
        unsigned char saved = transcript[8];
        transcript[8] ^= 1u;
        assert(skr_r228_profile10_classify(runtime, SKR_R228_RUNTIME_SIZE) ==
               SKR_R228_PROFILE10_NOT_PROVEN);
        transcript[8] = saved;
        ++negative_cases;
    }
    {
        uint32_t saved = r[128];
        r[128] = 8u + (uint32_t)sizeof("Skrillex child EFI\r\n") - 2u;
        assert(skr_r228_profile10_classify(runtime, SKR_R228_RUNTIME_SIZE) ==
               SKR_R228_PROFILE10_NOT_PROVEN);
        ++negative_cases;
        r[128] = SKR_R228_PROFILE10_TRANSCRIPT_CAP + 1u;
        assert(skr_r228_profile10_classify(runtime, SKR_R228_RUNTIME_SIZE) ==
               SKR_R228_PROFILE10_NOT_PROVEN);
        r[128] = saved;
        ++negative_cases;
    }
    assert(skr_r228_profile10_classify(runtime, SKR_R228_RUNTIME_SIZE) ==
           SKR_R228_PROFILE10_CHILD_RETURN_PROVEN);

    free(aperture_allocation.owner);
    free(bundle_allocation.owner);
    free(runtime_allocation.owner);
    printf("R228 profile10 mailbox/child-return proof: PASS (%u negative cases); "
           "EFI QA child only, not Arch Linux\n", negative_cases);
    return 0;
}
