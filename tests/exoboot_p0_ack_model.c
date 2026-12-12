/* SPDX-License-Identifier: GPL-2.0-only */
#include <stddef.h>
#include <stdio.h>
#include "../exoboot/core/p0_ack_model.h"

#define CHECK(cond) do { if (!(cond)) { fputs(#cond "\n", stderr); return 1; } } while (0)

int main(void)
{
    const struct exo_p0_identity id = {1, 2, 3};
    struct exo_p0_ack ack = {0};
    struct exo_p0_observation curr = {id, EXO_P0_PEER_STARTING};
    CHECK(exo_p0_ack_poll(NULL, NULL, 0) == EXO_P0_INVALID);
    CHECK(exo_p0_ack_poll(&ack, NULL, 0) == EXO_P0_INVALID);
    CHECK(!exo_p0_ack_start(&ack, (struct exo_p0_identity){1, 2, 0}, 0, 1));
    CHECK(!exo_p0_ack_start(&ack, id, 0, 0));
    CHECK(!exo_p0_ack_start(&ack, id, 0, UINT32_C(0x80000000)));
    CHECK(exo_p0_ack_start(&ack, id, UINT32_MAX - 3, 10));
    CHECK(!exo_p0_ack_start(&ack, id, 0, 1));
    CHECK(exo_p0_ack_poll(&ack, &curr, UINT32_MAX) == EXO_P0_WAITING);
    curr.phase = EXO_P0_PEER_READY;
    CHECK(exo_p0_ack_poll(&ack, &curr, 0) == EXO_P0_READY_SEEN);
    CHECK(exo_p0_ack_poll(&ack, NULL, 1) == EXO_P0_WAITING);
    CHECK(ack.phase == EXO_P0_READY_SEEN);
    curr.phase = EXO_P0_PEER_COMPLETED;
    CHECK(exo_p0_ack_poll(&ack, &curr, 2) == EXO_P0_COMPLETED);
    CHECK(exo_p0_ack_poll(&ack, NULL, 6) == EXO_P0_COMPLETED);

    ack = (struct exo_p0_ack){0};
    CHECK(exo_p0_ack_start(&ack, id, UINT32_MAX - 3, 10));
    curr.phase = EXO_P0_PEER_READY;
    CHECK(exo_p0_ack_poll(&ack, &curr, 0) == EXO_P0_READY_SEEN);
    curr.phase = EXO_P0_PEER_COMPLETED;
    CHECK(exo_p0_ack_poll(&ack, &curr, 6) == EXO_P0_TIMED_OUT);
    CHECK(exo_p0_ack_poll(&ack, &curr, 7) == EXO_P0_TIMED_OUT);

    ack = (struct exo_p0_ack){0};
    CHECK(exo_p0_ack_start(&ack, id, 10, 10));
    CHECK(exo_p0_ack_poll(&ack, &curr, 11) == EXO_P0_REFUSED);
    curr.phase = EXO_P0_PEER_READY;
    CHECK(exo_p0_ack_poll(&ack, &curr, 12) == EXO_P0_REFUSED);

    for (unsigned i = 0; i < 5; ++i) {
        ack = (struct exo_p0_ack){0};
        CHECK(exo_p0_ack_start(&ack, id, 10, 10));
        CHECK(exo_p0_ack_poll(&ack, &curr, 11) == EXO_P0_READY_SEEN);
        struct exo_p0_observation other = curr;
        if (i == 0) ++other.identity.launch;
        if (i == 1) ++other.identity.reservation;
        if (i == 2) ++other.identity.generation;
        if (i == 3) other.phase = EXO_P0_PEER_STARTING;
        if (i == 4) other.phase = EXO_P0_PEER_REFUSED;
        CHECK(exo_p0_ack_poll(&ack, &other, 12) == EXO_P0_REFUSED);
        CHECK(exo_p0_ack_poll(&ack, &curr, 13) == EXO_P0_REFUSED);
    }
    puts("Exoboot P0 paired readiness and completion model: PASS");
    return 0;
}
