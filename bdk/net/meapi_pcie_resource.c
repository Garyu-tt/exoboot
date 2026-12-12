/* SPDX-License-Identifier: GPL-2.0-only */
#include <soc/clock.h>
#include <soc/pmc.h>
#include <soc/t210.h>
#include "meapi_pcie_resource.h"

static int pr_once(pr_read_fn read,void *ctx,struct pr_snapshot *out)
{
    uint32_t v[PR_REG_COUNT];
    if(!read(ctx,PR_CHIP,&v[PR_CHIP]))return 0;
    if(v[PR_CHIP]!=GP_HIDREV_MAJOR_T210&&v[PR_CHIP]!=GP_HIDREV_MAJOR_T210B01)return 0;
    for(unsigned i=1;i<PR_REG_COUNT;i++)
        if(!read(ctx,(enum pr_reg)i,&v[i]))return 0;
    uint32_t f=0;
    if(v[PR_POWER]&BIT(POWER_RAIL_PCIE))f|=PR_POWER_ON;
    if(v[PR_CLOCK_U]&BIT(CLK_U_PCIE))f|=PR_PCIE_CLOCK;
    if(v[PR_CLOCK_U]&BIT(CLK_U_AFI))f|=PR_AFI_CLOCK;
    if(v[PR_RESET_U]&BIT(CLK_U_PCIE))f|=PR_PCIE_RESET;
    if(v[PR_RESET_U]&BIT(CLK_U_AFI))f|=PR_AFI_RESET;
    if(v[PR_RESET_U]&BIT(CLK_U_PCIEXCLK))f|=PR_PCIE_X_RESET;
    if(v[PR_RESET_W]&BIT(CLK_W_XUSB_PADCTL))f|=PR_PADCTL_RESET;
    if(v[PR_RESET_Y]&BIT(CLK_Y_PEX_USB_UPHY))f|=PR_UPHY_RESET;
    *out=(struct pr_snapshot){v[PR_CHIP],f};
    return 1;
}
int pr_capture(pr_read_fn read,void *ctx,struct pr_snapshot *out)
{
    struct pr_snapshot a,b;
    if(!read||!out||!pr_once(read,ctx,&a)||!pr_once(read,ctx,&b)||
       a.chip!=b.chip||a.flags!=b.flags)return 0;
    *out=b;
    return 1;
}
