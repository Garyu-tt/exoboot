/* SPDX-License-Identifier: GPL-2.0-only */
#include <soc/t210.h>
#include "meapi_pcie_phy.h"

int pr_phy_board_profile(uint32_t chip,uint32_t subtype,struct pr_board_profile *out)
{
    if(!out)return 0;
    struct pr_board_profile p={.chip=chip,.wlan_lane=1u,.root_port=1u};
    if(chip==GP_HIDREV_MAJOR_T210&&subtype==0){
        p.board=PR_BOARD_ICOSA;
        p.usb_ss_lane=1u<<6;
        p.usb_mux_lanes=(1u<<5)|(1u<<6);
    }else if(chip==GP_HIDREV_MAJOR_T210B01){
        switch(subtype){
        case 1:p.board=PR_BOARD_IOWA;break;
        case 2:p.board=PR_BOARD_HOAG;break;
        case 4:p.board=PR_BOARD_AULA;break;
        default:return 0;
        }
        p.usb_ss_lane=1u<<5;
        p.usb_mux_lanes=(1u<<1)|(1u<<4)|(1u<<5);
    }else return 0;
    *out=p;
    return 1;
}

#define PR_SHARED_RESETS (PR_PADCTL_RESET|PR_UPHY_RESET)
#define PR_CONTROLLER_RESETS (PR_PCIE_RESET|PR_AFI_RESET|PR_PCIE_X_RESET)
#define PR_CONTROLLER_CLOCKS (PR_PCIE_CLOCK|PR_AFI_CLOCK)

enum pr_phy_result pr_phy_controller_check(const struct pr_snapshot *s)
{
    if(!s||(s->flags&~255u)||
       (s->chip!=GP_HIDREV_MAJOR_T210&&s->chip!=GP_HIDREV_MAJOR_T210B01))
        return PR_PHY_INVALID;
    if(s->flags&PR_SHARED_RESETS)return PR_PHY_SHARED_RESET;
    if(!(s->flags&PR_POWER_ON)||
       (s->flags&PR_CONTROLLER_CLOCKS)!=PR_CONTROLLER_CLOCKS||
       (s->flags&PR_CONTROLLER_RESETS))return PR_PHY_CONTROLLER_UNREADY;
    return PR_PHY_OK;
}

enum pr_phy_result pr_phy_check(const struct pr_snapshot *s,
    const struct pr_phy_topology *t,uint32_t lane)
{
    if(!s||!t||!lane||(lane&(lane-1))||(lane&~PR_PHY_LANES)||
       (s->flags&~255u)||
       (s->chip!=GP_HIDREV_MAJOR_T210&&s->chip!=GP_HIDREV_MAJOR_T210B01)||
       t->board_verified>1||t->pll_verified>1||
       ((t->pcie_lanes|t->usb_lanes)&~PR_PHY_LANES))
        return PR_PHY_INVALID;
    if(!t->board_verified||t->chip!=s->chip)
        return PR_PHY_BOARD_UNKNOWN;
    if((t->pcie_lanes&t->usb_lanes)||!(t->pcie_lanes&lane)||
       (t->usb_lanes&lane))
        return PR_PHY_LANE_CONFLICT;
    if(s->flags&PR_SHARED_RESETS)
        return PR_PHY_SHARED_RESET;
    if(!t->pll_verified)
        return PR_PHY_PLL_UNVERIFIED;
    return pr_phy_controller_check(s);
}

enum pr_phy_result pr_phy_acquire(struct pr_phy_lease *lease,
    const struct pr_snapshot *s,const struct pr_phy_topology *t,uint32_t lane)
{
    if(!lease)return PR_PHY_INVALID;
    if(lease->lane)return PR_PHY_BUSY;
    enum pr_phy_result result=pr_phy_check(s,t,lane);
    if(result==PR_PHY_OK)
        *lease=(struct pr_phy_lease){*s,*t,lane};
    return result;
}

enum pr_phy_result pr_phy_revalidate(const struct pr_phy_lease *lease,
    const struct pr_snapshot *s,const struct pr_phy_topology *t)
{
    if(!lease||!lease->lane)return PR_PHY_INVALID;
    enum pr_phy_result result=pr_phy_check(s,t,lease->lane);
    if(result!=PR_PHY_OK)return result;
    if(lease->snapshot.chip!=s->chip||lease->snapshot.flags!=s->flags||
       lease->topology.chip!=t->chip||
       lease->topology.pcie_lanes!=t->pcie_lanes||
       lease->topology.usb_lanes!=t->usb_lanes||
       lease->topology.board_verified!=t->board_verified||
       lease->topology.pll_verified!=t->pll_verified)
        return PR_PHY_CHANGED;
    return PR_PHY_OK;
}
void pr_phy_release(struct pr_phy_lease *lease)
{
    if(lease)*lease=(struct pr_phy_lease){0};
}
