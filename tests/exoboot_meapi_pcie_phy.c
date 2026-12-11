/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_phy.h"

int main(void)
{
    unsigned profiles=0;
    for(unsigned chip=0;chip<16;chip++)
    for(unsigned sub=0;sub<16;sub++){
        struct pr_board_profile p={.board=99,.chip=99,.wlan_lane=99,
            .usb_ss_lane=99,.usb_mux_lanes=99,.root_port=99};
        int expected=(chip==1&&sub==0)||(chip==2&&(sub==1||sub==2||sub==4));
        assert(pr_phy_board_profile(chip,sub,&p)==expected);
        if(expected){
            assert(p.chip==chip&&p.wlan_lane==1&&p.root_port==1);
            assert(p.usb_ss_lane==(chip==1?64u:32u));
            assert(p.usb_mux_lanes==(chip==1?96u:50u));
            assert(!(p.wlan_lane&p.usb_mux_lanes));
            assert(p.usb_ss_lane&p.usb_mux_lanes);
            assert(p.board==(chip==1?PR_BOARD_ICOSA:
                sub==1?PR_BOARD_IOWA:sub==2?PR_BOARD_HOAG:PR_BOARD_AULA));
            profiles++;
        }else assert(p.board==99&&p.chip==99&&p.wlan_lane==99&&
            p.usb_ss_lane==99&&p.usb_mux_lanes==99&&p.root_port==99);
    }
    assert(profiles==4&&!pr_phy_board_profile(1,0,0));
    puts("PCIe board profiles: 256 chip/subtype combinations, 4 matched PASS");
    unsigned combinations=0,accepted=0;
    for(unsigned chip=1;chip<=2;chip++)
    for(unsigned f=0;f<256;f++)
    for(unsigned proof=0;proof<4;proof++)
    for(unsigned l=1;l<=64;l<<=1){
        struct pr_snapshot s={chip,f};
        struct pr_phy_topology t={chip,l,PR_PHY_LANES^l,proof&1,proof>>1};
        struct pr_phy_lease lease={0};
        int expected=f==7&&proof==3;
        assert((pr_phy_controller_check(&s)==PR_PHY_OK)==(f==7));
        enum pr_phy_result r=pr_phy_acquire(&lease,&s,&t,l);
        assert((r==PR_PHY_OK)==expected);
        if(expected){
            accepted++;
            assert(lease.lane==l);
            assert(pr_phy_revalidate(&lease,&s,&t)==PR_PHY_OK);
            assert(pr_phy_acquire(&lease,&s,&t,l)==PR_PHY_BUSY);
            for(unsigned next=0;next<256;next++){
                struct pr_snapshot n={chip,next};
                assert((pr_phy_revalidate(&lease,&n,&t)==PR_PHY_OK)==(next==f));
            }
            struct pr_phy_topology n=t;
            n.usb_lanes=0;
            assert(pr_phy_revalidate(&lease,&s,&n)==PR_PHY_CHANGED);
            n=t;n.usb_lanes|=l;
            assert(pr_phy_revalidate(&lease,&s,&n)==PR_PHY_LANE_CONFLICT);
            n=t;n.board_verified=0;
            assert(pr_phy_revalidate(&lease,&s,&n)==PR_PHY_BOARD_UNKNOWN);
            n=t;n.pll_verified=0;
            assert(pr_phy_revalidate(&lease,&s,&n)==PR_PHY_PLL_UNVERIFIED);
            pr_phy_release(&lease);
            assert(!lease.lane&&!lease.snapshot.chip&&!lease.topology.chip);
        }else assert(!lease.lane&&!lease.snapshot.chip&&!lease.topology.chip);
        combinations++;
    }
    struct pr_snapshot s={1,7};
    struct pr_phy_topology t={1,1,2,1,1};
    struct pr_phy_lease lease={0};
    for(unsigned p=0;p<=127;p++)
    for(unsigned u=0;u<=127;u++){
        t.pcie_lanes=p;t.usb_lanes=u;
        assert((pr_phy_check(&s,&t,1)==PR_PHY_OK)==
               (!!(p&1)&&!(p&u)));
    }
    t=(struct pr_phy_topology){1,1,2,1,1};
    assert(pr_phy_check(&s,&t,0)==PR_PHY_INVALID);
    assert(pr_phy_check(&s,&t,3)==PR_PHY_INVALID);
    assert(pr_phy_check(&s,&t,128)==PR_PHY_INVALID);
    assert(pr_phy_check(0,&t,1)==PR_PHY_INVALID);
    assert(pr_phy_check(&s,0,1)==PR_PHY_INVALID);
    assert(pr_phy_acquire(0,&s,&t,1)==PR_PHY_INVALID);
    assert(pr_phy_revalidate(&lease,&s,&t)==PR_PHY_INVALID);
    s.chip=3;assert(pr_phy_check(&s,&t,1)==PR_PHY_INVALID);
    s.chip=2;assert(pr_phy_check(&s,&t,1)==PR_PHY_BOARD_UNKNOWN);
    s.chip=1;s.flags=256;assert(pr_phy_check(&s,&t,1)==PR_PHY_INVALID);
    s.flags=7;t.usb_lanes=128;assert(pr_phy_check(&s,&t,1)==PR_PHY_INVALID);
    pr_phy_release(0);
    printf("PCIe PHY reservation: %u state/proof/lane combinations, %u accepted, 16384 ownership pairs, %u revalidations PASS\n",
           combinations,accepted,accepted*256);
}
