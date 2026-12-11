/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_phy.h"

int main(void)
{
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
