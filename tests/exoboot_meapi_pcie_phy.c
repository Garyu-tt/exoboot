/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_phy.h"

struct pad_fixture {
    struct pr_snapshot snapshot;
    uint32_t mux,pll;
    unsigned resource_calls,read_calls,fail_resource,fail_read,change_resource,change_read;
};
static int pad_resources(void *ctx,struct pr_snapshot *out)
{
    struct pad_fixture *f=ctx;
    unsigned n=++f->resource_calls;
    if(n==f->fail_resource)return 0;
    *out=f->snapshot;
    if(n==f->change_resource)out->flags^=PR_PADCTL_RESET;
    return 1;
}
static int pad_read(void *ctx,enum pr_pad_reg reg,uint32_t *out)
{
    struct pad_fixture *f=ctx;
    unsigned n=++f->read_calls;
    assert(reg==(n%2?PR_PAD_MUX:PR_PAD_PLL));
    if(n==f->fail_read)return 0;
    *out=reg==PR_PAD_MUX?f->mux:f->pll;
    if(n==f->change_read)*out^=1;
    return 1;
}
static void test_pad(void)
{
    unsigned mux_cases=0,pll_cases=0;
    for(unsigned chip=1;chip<=2;chip++){
        struct pr_board_profile b;
        assert(pr_phy_board_profile(chip,chip==1?0:1,&b));
        unsigned count=chip==1?7:6;
        uint32_t valid=(1u<<count)-1;
        for(unsigned mode=0;mode<(1u<<(2*count));mode++){
            struct pr_pad_evidence e;
            assert(pr_pad_decode(&b,mode<<12,0,&e));
            assert((e.pcie_x1|e.pcie_x4|e.usb|e.sata)==valid);
            assert(!(e.pcie_x1&e.usb)&&!(e.pcie_x4&e.sata));
            for(unsigned i=0;i<count;i++){
                uint32_t lane=1u<<i;
                unsigned code=(mode>>(2*i))&3u;
                assert(!!(e.pcie_x1&lane)==(code==0));
                assert(!!(e.usb&lane)==(code==1));
                assert(!!(e.sata&lane)==(code==2));
                assert(!!(e.pcie_x4&lane)==(code==3));
            }
            assert(e.routing_matches==((mode&3u)==0&&
                ((mode>>(2*(count-1)))&3u)==1));
            mux_cases++;
        }
        for(unsigned bits=0;bits<64;bits++){
            uint32_t pll=(bits&31u)|((bits&32u)<<10);
            struct pr_pad_evidence e;
            assert(pr_pad_decode(&b,valid<<1,pll,&e));
            assert(e.iddq_disabled==valid&&e.pll_locked==!!(bits&32u));
            assert(e.pll_enabled==!!(bits&8u)&&e.pll_sleep==((bits>>1)&3u));
            assert(e.pll_iddq==(bits&1u)&&e.pll_override==!!(bits&16u));
            pll_cases++;
        }
        uint32_t mux=1u<<(12+2*(count-1));
        struct pad_fixture f={.snapshot={chip,7},.mux=mux,.pll=0x8008};
        struct pr_pad_evidence e={.chip=99};
        assert(pr_pad_capture(pad_resources,pad_read,&f,&b,&e)==PR_PAD_OK);
        assert(f.resource_calls==3&&f.read_calls==4&&e.routing_matches&&e.pll_locked);
        for(unsigned fail=1;fail<=4;fail++){
            f=(struct pad_fixture){.snapshot={chip,7},.mux=mux,.pll=0x8008,.fail_read=fail};
            e.chip=99;
            assert(pr_pad_capture(pad_resources,pad_read,&f,&b,&e)==PR_PAD_UNSTABLE&&e.chip==99);
        }
        for(unsigned fail=1;fail<=3;fail++){
            f=(struct pad_fixture){.snapshot={chip,7},.mux=mux,.pll=0x8008,.fail_resource=fail};
            assert(pr_pad_capture(pad_resources,pad_read,&f,&b,&e)==
                (fail==1?PR_PAD_BLOCKED:PR_PAD_UNSTABLE)&&e.chip==99);
        }
        for(unsigned change=2;change<=3;change++){
            f=(struct pad_fixture){.snapshot={chip,7},.mux=mux,.pll=0x8008,.change_resource=change};
            assert(pr_pad_capture(pad_resources,pad_read,&f,&b,&e)==PR_PAD_UNSTABLE&&e.chip==99);
        }
        for(unsigned change=1;change<=4;change++){
            f=(struct pad_fixture){.snapshot={chip,7},.mux=mux,.pll=0x8008,.change_read=change};
            assert(pr_pad_capture(pad_resources,pad_read,&f,&b,&e)==PR_PAD_UNSTABLE&&e.chip==99);
        }
        for(unsigned flags=0;flags<256;flags++){
            if(flags==7)continue;
            f=(struct pad_fixture){.snapshot={chip,flags}};
            assert(pr_pad_capture(pad_resources,pad_read,&f,&b,&e)==PR_PAD_BLOCKED&&
                f.read_calls==0&&e.chip==99);
        }
        assert(!pr_pad_decode(&b,UINT32_MAX,0,&e)&&e.chip==99);
        assert(!pr_pad_decode(&b,0,UINT32_MAX,&e)&&e.chip==99);
        b.usb_ss_lane=1;
        assert(!pr_pad_decode(&b,0,0,&e)&&e.chip==99);
    }
    printf("PADCTL: %u mux patterns, %u PLL patterns, capture and failure paths PASS\n",mux_cases,pll_cases);
}

int main(void)
{
    test_pad();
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
    for(unsigned l=1;l<=(chip==1?64u:32u);l<<=1){
        struct pr_snapshot s={chip,f};
        struct pr_phy_topology t={chip,l,(chip==1?PR_PHY_LANES:PR_PHY_LANES_B01)^l,proof&1,proof>>1};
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
    s=(struct pr_snapshot){2,7};
    t=(struct pr_phy_topology){2,64,32,1,1};
    assert(pr_phy_check(&s,&t,64)==PR_PHY_INVALID);
    t=(struct pr_phy_topology){2,1,64,1,1};
    assert(pr_phy_check(&s,&t,1)==PR_PHY_INVALID);
    pr_phy_release(0);
    printf("PCIe PHY reservation: %u state/proof/lane combinations, %u accepted, 16384 ownership pairs, %u revalidations PASS\n",
           combinations,accepted,accepted*256);
}
