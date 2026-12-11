/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/dhcp_ack.h"
static const uint8_t mac[6]={2,1,2,3,4,5};
static void put32(uint8_t *p,uint32_t v)
{p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static size_t ack(uint8_t *b)
{
    memset(b,0,512);b[0]=2;b[1]=1;b[2]=6;put32(b+4,123);
    put32(b+16,0xc0a80122);memcpy(b+28,mac,6);put32(b+236,0x63825363);
    const uint8_t opts[]={53,1,5,54,4,192,168,1,1,1,4,255,255,255,0,
        3,4,192,168,1,1,6,4,1,1,1,1,51,4,0,0,0,60,255};
    memcpy(b+240,opts,sizeof opts);return 240+sizeof opts;
}
int main(void)
{
    unsigned cases=0;
    uint8_t b[512];size_t n=ack(b);
    struct ns_lease l={0};
    assert(da_ack(b,n,123,mac,0xc0a80101,&l)&&l.duration==60000);
    for(size_t i=0;i<n;i++){struct ns_lease old=l;
        assert(!da_ack(b,i,123,mac,0xc0a80101,&l)&&!memcmp(&old,&l,sizeof l));cases++;}
    assert(!da_ack(b,n,124,mac,0xc0a80101,&l));cases++;
    assert(!da_ack(b,n,123,mac,0xc0a80102,&l));cases++;
    b[n-1]=53;b[n]=1;b[n+1]=5;b[n+2]=255;
    assert(!da_ack(b,n+3,123,mac,0xc0a80101,&l));cases++;
    n=ack(b);assert(da_ack(b,n,123,mac,0xc0a80101,&l));
    struct nw_cache c={.epoch=1,.sequence=1,.count=1,.ap={{.bssid={2,1},
        .ssid_len=1,.ssid={'x'},.security=NW_WPA2,.mhz=2412}}};
    for(unsigned proof=0;proof<128;proof++){
        struct ns_session s={0};uint64_t ticket=0;
        struct vnc_device v;assert(vnc_init(&v,mac,1));
        int begin=ns_begin(&s,&c,0,0,proof,&ticket);
        assert(begin==((proof&3)==3));
        if(begin){
            struct ns_target a=s.target;
            assert(!ns_associated(&s,ticket+1,&a,127,1));
            int associated=ns_associated(&s,ticket,&a,proof,1);
            assert(associated==((proof&7)==7));
            if(associated){
                int online=ns_address(&s,ticket,&l,proof,2);
                assert(online==((proof&15)==15));
                assert(ns_project(&s,&v,2)&&v.link==(online&&!!(proof&NS_FORWARDING)));
                if(online){
                    assert(ns_address(&s,ticket,&l,proof,1000));
                    assert(ns_project(&s,&v,60999)&&s.phase==NS_ONLINE);
                    assert(ns_project(&s,&v,61000)&&!v.link&&s.phase==NS_DRAINING);
                }
            }
            assert(s.phase==NS_DRAINING);
            assert(!ns_retire(&s,ticket+1,1,s.started));
            assert(ns_retire(&s,ticket,1,s.started)&&s.phase==NS_IDLE);
            assert(!ns_matches(&s,ticket+1));
        }
        cases++;
    }
    for(unsigned mode=0;mode<5;mode++){
        struct ns_session s={0};uint64_t t=0;struct vnc_device v;
        assert(vnc_init(&v,mac,1)&&ns_begin(&s,&c,0,0,127,&t));
        struct ns_target a=s.target;
        if(mode==0)a.security=NW_OPEN;
        if(mode==1)a.bssid[1]++;
        if(mode<2)assert(!ns_associated(&s,t,&a,127,1)&&s.phase==NS_DRAINING);
        else if(mode==2){ns_tick(&s,NS_ASSOC_MS);assert(s.phase==NS_DRAINING);}
        else{
            assert(ns_associated(&s,t,&a,127,1)&&ns_address(&s,t,&l,127,2));
            if(mode==3){struct ns_lease change=l;change.address++;
                assert(!ns_address(&s,t,&change,127,3));}
            else assert(ns_disconnect(&s,t,3));
        }
        assert(ns_project(&s,&v,s.started)&&!v.link);
        ns_tick(&s,s.started+NS_DRAIN_MS);assert(s.phase==NS_FAULT);
        assert(!ns_begin(&s,&c,0,0,127,&t));cases++;
    }
    printf("Network session + DHCP ACK + VirtIO link: %u cases PASS\n",cases);
}
