/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_HANDOFF_H
#define EXO_MEAPI_PCIE_HANDOFF_H
#include "meapi_pcie_power_bdk.h"

enum pr_handoff_result {
    PR_HANDOFF_READY, PR_HANDOFF_INVALID, PR_HANDOFF_STATE,
    PR_HANDOFF_ISOLATION, PR_HANDOFF_REFERENCE, PR_HANDOFF_PROOF
};
/* Independent provider evidence, not inferred from a clamp status bit
 * or PLL lock. No physical proof provider is installed. */
struct pr_handoff_proof {
    unsigned isolation_released,reference_delivered,exclusive,recovery;
};
struct pr_handoff_command {
    uint32_t reset_mask;
    struct pr_snapshot before,after;
};
/* Adopt existing PLLE only; never change shared clock registers.
 * Stage is AFI reset release only, PEX and PCIEXCLK stay asserted.
 * Erista only until B01 register semantics are qualified. */
enum pr_handoff_result pr_handoff_plan(const struct pr_snapshot *s,
    const struct pr_power_evidence *e,const struct pr_handoff_proof *p,
    struct pr_handoff_command *out);
/* Observational confirmation, not proof of link or bus accessibility. */
int pr_handoff_confirm(const struct pr_handoff_command *c,
    const struct pr_power_evidence *before,const struct pr_power_evidence *after);
#endif
