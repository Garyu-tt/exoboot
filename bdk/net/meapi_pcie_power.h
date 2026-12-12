/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_POWER_H
#define EXO_MEAPI_PCIE_POWER_H
#include "meapi_pcie_resource.h"

/* Controller-only preparation, NOT complete PHY startup. Resets remain
 * asserted. Caller owns the serialized controller domain. */
#define PR_POWER_COLD (PR_PCIE_RESET|PR_AFI_RESET|PR_PCIE_X_RESET)
#define PR_POWER_PREPARED (PR_POWER_COLD|PR_POWER_ON|PR_AFI_CLOCK|PR_PCIE_CLOCK)
#define PR_POWER_MAX_POLLS 64u
#define PR_POWER_PARKED (PR_POWER_COLD|PR_POWER_ON)
/* Classification only, not authorization. Shared reset asserted is a
 * hard stop even when the private domain is already powered. */
enum pr_power_start { PR_START_INVALID, PR_START_SHARED_RESET,
    PR_START_COLD, PR_START_PARKED, PR_START_OTHER };
enum pr_power_start pr_power_classify(const struct pr_snapshot *snapshot);
enum pr_power_result { PR_POWER_OK, PR_POWER_DENIED, PR_POWER_RESTORED,
    PR_POWER_UNCERTAIN };
enum pr_power_action { PR_POWER_GATE_ON, PR_POWER_AFI_ON, PR_POWER_PEX_ON,
    PR_POWER_PEX_OFF, PR_POWER_AFI_OFF, PR_POWER_GATE_OFF };
enum pr_power_ack { PR_POWER_APPLIED, PR_POWER_REJECTED, PR_POWER_UNKNOWN };
/* REJECTED guarantees no operation was issued. UNKNOWN may have changed
 * hardware. APPLIED means issued; observation is still required. */
struct pr_power_ops {
    int (*snapshot)(void *,struct pr_snapshot *);
    enum pr_power_ack (*apply)(void *,enum pr_power_action);
    void (*wait)(void *);
};
/* Preconditions are supplied by the caller, never inferred from CAR.
 * No physical provider is qualified in R68l. */
struct pr_power_proof {
    unsigned exclusive, board, supplies, recovery, shared_untouched;
};
struct pr_power_session {
    struct pr_snapshot initial,last;
    unsigned active,uncertain;
    /* Bind the exact provider identity, callback tuple and context.
     * Caller retains ownership and lifetime of both until restoration. */
    const struct pr_power_ops *owner;
    struct pr_power_ops bound;
    void *context;
};
/* A matching snapshot is necessary, not sufficient for hardware writes. */
int pr_power_is_cold(const struct pr_snapshot *snapshot);
enum pr_power_result pr_power_prepare(const struct pr_power_ops *ops,void *ctx,
    const struct pr_power_proof *proof,unsigned polls,struct pr_power_session *session);
enum pr_power_result pr_power_release(const struct pr_power_ops *ops,void *ctx,
    unsigned polls,struct pr_power_session *session);
#endif
