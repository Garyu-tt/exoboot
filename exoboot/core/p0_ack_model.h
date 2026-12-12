/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_ACK_MODEL_H
#define EXOBOOT_P0_ACK_MODEL_H
#include <stdint.h>

struct exo_p0_identity {
    uint64_t launch, reservation, generation;
};

enum exo_p0_peer_phase {
    EXO_P0_PEER_STARTING = 1,
    EXO_P0_PEER_READY,
    EXO_P0_PEER_COMPLETED,
    EXO_P0_PEER_REFUSED
};

enum exo_p0_poll {
    EXO_P0_INVALID,
    EXO_P0_WAITING,
    EXO_P0_READY_SEEN,
    EXO_P0_COMPLETED,
    EXO_P0_REFUSED,
    EXO_P0_TIMED_OUT
};

struct exo_p0_observation {
    struct exo_p0_identity identity;
    enum exo_p0_peer_phase phase;
};
struct exo_p0_ack {
    struct exo_p0_identity expected;
    uint32_t start, budget;
    enum exo_p0_poll phase;
};

static inline int exo_p0_ack_start(struct exo_p0_ack *ack, struct exo_p0_identity expected,
                                   uint32_t now, uint32_t budget)
{
    if (!ack || ack->phase != EXO_P0_INVALID || !expected.launch ||
        !expected.reservation || !expected.generation ||
        !budget || budget >= UINT32_C(0x80000000))
        return 0;
    *ack = (struct exo_p0_ack){expected, now, budget, EXO_P0_WAITING};
    return 1;
}

/* Pure host-testable state machine. The caller, not this model, obtains a
 * synchronized current observation from the platform owner. READY_SEEN only
 * records history; it is neither permission to start nor a grant of memory.
 * Refusal, timeout and completion do not release resources. Poll using one
 * monotonic counter and do not allow a full counter wrap between observations. */
static inline enum exo_p0_poll exo_p0_ack_poll(struct exo_p0_ack *ack,
                                               const struct exo_p0_observation *current,
                                               uint32_t now)
{
    if (!ack) return EXO_P0_INVALID;
    if (ack->phase != EXO_P0_WAITING && ack->phase != EXO_P0_READY_SEEN)
        return ack->phase;
    if ((uint32_t)(now - ack->start) >= ack->budget)
        return ack->phase = EXO_P0_TIMED_OUT;
    if (!current) return EXO_P0_WAITING;
    if (current->identity.launch != ack->expected.launch ||
        current->identity.reservation != ack->expected.reservation ||
        current->identity.generation != ack->expected.generation)
        return ack->phase = EXO_P0_REFUSED;
    switch (current->phase) {
    case EXO_P0_PEER_STARTING:
        if (ack->phase == EXO_P0_WAITING) return EXO_P0_WAITING;
        return ack->phase = EXO_P0_REFUSED;
    case EXO_P0_PEER_READY:
        return ack->phase = EXO_P0_READY_SEEN;
    case EXO_P0_PEER_COMPLETED:
        return ack->phase = (ack->phase == EXO_P0_READY_SEEN ?
                             EXO_P0_COMPLETED : EXO_P0_REFUSED);
    default:
        return ack->phase = EXO_P0_REFUSED;
    }
}
#endif
