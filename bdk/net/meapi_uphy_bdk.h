/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_UPHY_BDK_H
#define EXO_MEAPI_UPHY_BDK_H
#include "meapi_uphy_b01.h"
#include "meapi_pcie_phy.h"
/* Necessary but not sufficient admission conditions. Live ownership and
 * electrical qualification must come from a separate board owner. */
int ub_bdk_admit(const struct pr_snapshot *,unsigned);
#define UB_BDK_ALL_PROOFS 0x3fu
/* Exclusive shared PHY, USB3 quiescent, qualified rails, reference clock,
 * isolation and independent recovery. Never synthesize these from flags. */
enum ub_bdk_proof {
    UB_EXCLUSIVE=1, UB_USB_QUIESCENT=2, UB_RAILS=4, UB_REFCLK=8,
    UB_ISOLATION=16, UB_RECOVERY=32
};
#ifdef EXO_UPHY_BDK_EXPERIMENTAL
enum ub_result ub_bdk_initialize(struct ub_transaction *,
    uint32_t phy_token,int (*proofs)(void *,unsigned *),void *);
#endif
#endif
