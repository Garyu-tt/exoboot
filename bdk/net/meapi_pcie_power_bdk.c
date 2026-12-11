/* SPDX-License-Identifier: GPL-2.0-only */
#include <soc/clock.h>
#include <soc/pmc.h>
#include <soc/t210.h>
#include "meapi_pcie_power_bdk.h"

static int known(uint32_t chip)
{
    return chip==GP_HIDREV_MAJOR_T210||chip==GP_HIDREV_MAJOR_T210B01;
}
int pr_power_plan(const struct pr_snapshot *s,enum pr_power_action action,
    struct pr_power_command *out)
{
    if(!s||!out||!known(s->chip))return 0;
    struct pr_power_command c;
    uint32_t required;
    switch(action){
    case PR_POWER_GATE_ON:
        required=PR_POWER_COLD;c=(struct pr_power_command){PR_PRIMITIVE_GATE,1};break;
    case PR_POWER_AFI_ON:
        required=PR_POWER_COLD|PR_POWER_ON;
        c=(struct pr_power_command){PR_PRIMITIVE_CLOCK_SET,BIT(CLK_U_AFI)};break;
    case PR_POWER_PEX_ON:
        required=PR_POWER_COLD|PR_POWER_ON|PR_AFI_CLOCK;
        c=(struct pr_power_command){PR_PRIMITIVE_CLOCK_SET,BIT(CLK_U_PCIE)};break;
    case PR_POWER_PEX_OFF:
        required=PR_POWER_PREPARED;
        c=(struct pr_power_command){PR_PRIMITIVE_CLOCK_CLEAR,BIT(CLK_U_PCIE)};break;
    case PR_POWER_AFI_OFF:
        required=PR_POWER_COLD|PR_POWER_ON|PR_AFI_CLOCK;
        c=(struct pr_power_command){PR_PRIMITIVE_CLOCK_CLEAR,BIT(CLK_U_AFI)};break;
    case PR_POWER_GATE_OFF:
        required=PR_POWER_COLD|PR_POWER_ON;
        c=(struct pr_power_command){PR_PRIMITIVE_GATE,0};break;
    default:return 0;
    }
    if(s->flags!=required)return 0;
    *out=c;
    return 1;
}
int pr_power_capture_evidence(int (*snapshot)(void *,struct pr_snapshot *),
    pr_power_read_fn read,void *ctx,struct pr_power_evidence *out)
{
    if(!snapshot||!read||!out)return 0;
    struct pr_snapshot s,t;
    uint32_t a[PR_POWER_REG_COUNT],b[PR_POWER_REG_COUNT];
    if(!snapshot(ctx,&s)||!known(s.chip)||(s.flags&~255u))return 0;
    for(unsigned i=0;i<PR_POWER_REG_COUNT;i++)
        if(!read(ctx,(enum pr_power_reg)i,&a[i])||a[i]==UINT32_MAX)return 0;
    if(!snapshot(ctx,&t)||s.chip!=t.chip||s.flags!=t.flags)return 0;
    for(unsigned i=0;i<PR_POWER_REG_COUNT;i++)
        if(!read(ctx,(enum pr_power_reg)i,&b[i])||a[i]!=b[i])return 0;
    if(!snapshot(ctx,&t)||s.chip!=t.chip||s.flags!=t.flags)return 0;
    struct pr_power_evidence e={.chip=s.chip,.flags=s.flags,
        .clamp_raw=a[0],.plle_base=a[1],.plle_misc=a[2],.plle_aux=a[3]};
    /* Upstream Linux v6.12 T210 PLLE semantics. B01 remains raw only. */
    if(s.chip==GP_HIDREV_MAJOR_T210){
        e.clamp_bit=!!(a[0]&BIT(POWER_RAIL_PCIE));
        e.plle_enabled=!!(a[1]&BIT(31));
        e.plle_locked=!!(a[2]&BIT(11));
        e.plle_sequence=!!(a[3]&BIT(24));
        e.decoded=1;
    }
    *out=e;
    return 1;
}
#ifdef EXO_PCIE_POWER_BDK
#include <soc/timer.h>
static int bdk_snapshot(void *ctx,struct pr_snapshot *out)
{
    (void)ctx;return pr_bdk_capture(out);
}
static int bdk_read(void *ctx,enum pr_power_reg reg,uint32_t *value)
{
    (void)ctx;
    switch(reg){
    case PR_POWER_REG_CLAMP:*value=PMC(APBDEV_PMC_CLAMP_STATUS);return 1;
    case PR_POWER_REG_PLLE_BASE:*value=CLOCK(CLK_RST_CONTROLLER_PLLE_BASE);return 1;
    case PR_POWER_REG_PLLE_MISC:*value=CLOCK(CLK_RST_CONTROLLER_PLLE_MISC);return 1;
    case PR_POWER_REG_PLLE_AUX:*value=CLOCK(CLK_RST_CONTROLLER_PLLE_AUX);return 1;
    default:return 0;
    }
}
int pr_bdk_power_evidence(struct pr_power_evidence *out)
{
    return pr_power_capture_evidence(bdk_snapshot,bdk_read,0,out);
}
/* Compile and link the real private-domain provider, but do not
 * execute it until independent hardware qualification exists. */
static enum pr_power_ack bdk_apply(void *ctx,enum pr_power_action action)
{
    (void)ctx;
    struct pr_snapshot s;
    struct pr_power_command command;
    if(!bdk_snapshot(0,&s)||!pr_power_plan(&s,action,&command))
        return PR_POWER_REJECTED;
    /* This provider is not enabled in the production build. The limited
     * action set leaves private resets asserted; full qualification must
     * include supplies, clamp order, PLLE, MBIST and USB recovery. */
#ifdef EXO_PCIE_POWER_EXPERIMENTAL
    switch(command.primitive){
    case PR_PRIMITIVE_GATE:
        return pmc_domain_pwrgate_set(POWER_RAIL_PCIE,command.value)?
            PR_POWER_UNKNOWN:PR_POWER_APPLIED;
    case PR_PRIMITIVE_CLOCK_SET:
        CLOCK(CLK_RST_CONTROLLER_CLK_ENB_U_SET)=command.value;
        return PR_POWER_APPLIED;
    case PR_PRIMITIVE_CLOCK_CLEAR:
        CLOCK(CLK_RST_CONTROLLER_CLK_ENB_U_CLR)=command.value;
        return PR_POWER_APPLIED;
    }
#endif
    return PR_POWER_REJECTED;
}
static void bdk_wait(void *ctx){(void)ctx;usleep(1);}
const struct pr_power_ops *pr_bdk_power_ops(void)
{
    static const struct pr_power_ops ops={bdk_snapshot,bdk_apply,bdk_wait};
    return &ops;
}
#endif
