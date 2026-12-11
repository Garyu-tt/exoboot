/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_RESOURCE_H
#define EXO_MEAPI_PCIE_RESOURCE_H
#include <stdint.h>
/* Read-only CAR/PMC status snapshot, never an authorization to enable PCIe.
 * No PADCTL/AFI/endpoint accesses and no inference about physical link. */
enum pr_reg { PR_CHIP, PR_POWER, PR_CLOCK_U, PR_RESET_U, PR_RESET_W, PR_RESET_Y, PR_REG_COUNT };
enum pr_flag { PR_POWER_ON=1u, PR_PCIE_CLOCK=2u, PR_AFI_CLOCK=4u,
    PR_PCIE_RESET=8u, PR_AFI_RESET=16u, PR_PCIE_X_RESET=32u,
    PR_PADCTL_RESET=64u, PR_UPHY_RESET=128u };
struct pr_snapshot { uint32_t chip, flags; };
typedef int (*pr_read_fn)(void *ctx,enum pr_reg reg,uint32_t *value);
/* CHIP is raw HIDREV major field, not a guessed board identity.
 * Two consecutive consistent observations required. Output unchanged on failure. */
int pr_capture(pr_read_fn read,void *ctx,struct pr_snapshot *out);
/* Nyx BDK reader: read always-on registers only. */
int pr_bdk_capture(struct pr_snapshot *out);
#endif
