/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/network_fabric.h"
#define BASE 0x1000u
#define DATA (BASE+4096)
static uint8_t ram[8192],copy[8192],frame[14];
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem mem={&region,1};
static const struct vn_layout rx={8,BASE,BASE+128,BASE+160};
static const struct vn_layout tx={8,BASE+256,BASE+384,BASE+416};
static const uint8_t mac[6]={2,1,2,3,4,5},mac2[6]={2,1,2,3,4,6};
static uint8_t *at(uint64_t a){return ram+(size_t)(a-BASE);}
static size_t reply(uint8_t *b,unsigned type,uint32_t xid,uint32_t address)
{
    memset(b,0,DC_PACKET);b[0]=2;b[1]=1;b[2]=6;dc_put32(b+4,xid);
    dc_put32(b+16,address);memcpy(b+28,mac,6);dc_put32(b+236,0x63825363);
    const uint8_t opts[]={53,1,0,54,4,192,168,1,1,1,4,255,255,255,0,
        3,4,192,168,1,1,51,4,0,0,0,60,255};
    memcpy(b+240,opts,sizeof opts);b[242]=type;return DC_PACKET;
}
static unsigned sends;
static int sink(void *ctx,const uint8_t *b,size_t n)
{(void)ctx;assert(n==14&&!memcmp(b,frame,n));sends++;return 1;}
static void configure(struct vnc_device *v)
{
    memset(ram,0,sizeof ram);
    assert(vnc_status(v,1)&&vnc_status(v,3)&&vnc_features(v,VNC_FEATURES)&&
        vnc_status(v,11)&&vnc_configure(v,&mem,rx,tx)&&vnc_status(v,15));
    uint8_t *p=at(tx.desc);vq_put32(p,DATA);vq_put32(p+8,26);
    memcpy(at(DATA)+12,frame,14);vq_put16(at(tx.avail)+2,1);
}
int main(void)
{
    unsigned cases=0;
    struct wp_list p={.count=1,.item={{.id={1},.ssid={'x'},.len=1,.security=WP_WPA2,.ref={2}}}};
    struct nw_cache scan={.epoch=1,.sequence=1,.count=1,.ap={{.bssid={2,1},
        .ssid_len=1,.ssid={'x'},.security=NW_WPA2,.mhz=2412}}};
    struct ns_lease l={0xc0a80122,0xffffff00,0xc0a80101,0,0xc0a80101,60000};
    for(unsigned mode=0;mode<4;mode++)
    for(unsigned role=NF_HORIZON;role<=NF_WINDOWS;role++){
        struct nf_fabric f={0};uint64_t t=0;
        unsigned proof=15|(mode?NS_FORWARDING:0)|(mode==2?NS_PROXY_OK:0)|(mode==3?NS_FOUR_ADDR:0);
        assert(nf_begin(&f,&p,p.item[0].id,&scan,0,proof,0,&t));
        assert(ns_associated(&f.uplink,t,&f.uplink.target,proof,1));
        uint8_t packet[DC_PACKET],response[DC_PACKET];
        assert(nf_dhcp_begin(&f,t,123,mac,1));
        assert(!nf_dhcp_commit(&f,t,proof,1));
        assert(dc_packet(&f.dhcp,t,1,packet)&&packet[242]==1);
        size_t size=reply(response,2,123,l.address);
        assert(dc_receive(&f.dhcp,t,1,response,size));
        assert(dc_packet(&f.dhcp,t,1,packet)&&packet[242]==3);
        size=reply(response,5,123,l.address+1);
        assert(!dc_receive(&f.dhcp,t,2,response,size));
        size=reply(response,5,123,l.address);
        assert(dc_receive(&f.dhcp,t,2,response,size));
        assert(nf_dhcp_commit(&f,t,proof,2)&&f.uplink.mode==(enum ns_mode)mode);
        assert(nf_guest(&f,(enum nf_role)role,mac,1));configure(&f.guest);
        uint32_t gen=f.guest.generation;
        memcpy(copy,ram,sizeof ram);
        assert(nf_tx(&f,gen,sink,NULL,3)==VN_BUSY&&!memcmp(copy,ram,sizeof ram));
        assert(!nf_bind_guest(&f,t,gen,0,3));
        assert(nf_bind_guest(&f,t,gen,1,3)==!!mode);
        unsigned prior=sends;
        assert(nf_tx(&f,gen,sink,NULL,4)==(mode?VN_OK:VN_BUSY));
        assert(sends==prior+!!mode);
        uint8_t *rp=at(rx.desc);vq_put32(rp,DATA);vq_put32(rp+8,26);
        vq_put16(rp+12,VQ_WRITE);vq_put16(at(rx.avail)+2,1);
        assert(nf_rx(&f,gen,frame,sizeof frame,4)==(mode?VN_OK:VN_BUSY));
        if(mode)assert(vq_le32(at(rx.used)+8)==26);

        assert(!nf_guest(&f,NF_LINUX,mac2,0)&&f.guest.generation==gen);
        assert(nf_guest(&f,NF_LINUX,mac2,1)&&f.guest.generation==gen+1);
        assert(f.uplink.phase==NS_ONLINE&&f.uplink.lease.address==l.address);
        configure(&f.guest);
        assert(nf_tx(&f,gen,sink,NULL,5)==VN_INVALID);
        assert(nf_bind_guest(&f,t,gen+1,1,5)==!!mode);
        memcpy(copy,ram,sizeof ram);nf_tick(&f,60002);
        assert(!f.guest.link&&f.uplink.phase==NS_DRAINING);
        assert(nf_tx(&f,gen+1,sink,NULL,60002)==VN_BUSY&&!memcmp(copy,ram,sizeof ram));
        assert(ns_retire(&f.uplink,t,1,60003));
        scan.observed_at=60003;scan.sequence++;
        uint64_t t2;assert(nf_begin(&f,&p,p.item[0].id,&scan,0,proof,60003,&t2)&&t2>t);
        assert(ns_associated(&f.uplink,t2,&f.uplink.target,proof,60004));
        assert(ns_address(&f.uplink,t2,&l,proof,60005));
        assert(!nf_bind_guest(&f,t,gen+1,1,60005));
        if(mode)assert(!nf_bind_guest(&f,t2,gen+1,1,60005));
        assert(nf_guest(&f,NF_LINUX,mac2,1));
        assert(nf_bind_guest(&f,t2,f.guest.generation,1,60005)==!!mode);
        scan.observed_at=0;cases++;
    }
    struct nf_fabric f={0};uint64_t t=9;
    scan.ap[0].security=NW_OPEN;
    assert(!nf_begin(&f,&p,p.item[0].id,&scan,0,127,0,&t)&&t==9);
    scan.ap[0].security=NW_WPA2;scan.ap[0].ssid[0]='y';
    assert(!nf_begin(&f,&p,p.item[0].id,&scan,0,127,0,&t));cases++;
    struct dc_client dc={0};uint8_t packet[DC_PACKET];
    assert(dc_begin(&dc,1,123,mac,0));
    for(unsigned i=0;i<DC_MAX_SEND;i++){
        assert(dc_packet(&dc,1,i*DC_RETRY_MS,packet));
        assert(!dc_packet(&dc,1,i*DC_RETRY_MS,packet));
    }
    dc_tick(&dc,DC_MAX_SEND*DC_RETRY_MS);
    assert(dc.phase==DC_FAILED&&!dc_packet(&dc,1,5000,packet));cases++;
    printf("Network fabric guest handoff: %u cases PASS\n",cases);
}
