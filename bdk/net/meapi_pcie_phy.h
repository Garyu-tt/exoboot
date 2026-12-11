/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_PHY_H
#define EXO_MEAPI_PCIE_PHY_H
#include "meapi_pcie_resource.h"

/* Seven PEX UPHY lanes on T210. This is a software reservation,
 * not a PADCTL mux change, PLL operation, or physical link assertion. */
#define PR_PHY_LANES 0x7fu
enum pr_phy_result {
    PR_PHY_OK, PR_PHY_INVALID, PR_PHY_BOARD_UNKNOWN, PR_PHY_LANE_CONFLICT,
    PR_PHY_SHARED_RESET, PR_PHY_CONTROLLER_UNREADY, PR_PHY_PLL_UNVERIFIED,
    PR_PHY_BUSY, PR_PHY_CHANGED
};
struct pr_phy_topology {
    uint32_t chip;
    uint32_t pcie_lanes, usb_lanes;
    /* Verified board-specific topology and current shared PLL readiness.
     * Do not derive these from HIDREV or CAR reset state alone. */
    unsigned board_verified, pll_verified;
};
struct pr_phy_lease {
    struct pr_snapshot snapshot;
    struct pr_phy_topology topology;
    uint32_t lane;
};
/* Caller serializes access and supplies freshly verified observations.
 * Zero initialize lease. No I/O; failures leave the lease unchanged.
 * Only one lane may be reserved at a time. */
/* CAR/PMC prerequisites only; OK does not mean that the PHY is ready. */
enum pr_phy_result pr_phy_controller_check(const struct pr_snapshot *s);
enum pr_phy_result pr_phy_check(const struct pr_snapshot *s,
    const struct pr_phy_topology *t,uint32_t lane);
enum pr_phy_result pr_phy_acquire(struct pr_phy_lease *lease,
    const struct pr_snapshot *s,const struct pr_phy_topology *t,uint32_t lane);
enum pr_phy_result pr_phy_revalidate(const struct pr_phy_lease *lease,
    const struct pr_snapshot *s,const struct pr_phy_topology *t);
void pr_phy_release(struct pr_phy_lease *lease);
#endif
