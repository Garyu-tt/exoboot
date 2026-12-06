/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_BMC_H
#define EXO_BMC_H
#include <stdint.h>
enum exo_bmc_cap {
    EXO_BMC_STATUS=1u, EXO_BMC_HEARTBEAT=2u, EXO_BMC_RECOVERY=4u
};
#define EXO_BMC_KNOWN (EXO_BMC_STATUS|EXO_BMC_HEARTBEAT|EXO_BMC_RECOVERY)
#define EXO_BMC_ABI 1u
/* Only providers implementing bounded operations may be registered.
 * No probing at boot: opt-in callers supply validated capabilities.
 * No power/reset or firmware-writing interface in this revision. */
struct exo_bmc {
    uint32_t abi, caps;
    void *context;
    int (*heartbeat)(void *);
};
static inline uint32_t exo_bmc_caps(const struct exo_bmc *p, int enabled)
{
    if (!enabled || !p || p->abi!=EXO_BMC_ABI) return 0;
    uint32_t c=p->caps & EXO_BMC_KNOWN;
    if (!p->heartbeat) c &= ~EXO_BMC_HEARTBEAT;
    /* No status/recovery callbacks in v1: never advertise them. */
    return c & EXO_BMC_HEARTBEAT;
}
/* Return values are diagnostic only, never permission to boot. */
static inline int exo_bmc_tick(const struct exo_bmc *p, int enabled)
{
    if (!(exo_bmc_caps(p,enabled)&EXO_BMC_HEARTBEAT)) return 0;
    return p->heartbeat(p->context);
}
#endif
