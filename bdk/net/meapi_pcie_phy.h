/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_PHY_H
#define EXO_MEAPI_PCIE_PHY_H
#include "meapi_pcie_resource.h"

/* Seven PEX UPHY lanes on T210, six on B01. This is a software reservation,
 * not a PADCTL mux change, PLL operation, or physical link assertion. */
#define PR_PHY_LANES 0x7fu
#define PR_PHY_LANES_B01 0x3fu

/* Reference wiring, not a live mux/PLL measurement or lease proof. */
enum pr_board { PR_BOARD_ICOSA=1, PR_BOARD_IOWA, PR_BOARD_HOAG, PR_BOARD_AULA };
struct pr_board_profile {
    enum pr_board board;
    uint32_t chip,wlan_lane,usb_ss_lane,usb_mux_lanes,root_port;
};
/* B01 subtype is ODM4 bits 19:16; T210 uses subtype zero.
 * Output unchanged on unknown or mismatched input. */
int pr_phy_board_profile(uint32_t chip,uint32_t subtype,struct pr_board_profile *out);
int pr_bdk_board_profile(uint32_t chip,struct pr_board_profile *out);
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

/* PADCTL register evidence; not physical link or lease authorization. */
enum pr_pad_reg { PR_PAD_MUX, PR_PAD_PLL };
enum pr_pad_result { PR_PAD_OK, PR_PAD_BLOCKED, PR_PAD_UNSTABLE, PR_PAD_INVALID };
struct pr_pad_evidence {
    uint32_t chip, pcie_x1, pcie_x4, usb, sata, iddq_disabled;
    unsigned pll_enabled, pll_locked, pll_sleep, pll_iddq, pll_override;
    unsigned routing_matches;
};
typedef int (*pr_pad_resource_fn)(void *ctx,struct pr_snapshot *out);
typedef int (*pr_pad_read_fn)(void *ctx,enum pr_pad_reg reg,uint32_t *value);
/* Samples resources around two raw reads of both registers.
 * The caller must serialize resource transitions and qualify access.
 * No output modification on failure. */
enum pr_pad_result pr_pad_capture(pr_pad_resource_fn resources,
    pr_pad_read_fn read,void *ctx,const struct pr_board_profile *board,
    struct pr_pad_evidence *out);
int pr_pad_decode(const struct pr_board_profile *board,uint32_t mux,
    uint32_t pll,struct pr_pad_evidence *out);
/* Hardware path defaults to denied until PADCTL accessibility is qualified. */
enum pr_pad_result pr_bdk_pad_capture(const struct pr_board_profile *board,
    unsigned access_qualified,struct pr_pad_evidence *out);
#endif
