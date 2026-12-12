/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_native_return.h"
#include "../exoboot/core/p0_reservation_layout.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "check failed: line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    const uint64_t a = UINT64_C(0x12345678a0b0c0d0);
    const uint64_t b = UINT64_C(0xff00ff0012345678);
    const uint64_t expected = exo_p0_native_expected(a, b);
    const struct exo_p0_identity identity = {3, 5, 7};
    struct exo_p0_reservation_layout layout;
    /* Synthetic geometry only. The board must own a real span and prove its
     * required sizes; neither this nor the receipt is a lease. */
    CHECK(!exo_p0_plan_reservation((struct exo_p0_span){4096, 4096*3}, 4096,
          (struct exo_p0_requirements){12, sizeof(struct exo_p0_native_receipt), 4096}, &layout));
    CHECK(exo_p0_plan_reservation((struct exo_p0_span){4096, 4096*4}, 4096,
          (struct exo_p0_requirements){12, sizeof(struct exo_p0_native_receipt), 4096}, &layout));

    struct exo_p0_ack ack = {0};
    struct exo_p0_observation seen = {identity, EXO_P0_PEER_READY};
    struct exo_p0_native_receipt receipt = {identity, expected};
    CHECK(exo_p0_ack_start(&ack, identity, 0, 8));
    CHECK(!exo_p0_native_result_matches(&ack, a, b, &receipt));
    CHECK(exo_p0_ack_poll(&ack, &seen, 1) == EXO_P0_READY_SEEN);
    CHECK(!exo_p0_native_result_matches(&ack, a, b, &receipt));
#if defined(__aarch64__)
    receipt.value = exo_p0_native_return(a, b);
    CHECK(receipt.value == UINT64_C(0x4b54769a54bc5942));
    CHECK(exo_p0_native_return(UINT64_MAX, UINT64_MAX) == 0);
    CHECK(exo_p0_native_return(1, 0) == (UINT64_C(1) << 47));
#endif
    seen.phase = EXO_P0_PEER_COMPLETED;
    CHECK(exo_p0_ack_poll(&ack, &seen, 2) == EXO_P0_COMPLETED);
    CHECK(exo_p0_native_result_matches(&ack, a, b, &receipt));
    CHECK(!exo_p0_native_result_matches(&ack, a, b, NULL));
    ++receipt.identity.generation;
    CHECK(!exo_p0_native_result_matches(&ack, a, b, &receipt));
    receipt.identity = identity;
    receipt.value ^= 1;
    CHECK(!exo_p0_native_result_matches(&ack, a, b, &receipt));
    receipt.value = expected;

    struct exo_p0_ack no_ready = {0};
    CHECK(exo_p0_ack_start(&no_ready, identity, 0, 8));
    CHECK(exo_p0_ack_poll(&no_ready, &seen, 1) == EXO_P0_REFUSED);
    CHECK(!exo_p0_native_result_matches(&no_ready, a, b, &receipt));
    struct exo_p0_ack expired = {0};
    CHECK(exo_p0_ack_start(&expired, identity, 0, 8));
    seen.phase = EXO_P0_PEER_READY;
    CHECK(exo_p0_ack_poll(&expired, &seen, 1) == EXO_P0_READY_SEEN);
    seen.phase = EXO_P0_PEER_COMPLETED;
    CHECK(exo_p0_ack_poll(&expired, &seen, 8) == EXO_P0_TIMED_OUT);
    CHECK(!exo_p0_native_result_matches(&expired, a, b, &receipt));
#if defined(__aarch64__)
    puts("Native AArch64 leaf returned on Linux; READY and cleanup are not board evidence.");
#else
    puts("Native control model passed; AArch64 leaf not executed on this host.");
#endif
    return 0;
}
