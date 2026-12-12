#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_bdk.h"
#include "meapi_uphy_clock.h"
#include "meapi_pcie_supply.h"
#include "../bdk/usb/usb_session.h"
struct clock_sim {unsigned calls,fail,change;};
static int snap(void *p,struct pr_snapshot *s){
    struct clock_sim *c=p;if(++c->calls==c->fail)return 0;
    *s=(struct pr_snapshot){2,c->calls==c->change?63u:185u};return 1;
}
static int raw(void *p,uint32_t *v){
    struct clock_sim *c=p;if(++c->calls==c->fail)return 0;
    *v=c->calls==c->change?0x102:0x103;return 1;
}
static void test_phy_lease(void){
    struct exo_usb_session s={0};
    for(unsigned owner=0;owner<=4;owner++)
        for(unsigned phase=0;phase<=3;phase++)
            for(unsigned recovery=0;recovery<=2;recovery++){
                s=(struct exo_usb_session){.owner=owner,.phase=phase};
                uint32_t token=exo_usb_phy_reserve(&s,recovery);
                assert(!!token==(!owner&&!phase&&recovery==1));
            }
    s=(struct exo_usb_session){0};
    uint32_t token=exo_usb_phy_reserve(&s,1);assert(token==1);
    for(unsigned owner=1;owner<=4;owner++){
        assert(!exo_usb_acquire(&s,owner));
        assert(!exo_usb_request(&s,owner,0,0));
    }
    assert(!exo_usb_phy_release(&s,token+1,1));
    assert(!exo_usb_phy_release(&s,token,0));
    assert(exo_usb_phy_release(&s,token,1));
    assert(exo_usb_acquire(&s,EXO_USB_PASSIVE));
    assert(!exo_usb_phy_reserve(&s,1));
    assert(exo_usb_stopping(&s,EXO_USB_PASSIVE));
    assert(!exo_usb_phy_reserve(&s,1));
    assert(exo_usb_release(&s,EXO_USB_PASSIVE));
    uint32_t next=exo_usb_phy_reserve(&s,1);assert(next==2);
    assert(!exo_usb_phy_held(&s,token));
    assert(!exo_usb_phy_quarantine(&s,token));
    assert(exo_usb_phy_quarantine(&s,next));
    assert(!exo_usb_phy_held(&s,next)&&!exo_usb_phy_release(&s,next,1));
    assert(!exo_usb_phy_reserve(&s,1)&&!exo_usb_acquire(&s,EXO_USB_PASSIVE));
    s=(struct exo_usb_session){.phy_epoch=UINT32_MAX};
    assert(!exo_usb_phy_reserve(&s,1));
    puts("Shared PHY lease: 60 admission combinations, stale token, quarantine and USB exclusion PASS");
}
static int fps_read(void *p,enum pr_fps_reg r,uint8_t *v){
    struct clock_sim *c=p;if(++c->calls==c->fail)return 0;
    *v=(uint8_t)(r+(c->calls==c->change?1:0));return 1;
}
static void test_fps(void){
    struct clock_sim c={0};struct pr_fps_evidence e={0};
    assert(pr_fps_capture(snap,fps_read,&c,&e)&&e.flags==185&&c.calls==13);
    for(unsigned i=0;i<PR_FPS_COUNT;i++)assert(e.raw[i]==i);
    for(unsigned i=1;i<=13;i++){
        c=(struct clock_sim){.fail=i};e.flags=42;
        assert(!pr_fps_capture(snap,fps_read,&c,&e)&&e.flags==42);
        c=(struct clock_sim){.change=i};e.flags=42;
        assert(!pr_fps_capture(snap,fps_read,&c,&e)&&e.flags==42);
    }
    puts("B01 FPS capture: stable sample and 26 faults PASS");
}
int main(void){
    test_fps();
    test_phy_lease();
    struct clock_sim c={0};struct ub_clock_evidence e={0};
    assert(ub_clock_capture(snap,raw,&c,&e)&&e.raw==0x103&&e.resource.flags==185);
    for(unsigned i=1;i<=5;i++){
        c=(struct clock_sim){.fail=i};e.raw=42;
        assert(!ub_clock_capture(snap,raw,&c,&e)&&e.raw==42);
    }
    for(unsigned i=1;i<=5;i++){
        c=(struct clock_sim){.change=i};e.raw=42;
        assert(!ub_clock_capture(snap,raw,&c,&e)&&e.raw==42);
    }
    for(unsigned i=0;i<512;i++)assert(ub_clock_gate_enabled(i)==!!(i&256));
    assert(!ub_clock_gate_enabled(UINT32_MAX));
    puts("UPHY management clock: capture, 10 fault cases, 512 gate patterns PASS");
    for(unsigned chip=0;chip<4;chip++)
        for(unsigned f=0;f<256;f++)
            for(unsigned p=0;p<128;p++){
                struct pr_snapshot s={chip,f};
                assert(ub_bdk_admit(&s,p)==(chip==2&&f==63&&p==63));
            }
    assert(!ub_bdk_admit(0,63));
    puts("BDK admission: 131072 combinations PASS");
    return 0;
}
