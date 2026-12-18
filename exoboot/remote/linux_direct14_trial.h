/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_TRIAL_H
#define EXOBOOT_LINUX_DIRECT14_TRIAL_H

#include "../core/nyx_ab.h"

#ifdef EXO_R228_PROFILE14_TRIAL_B
#if EXO_R228_PROFILE14_TRIAL_B != 1
#error EXO_R228_PROFILE14_TRIAL_B must be 1 when defined
#endif
#if !defined(EXO_R228_PROFILE14_LAB) || !defined(EXO_AB_TRIAL_HOLD) || \
    !defined(EXO_CCPLEX_CHECKED_POWER)
#error The protected-A Profile14 trial requires its lab, hold and checked-power gates
#endif
#endif

/* Both fixed-asset admission and START use the actual IPL journal handoff.
 * This policy neither changes the journal nor grants CPU or DMA ownership. */
static inline int linux_direct14_trial_allowed(const struct ab_state *handoff,
    uint32_t runtime_marker)
{
#ifdef EXO_R228_PROFILE14_TRIAL_B
    /* A stays confirmed. Only the first B attempt may stage assets or START;
     * leave sequence room for the second attempt and ordinary rollback. */
    return ab_trial_running(handoff, runtime_marker) &&
        handoff->good == 0 && handoff->trial == 1 &&
        handoff->tries == AB_TRIES - 1u &&
        handoff->seq <= UINT32_MAX - 2u;
#else
    /* Preserve the original qualification policy, including both attempts.
     * Its caller already validates the IPL journal and non-confirming hold. */
    return handoff && handoff->good == 1 && handoff->trial == 0 &&
        runtime_marker == UINT32_C(0xa0);
#endif
}

#endif
