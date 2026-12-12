/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_uphy_bdk.h"
#include "meapi_pcie_power.h"
#include "meapi_uphy_clock.h"
int ub_bdk_admit(const struct pr_snapshot *s,unsigned proofs)
{
    return s&&s->chip==2&&s->flags==PR_POWER_PREPARED&&proofs==UB_BDK_ALL_PROOFS;
}
#ifdef EXO_UPHY_BDK_EXPERIMENTAL
#include <soc/t210.h>
#include <soc/timer.h>
#include <usb/usb_session.h>
#include "meapi_uphy_prepare_bdk.h"
struct ub_bdk_context {int (*proofs)(void *,unsigned *);void *ctx;uint32_t token;};
static int ready(void *arg)
{
    struct ub_bdk_context *c=arg;struct pr_snapshot s;unsigned proof=0;
    if(!exo_usb_phy_held(&exo_usb_gadget_session,c->token))return 0;
    if(!c->proofs(c->ctx,&proof)||!exo_usb_phy_held(&exo_usb_gadget_session,c->token)||
       !pr_bdk_capture(&s)||!ub_bdk_admit(&s,proof))return 0;
    if(!ub_clock_gate_enabled(CLOCK(UB_MGMT_CAR_OFFSET)))return 0;
    struct pr_board_profile b;
    if(!pr_bdk_board_profile(s.chip,&b)||b.wlan_lane!=1||b.usb_mux_lanes!=0x32)return 0;
    /* Live mux, not merely DTS. PADCTL accessibility is covered by proof. */
    return (XUSB_PADCTL(0x028)&0xfff000u)==0x5f4000u;
}
static int mux(void *c,uint32_t *v){if(!ready(c))return 0;*v=XUSB_PADCTL(0x028);return 1;}
static int offset(enum ub_reg r,unsigned *off)
{
    switch(r){
    case UB_CTL1:*off=0x360;return 1;
    case UB_CTL2:*off=0x364;return 1;
    case UB_CTL4:*off=0x36c;return 1;
    case UB_CTL8:*off=0x37c;return 1;
    case UB_CTL10:*off=0x384;return 1;
    case UB_CAR_CFG0:*off=0x51c;return 1;
    default:return 0;
    }
}
static int read_pll(void *c,enum ub_reg r,uint32_t *v)
{
    unsigned off;if(!offset(r,&off)||!ready(c))return 0;
    *v=r==UB_CAR_CFG0?CLOCK(off):XUSB_PADCTL(off);return 1;
}
static int write_pll(void *c,enum ub_reg r,uint32_t v)
{
    unsigned off;if(!offset(r,&off)||!ready(c))return 0;
    if(r==UB_CAR_CFG0){CLOCK(off)=v;(void)CLOCK(off);}
    else{XUSB_PADCTL(off)=v;(void)XUSB_PADCTL(0x028);}
    return 1;
}
static int lane_offset(unsigned lane,enum ub_lane_reg r,unsigned *off)
{
    if(lane>=6||(r!=UB_LANE_CTL1&&r!=UB_LANE_CTL8))return 0;
    *off=(r==UB_LANE_CTL1?0x460u:0x47cu)+lane*0x40u;return 1;
}
static int read_lane(void *c,unsigned lane,enum ub_lane_reg r,uint32_t *v)
{
    unsigned off;if(!lane_offset(lane,r,&off)||!ready(c))return 0;
    *v=XUSB_PADCTL(off);return 1;
}
static int write_lane(void *c,unsigned lane,enum ub_lane_reg r,uint32_t v)
{
    unsigned off;if(!lane_offset(lane,r,&off)||!ready(c))return 0;
    XUSB_PADCTL(off)=v;(void)XUSB_PADCTL(0x028);return 1;
}
static int wait_us(void *c,unsigned us){if(!ready(c))return 0;usleep(us);return 1;}
enum ub_result ub_bdk_initialize(struct ub_transaction *t,
    uint32_t phy_token,int (*proofs)(void *,unsigned *),void *ctx)
{
    if(!proofs||!t||t->phase!=UB_PHASE_IDLE)return UB_INVALID;
    if(!exo_usb_phy_held(&exo_usb_gadget_session,phy_token))return UB_BLOCKED;
    /* Slow I2C qualification before starting the time-sensitive calibration.
     * The existing per-operation readiness checks still protect CAR, mux
     * and external ownership. No PMIC changes are performed here. */
    unsigned proof=0;struct up_prep_sample sample;
    if(!proofs(ctx,&proof)||!exo_usb_phy_held(&exo_usb_gadget_session,phy_token)||
       !up_bdk_capture(&sample)||sample.status.obstacles||
       !ub_bdk_admit(&sample.resource,proof)||
       !exo_usb_phy_held(&exo_usb_gadget_session,phy_token))return UB_BLOCKED;
    struct ub_bdk_context c={proofs,ctx,phy_token};
    const struct ub_lane_ops l={ready,mux,read_lane,write_lane};
    const struct ub_ops p={ready,read_pll,write_pll,wait_us};
    enum ub_result result=ub_initialize(t,&l,&p,&c);
    if(result!=UB_OK&&t->phase>=UB_PHASE_LANES&&t->phase<UB_PHASE_DONE)
        (void)exo_usb_phy_quarantine(&exo_usb_gadget_session,phy_token);
    return result;
}
#endif
