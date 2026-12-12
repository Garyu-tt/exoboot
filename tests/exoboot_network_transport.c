/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/network_transport.h"
#define BASE 0x1000u
#define DATA (BASE+4096)
static uint8_t ram[8192],snapshot[8192],wire[DE_PACKET],guestframe[14];
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem mem={&region,1};
static const struct vn_layout rx={8,BASE,BASE+128,BASE+160},tx={8,BASE+256,BASE+384,BASE+416};
static const uint8_t mac[6]={2,1,2,3,4,5},server[6]={2,1,2,3,4,6},guest[6]={2,1,2,3,4,7};
static unsigned calls,accept;
static uint8_t *at(uint64_t a){return ram+(size_t)(a-BASE);}
static int send(void *ctx,enum nt_endpoint ep,uint64_t ticket,uint32_t gen,const uint8_t *b,size_t n)
{
    struct nt_transport *t=ctx;
    assert(t->busy&&ticket==t->fabric.uplink.generation);
    assert(!nt_poll(t,0));calls++;
    if(ep==NT_MANAGEMENT){
        assert(!gen&&de_broadcast(b)&&!memcmp(b+6,mac,6));
        if(n==AP_FRAME){assert(de_u16(b+12)==0x0806&&!da_be32(b+28));return accept;}
        assert(n==DE_PACKET);
        assert(!de_finish(de_sum(0,b+14,20))&&!de_udp_sum(b+14,b+34,n-34));
        memcpy(wire,b,n);
    }else{
        assert(ep==NT_GUEST&&gen==t->fabric.guest.generation&&n==14);
        assert(!memcmp(b,guestframe,n));
    }
    return accept;
}
static void response(uint8_t *out,unsigned type,uint32_t xid)
{
    uint8_t p[DC_PACKET]={0};
    p[0]=2;p[1]=1;p[2]=6;dc_put32(p+4,xid);dc_put32(p+16,0xc0a80122);
    memcpy(p+28,mac,6);dc_put32(p+236,0x63825363);
    const uint8_t opts[]={53,1,0,54,4,192,168,1,1,1,4,255,255,255,0,
        3,4,192,168,1,1,51,4,0,0,0,60,255};
    memcpy(p+240,opts,sizeof opts);p[242]=type;
    de_wrap(out,server,mac,0xc0a80101,UINT32_MAX,67,68,p);
}
static void ready(struct nt_transport *t,uint64_t *ticket)
{
    struct wp_list p={.count=1,.item={{.id={1},.ssid={'x'},.len=1,.security=WP_OPEN}}};
    struct nw_cache c={.epoch=1,.sequence=1,.count=1,.ap={{.bssid={2,1},.ssid_len=1,.ssid={'x'},.mhz=2412}}};
    assert(nt_init(t,send,t));
    assert(nf_begin(&t->fabric,&p,p.item[0].id,&c,0,127,0,ticket));
    assert(ns_associated(&t->fabric.uplink,*ticket,&t->fabric.uplink.target,127,1));
    assert(nf_dhcp_begin(&t->fabric,*ticket,123,mac,1));
}
int main(void)
{
    unsigned cases=0;
    struct nt_transport t={0};uint64_t ticket;
    ready(&t,&ticket);
    accept=0;assert(!nt_poll(&t,1)&&!t.fabric.dhcp.sent);
    accept=1;assert(nt_poll(&t,1)&&t.fabric.dhcp.sent==1&&wire[DE_HEAD+242]==1);
    assert(!nt_poll(&t,1));cases++;
    uint8_t b[DE_PACKET];response(b,2,123);
    for(size_t n=0;n<DE_PACKET;n++){
        assert(!nt_dhcp_rx(&t,ticket,2,b,n)&&t.fabric.dhcp.phase==DC_DISCOVER);cases++;
    }
    for(unsigned mode=0;mode<8;mode++){
        response(b,2,123);
        switch(mode){
        case 0:b[0]^=2;break;
        case 1:b[14+10]^=1;break;
        case 2:b[34+6]^=1;break;
        case 3:b[34+3]^=1;break;
        case 4:b[DE_HEAD+28]^=1;break;
        case 5:b[14+6]|=32;break;
        case 6:response(b,2,124);break;
        case 7:b[12]=0x86;break;
        }
        assert(!nt_dhcp_rx(&t,ticket,2,b,sizeof b)&&t.fabric.dhcp.phase==DC_DISCOVER);cases++;
    }
    response(b,2,123);
    assert(!nt_dhcp_rx(&t,ticket+1,2,b,sizeof b));
    assert(nt_dhcp_rx(&t,ticket,2,b,sizeof b)&&nt_poll(&t,2)&&wire[DE_HEAD+242]==3);
    response(b,5,123);
    assert(nt_dhcp_rx(&t,ticket,3,b,sizeof b));
    assert(!nt_commit(&t,ticket,119,1,3));
    for(unsigned i=0;i<AP_COUNT;i++){
        accept=0;assert(!nt_probe_poll(&t,ticket,3+i*AP_INTERVAL));
        accept=1;assert(nt_probe_poll(&t,ticket,3+i*AP_INTERVAL));
        assert(!nt_probe_poll(&t,ticket,3+i*AP_INTERVAL));
    }
    assert(!nt_commit(&t,ticket,119,0,3003));
    assert(nt_commit(&t,ticket,119,1,3003));cases++;
    assert(nf_guest(&t.fabric,NF_LINUX,guest,1));
    struct vnc_device *v=&t.fabric.guest;uint32_t gen=v->generation;
    assert(vnc_status(v,1)&&vnc_status(v,3)&&vnc_features(v,VNC_FEATURES)&&
        vnc_status(v,11)&&vnc_configure(v,&mem,rx,tx)&&vnc_status(v,15));
    assert(nf_bind_guest(&t.fabric,ticket,gen,1,3004));
    memset(guestframe,255,6);memcpy(guestframe+6,guest,6);guestframe[12]=8;
    uint8_t *p=at(tx.desc);vq_put32(p,DATA);vq_put32(p+8,26);
    memcpy(at(DATA)+12,guestframe,14);vq_put16(at(tx.avail)+2,1);
    memcpy(snapshot,ram,sizeof ram);accept=0;
    assert(nt_tx(&t,gen,3004)==VN_BUSY&&!memcmp(snapshot,ram,sizeof ram));
    accept=1;assert(nt_tx(&t,gen,3004)==VN_OK);cases++;
    p=at(rx.desc);vq_put32(p,DATA);vq_put32(p+8,26);vq_put16(p+12,VQ_WRITE);
    vq_put16(at(rx.avail)+2,1);
    assert(nt_rx(&t,ticket+1,gen,guestframe,14,3004)==VN_INVALID);
    assert(nt_rx(&t,ticket,gen,guestframe,14,3004)==VN_OK);cases++;
    assert(nt_link_lost(&t,ticket,3005)&&!v->link);
    memcpy(snapshot,ram,sizeof ram);
    assert(nt_tx(&t,gen,3005)==VN_BUSY&&!memcmp(snapshot,ram,sizeof ram));
    assert(!nt_dhcp_rx(&t,ticket,3005,b,sizeof b));cases++;
    struct ap_probe probe={0};uint8_t arp[AP_FRAME];
    assert(ap_begin(&probe,7,0xc0a80122,mac)&&ap_packet(&probe,0,arp));
    for(unsigned mode=0;mode<4;mode++){
        struct ap_probe next=probe;
        uint8_t f[AP_FRAME];memcpy(f,arp,sizeof f);
        memcpy(f+6,server,6);memcpy(f+22,server,6);
        if(mode==0)dc_put32(f+28,probe.address);
        if(mode==2)dc_put32(f+38,probe.address+1);
        if(mode==3)f[22]^=1;
        assert(ap_receive(&next,7,f,sizeof f)==(mode<2));
        assert(next.phase==(mode<2?AP_CONFLICT:AP_PROBING));cases++;
    }
    /* End-to-end conflict: no address commit, guest stays down. */
    struct nt_transport conflict={0};uint64_t ct;
    ready(&conflict,&ct);
    assert(nt_poll(&conflict,1));response(b,2,123);
    assert(nt_dhcp_rx(&conflict,ct,2,b,sizeof b)&&nt_poll(&conflict,2));
    response(b,5,123);assert(nt_dhcp_rx(&conflict,ct,3,b,sizeof b));
    assert(nt_probe_poll(&conflict,ct,3));
    memcpy(arp+6,server,6);memcpy(arp+22,server,6);
    dc_put32(arp+28,conflict.fabric.dhcp.lease.address);
    assert(nt_probe_rx(&conflict,ct,4,arp,sizeof arp));
    assert(conflict.fabric.uplink.phase==NS_DRAINING&&
        !nt_commit(&conflict,ct,127,1,3003)&&!conflict.fabric.uplink.lease.address);cases++;
    /* Reject a reply with valid checksums but mismatching server identity. */
    struct nt_transport wrong={0};ready(&wrong,&ct);assert(nt_poll(&wrong,1));
    response(b,2,123);
    uint8_t payload[DC_PACKET];memcpy(payload,b+DE_HEAD,sizeof payload);
    de_wrap(b,server,mac,0xc0a80102,UINT32_MAX,67,68,payload);
    assert(!nt_dhcp_rx(&wrong,ct,2,b,sizeof b));cases++;
    de_wrap(b,server,mac,0xc0a80101,0xc0a80123,67,68,payload);
    assert(!nt_dhcp_rx(&wrong,ct,2,b,sizeof b));cases++;
    payload[DC_PACKET-1]=1;
    de_wrap(b,server,mac,0xc0a80101,UINT32_MAX,67,68,payload);
    assert(!nt_dhcp_rx(&wrong,ct,2,b,sizeof b));cases++;
    assert(wrong.fabric.dhcp.phase==DC_DISCOVER);
    printf("Ethernet transport: %u cases PASS\n",cases);
}
