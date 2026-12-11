/* SPDX-License-Identifier: GPL-2.0-only */
#include <soc/clock.h>
#include <soc/pmc.h>
#include <soc/t210.h>
#include "meapi_pcie_resource.h"

/* BDK's existing always-on register accessors. Do not read a gated PCIe
 * or PADCTL register; do not write clocks, power gates, resets or muxes. */
static int pr_bdk_read(void *ctx,enum pr_reg reg,uint32_t *value)
{
    (void)ctx;
    switch(reg){
    case PR_CHIP:*value=(APB_MISC(APB_MISC_GP_HIDREV)>>4)&15u;break;
    case PR_POWER:*value=PMC(APBDEV_PMC_PWRGATE_STATUS);break;
    case PR_CLOCK_U:*value=CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_U);break;
    case PR_RESET_U:*value=CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_U);break;
    case PR_RESET_W:*value=CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_W);break;
    case PR_RESET_Y:*value=CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_Y);break;
    default:return 0;
    }
    return 1;
}
int pr_bdk_capture(struct pr_snapshot *out)
{
    return pr_capture(pr_bdk_read,0,out);
}
