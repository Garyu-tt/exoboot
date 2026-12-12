/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_NATIVE_RETURN_H
#define EXOBOOT_P0_NATIVE_RETURN_H
#include "p0_ack_model.h"

/* Diagnostic AAPCS64 leaf, not a reset vector. It neither owns memory nor
 * publishes READY. The platform must provide CPU0, a trusted caller and an
 * independent cleanup acknowledgement before fallback. */
#if defined(__aarch64__)
uint64_t exo_p0_native_return(uint64_t a, uint64_t b);
#endif

struct exo_p0_native_receipt {
    struct exo_p0_identity identity;
    uint64_t value;
};

static inline uint64_t exo_p0_native_expected(uint64_t a, uint64_t b)
{
    uint64_t value = a ^ b;
    return (value >> 17) | (value << 47);
}

/* Validate a synchronized result from the same platform owner that supplied
 * the observation. COMPLETED must already follow READY in the ack model.
 * The value is a diagnostic, not authentication, ownership or release. */
static inline int exo_p0_native_result_matches(const struct exo_p0_ack *ack,
    uint64_t a, uint64_t b, const struct exo_p0_native_receipt *receipt)
{
    return ack && receipt && ack->phase == EXO_P0_COMPLETED &&
           ack->expected.launch && ack->expected.reservation && ack->expected.generation &&
           receipt->identity.launch == ack->expected.launch &&
           receipt->identity.reservation == ack->expected.reservation &&
           receipt->identity.generation == ack->expected.generation &&
           receipt->value == exo_p0_native_expected(a, b);
}
#endif
