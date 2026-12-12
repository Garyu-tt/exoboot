/* SPDX-License-Identifier: GPL-2.0-only */
/* In-memory upstream supplicant/authenticator integration. No NIC, daemon,
 * sockets, real credentials, captured traffic or real key installation. */
#include "utils/includes.h"
#include "utils/common.h"
#include "utils/eloop.h"
#include "utils/wpa_debug.h"
#include "crypto/random.h"
#include "crypto/sha1.h"
#include "rsn_supp/wpa.h"
#include "ap/wpa_auth.h"
#include "../exoboot/core/network_backend.h"
#include "../exoboot/core/wlan_station.h"
#include "../exoboot/core/wlan_eapol.h"
#include "../exoboot/core/wlan_rx_replay.h"
#ifdef EXO_ARM_LAB
#include "../exoboot/core/wlan_supplicant_runtime.h"
uint64_t exo_lab_ticket(void);
static int runtime_ready(void *ctx,uint64_t ticket){(void)ctx;return wsr_ready(ticket);}
#endif
#include <assert.h>
static const u8 ap[6]={2,1,2,3,4,5},sta[6]={2,1,2,3,4,6};
struct packet { unsigned to_sta;size_t len;u8 bytes[2048]; };
struct lab {
    struct wpa_sm *supp;
    struct wpa_authenticator *auth;
    struct wpa_state_machine *peer;
    enum wpa_states state;
    struct packet q[16];
    unsigned head,tail,authorized,ptk,gtk,ap_ptk,failed,protection;
    int eapol[8];
    u8 pmk[32],supp_ptk[16],auth_ptk[16];
    unsigned mode,management_frames;
    struct mr_replay replay;
    uint32_t capture_id;
};
/* Independent synthetic Ethernet server; no real network or forwarding.
 * Use the existing backend and real DHCP/ARP packet parsers. */
static int management(void *ctx,enum nt_endpoint ep,uint64_t ticket,uint32_t gen,
    const uint8_t *frame,size_t n)
{
    struct lab *l=ctx;
    assert(ep==NT_MANAGEMENT&&ticket&&!gen&&l->authorized);
    assert(de_broadcast(frame)&&!memcmp(frame+6,sta,6));
    if(n==DE_PACKET){
        assert(de_u16(frame+12)==0x0800);
        assert(!de_finish(de_sum(0,frame+14,20)));
        assert(!de_udp_sum(frame+14,frame+34,n-34));
        assert(frame[DE_HEAD+242]==(l->management_frames==0?1:3));
    }else assert(n==AP_FRAME&&de_u16(frame+12)==0x0806);
    l->management_frames++;return 1;
}
static void lab_le32(uint8_t *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=v>>(i*8);}
static void scan_record(uint8_t raw[148])
{
    static const uint8_t rsn[]={48,18,1,0,0,15,172,4,1,0,0,15,172,4,1,0,0,15,172,2};
    memset(raw,0,148);lab_le32(raw,109);lab_le32(raw+4,148);
    memcpy(raw+8,ap,6);raw[16]=16;raw[18]=4;memcpy(raw+19,"IEEE",4);
    raw[78]=196;raw[79]=255;raw[116]=128;lab_le32(raw+120,sizeof rsn);
    memcpy(raw+128,rsn,sizeof rsn);
}
static void server_reply(uint8_t out[DE_PACKET],unsigned type)
{
    uint8_t p[DC_PACKET]={0};
    p[0]=2;p[1]=1;p[2]=6;dc_put32(p+4,123);dc_put32(p+16,0xc0a80122);
    memcpy(p+28,sta,6);dc_put32(p+236,0x63825363);
    const uint8_t opts[]={53,1,0,54,4,192,168,1,1,1,4,255,255,255,0,
        3,4,192,168,1,1,51,4,0,0,0,60,255};
    memcpy(p+240,opts,sizeof opts);p[242]=type;
    de_wrap(out,ap,sta,0xc0a80101,UINT32_MAX,67,68,p);
}
static int deliver_key(void *ctx,const uint8_t *data,size_t n)
{
    struct lab *l=ctx;
    /* Upstream owns cryptographic acceptance; delivery is not auth. */
    wpa_sm_rx_eapol(l->supp,ap,data,n,FRAME_NOT_ENCRYPTED);
    return 1;
}
static int replay_frame(struct lab *l,struct nb_backend *b,uint64_t ticket,
    const uint8_t *frame,size_t n,uint32_t now)
{
    uint8_t item[32]={0},buffer[2048]={0};
    assert(n<=WE_LIMIT);
    memcpy(buffer+8,frame,n);
    item[0]=0x12;lab_le32(item+4,++l->capture_id);
    item[14]=n;item[15]=n>>8;
    struct wrx_route route={.backend=b,.epoch=7,.now=now,.ticket=ticket,
        .local={2,1,2,3,4,6},.eapol=deliver_key,.ctx=l};
    assert(mr_expect(&l->replay,l->replay.generation,MR_RECEIVED,l->capture_id,buffer,sizeof buffer));
    assert(wrx_replay(&l->replay,l->replay.generation+1,item,sizeof item,8,&route)==MR_STALE);
    assert(!route.delivered);
    assert(wrx_replay(&l->replay,l->replay.generation,item,sizeof item,8,&route)==MR_OK);
    return route.delivered;
}
static void address(struct lab *l,struct nb_backend *b,uint64_t ticket)
{
    const unsigned proof=NS_BACKEND|NS_EXCLUSIVE|NS_LINK_AUTH;
    uint8_t wire[DE_PACKET];
    assert(nb_associated(b,7,1,ticket,&b->net.fabric.uplink.target,proof,123,sta,1));
    assert(!replay_frame(l,b,ticket,l->q[0].bytes,l->q[0].len,1));
    assert(nb_poll(b,7,1));server_reply(wire,2);
    assert(!nb_ingress(b,7,ticket+1,wire,sizeof wire,2));
    assert(replay_frame(l,b,ticket,wire,sizeof wire,2)&&nb_poll(b,7,2));
    server_reply(wire,5);assert(replay_frame(l,b,ticket,wire,sizeof wire,3));
    assert(!nb_commit(b,7,ticket,proof,1,3));
    for(unsigned i=0;i<3;i++){
        uint32_t now=3+i*1000;
        assert(nb_health(b,7,2+i,1,now)&&nb_poll(b,7,now));
    }
    assert(!nb_commit(b,7,ticket,proof,0,3003));
    assert(nb_commit(b,7,ticket,proof,1,3003));
    assert(b->net.fabric.uplink.phase==NS_ONLINE&&
        b->net.fabric.uplink.lease.address==0xc0a80122&&
        b->net.fabric.uplink.mode==NS_ISOLATED&&l->management_frames==5);
    /* Authenticated management connection does not establish guest forwarding. */
    const uint8_t guest[6]={2,1,2,3,4,7};
    assert(nb_guest_prepare(b,7,NF_LINUX,guest,1,3003));
    assert(!nb_guest_bind(b,7,ticket,b->net.fabric.guest.generation,1,3003));
    assert(!b->net.fabric.guest.link);
    assert(nb_lost(b,7,5,ticket,3004)&&!b->net.fabric.uplink.lease.address);
    assert(!nb_poll(b,7,3004));
    assert(nb_retire(b,7,6,ticket,1,3005)&&nb_detach(b,7,1,3005));
}
static int enqueue(struct lab *l,unsigned to_sta,const u8 *data,size_t n)
{
    assert(l->tail<16&&n<=sizeof l->q[0].bytes&&n>=4);
    struct packet *p=&l->q[l->tail++];p->to_sta=to_sta;p->len=n;
    assert(we_encode(p->bytes,sizeof p->bytes,to_sta?sta:ap,to_sta?ap:sta,data,n,&p->len));return 0;
}
static void set_state(void *ctx,enum wpa_states state){((struct lab *)ctx)->state=state;}
static enum wpa_states get_state(void *ctx){return ((struct lab *)ctx)->state;}
static void deauth(void *ctx,u16 reason){(void)reason;((struct lab *)ctx)->failed=1;}
static int supp_key(void *ctx,int link,enum wpa_alg alg,const u8 *addr,int idx,int tx,
    const u8 *seq,size_t seq_len,const u8 *key,size_t n,enum key_flag flags)
{
    (void)link;(void)tx;(void)seq;(void)seq_len;(void)flags;
    struct lab *l=ctx;
    if(alg==WPA_ALG_NONE)return 0;
    assert(alg==WPA_ALG_CCMP&&key&&n==16);
    if(idx==0&&addr&&!memcmp(addr,ap,6)){l->ptk++;memcpy(l->supp_ptk,key,16);}
    else l->gtk++;
    return 0;
}
static void *network(void *ctx){return ctx;}
static int bssid(void *ctx,u8 *out){(void)ctx;memcpy(out,ap,6);return 0;}
static int supp_send(void *ctx,const u8 *dest,u16 proto,const u8 *data,size_t n)
{
    assert(!memcmp(dest,ap,6)&&proto==0x888e);
    return enqueue(ctx,0,data,n);
}
static int beacon(void *ctx){(void)ctx;return 0;}
static void cancel(void *ctx){(void)ctx;}
static u8 *alloc_eapol(void *ctx,u8 type,const void *data,u16 n,size_t *len,void **pos)
{
    (void)ctx;*len=(size_t)n+4;u8 *b=os_zalloc(*len);if(!b)return NULL;
    b[0]=2;b[1]=type;b[2]=n>>8;b[3]=n;
    if(data)memcpy(b+4,data,n);
    if(pos)*pos=b+4;return b;
}
static int protect(void *ctx,const u8 *addr,int p,int k)
{(void)addr;(void)p;(void)k;((struct lab *)ctx)->protection++;return 0;}
static int ap_send(void *ctx,const u8 *addr,const u8 *data,size_t n,int encrypt)
{(void)encrypt;assert(!memcmp(addr,sta,6));return enqueue(ctx,1,data,n);}
static void ap_disconnect(void *ctx,const u8 *addr,u16 reason)
{(void)addr;deauth(ctx,reason);}
static void ap_eapol(void *ctx,const u8 *addr,wpa_eapol_variable var,int value)
{
    (void)addr;struct lab *l=ctx;assert((unsigned)var<8);l->eapol[var]=value;
    if(var==WPA_EAPOL_authorized)l->authorized=!!value;
}
static int ap_get_eapol(void *ctx,const u8 *addr,wpa_eapol_variable var)
{(void)addr;return ((struct lab *)ctx)->eapol[var];}
static const u8 *psk(void *ctx,const u8 *addr,const u8 *p2p,const u8 *prev,size_t *n,int *vlan)
{
    (void)p2p;if(prev||memcmp(addr,sta,6))return NULL;
    if(n)*n=32;if(vlan)*vlan=0;return ((struct lab *)ctx)->pmk;
}
static int ap_key(void *ctx,int vlan,enum wpa_alg alg,const u8 *addr,int idx,
    u8 *key,size_t n,enum key_flag flags)
{
    (void)vlan;(void)idx;(void)flags;
    if(alg==WPA_ALG_NONE)return 0;
    assert(alg==WPA_ALG_CCMP&&key&&n==16);
    if(addr&&!memcmp(addr,sta,6)){
        struct lab *l=ctx;l->ap_ptk++;memcpy(l->auth_ptk,key,16);
    }
    return 0;
}
static int get_seq(void *ctx,const u8 *addr,int idx,u8 *seq)
{(void)ctx;(void)addr;(void)idx;memset(seq,0,8);return 0;}
#ifdef EXO_ARM_LAB
int exo_lab_next_timeout(void);
#endif
static void run(unsigned mode)
{
    struct lab l={.state=WPA_ASSOCIATED,.mode=mode};
    struct nb_backend backend={0};uint64_t ticket=0;
    assert(mr_begin(&l.replay,1));
    uint8_t raw[148];scan_record(raw);struct fm_record row={raw,sizeof raw,2412};
    struct wp_list profiles={.count=1,.item={{.id={1},.ref={2},.ssid={'I','E','E','E'},
        .len=4,.security=WP_WPA2}}};
    assert(nb_attach(&backend,7,0,management,&l));
    assert(nb_scan(&backend,7,1,&row,1,0));
    assert(nb_select(&backend,7,1,&profiles,profiles.item[0].id,0,NS_BACKEND|NS_EXCLUSIVE,0,&ticket));
#ifdef EXO_ARM_LAB
    assert(!nb_bind_scope(&backend,7,ticket,exo_lab_ticket()+1,runtime_ready,NULL,0));
    assert(nb_bind_scope(&backend,7,ticket,exo_lab_ticket(),runtime_ready,NULL,0));
#endif
    struct ns_session *session=&backend.net.fabric.uplink;
    assert(!nb_poll(&backend,7,0)&&!l.management_frames);
    assert(pbkdf2_sha1("password",(const u8 *)"IEEE",4,4096,l.pmk,32)==0);
    struct wpa_auth_config conf={.wpa=WPA_PROTO_RSN,.wpa_key_mgmt=WPA_KEY_MGMT_PSK,
        .wpa_pairwise=WPA_CIPHER_CCMP,.rsn_pairwise=WPA_CIPHER_CCMP,.wpa_group=WPA_CIPHER_CCMP,
        .wpa_pairwise_update_count=4,.wpa_group_update_count=4,.eapol_version=2,
        .disable_pmksa_caching=1,.ssid={'I','E','E','E'},.ssid_len=4};
    const struct wpa_auth_callbacks cb={.disconnect=ap_disconnect,.set_eapol=ap_eapol,
        .get_eapol=ap_get_eapol,.get_psk=psk,.set_key=ap_key,.get_seqnum=get_seq,.send_eapol=ap_send};
    l.auth=wpa_init(ap,&conf,&cb,&l);assert(l.auth);
    assert(wpa_init_keys(l.auth)==0);
    l.peer=wpa_auth_sta_init(l.auth,sta,NULL);assert(l.peer);
    const struct wpa_sm_ctx sc={.ctx=&l,.set_state=set_state,.get_state=get_state,
        .deauthenticate=deauth,.set_key=supp_key,.get_network_ctx=network,.get_bssid=bssid,
        .ether_send=supp_send,.get_beacon_ie=beacon,.cancel_auth_timeout=cancel,
        .alloc_eapol=alloc_eapol,.mlme_setprotection=protect};
    u8 ie[128],pmk[32];size_t len=sizeof ie,ap_len;
    const u8 *ap_ie=wpa_auth_get_wpa_ie(l.auth,&ap_len);
    assert(ap_ie&&ap_len&&wst_rsn_supported(ap_ie,ap_len));
    /* Failed configuration must leave caller output unchanged. */
    memset(ie,0xa5,sizeof ie);size_t short_len=1;
    assert(!wst_open(&sc,(const u8 *)"IEEE",4,sta,ap_ie,ap_len,ie,&short_len));
    assert(short_len==1&&ie[0]==0xa5);
    for(size_t cut=0;cut<ap_len;cut++)assert(!wst_rsn_supported(ap_ie,cut));
    l.supp=wst_open(&sc,(const u8 *)"IEEE",4,sta,ap_ie,ap_len,ie,&len);
    assert(l.supp);
    assert(wpa_validate_wpa_ie(l.auth,l.peer,2412,ie,len,NULL,0,NULL,0,NULL,0,NULL)==WPA_IE_OK);
    memcpy(pmk,l.pmk,32);if(mode==1)pmk[0]^=1;
    wpa_sm_set_pmk(l.supp,pmk,32,NULL,NULL);forced_memzero(pmk,sizeof pmk);
    wpa_sm_notify_assoc(l.supp,ap);
    assert(!wpa_auth_sta_associated(l.auth,l.peer));
    /* A DHCP reply cannot be delivered while association is in progress. */
    uint8_t premature[DE_PACKET];server_reply(premature,2);
    assert(!replay_frame(&l,&backend,ticket,premature,sizeof premature,0));
    assert(!l.management_frames);

#ifdef EXO_ARM_LAB
    if(mode==3){
        /* Lose M1 and execute the original authenticator retry callback. */
        assert(l.tail==1&&l.q[0].to_sta);
        l.head=1;
        assert(exo_lab_next_timeout()&&l.tail==2&&l.q[1].to_sta);
    }
#endif
    while(l.head<l.tail){
        struct packet *p=&l.q[l.head++];
        assert(session->phase==NS_ASSOCIATING);
        assert(!nb_poll(&backend,7,0)&&!l.management_frames);
        if(mode==2&&l.head==3){assert(p->to_sta);p->bytes[p->len-1]^=1;}
        struct we_view view;
        assert(!we_decode(p->bytes,p->len,p->to_sta?ap:sta,p->to_sta?sta:ap,&view));
        assert(we_decode(p->bytes,p->len,p->to_sta?sta:ap,p->to_sta?ap:sta,&view));
        if(p->to_sta){
            assert(!replay_frame(&l,&backend,ticket+1,p->bytes,p->len,0));
            p->bytes[0]^=1;
            assert(!replay_frame(&l,&backend,ticket,p->bytes,p->len,0));
            p->bytes[0]^=1;
            assert(replay_frame(&l,&backend,ticket,p->bytes,p->len,0));
        }
        else wpa_receive(l.auth,l.peer,p->bytes+WE_HEAD,view.size);
    }
    if(!mode||mode==3){
        assert(l.state==WPA_COMPLETED&&l.authorized&&l.ptk==1&&l.gtk==1&&l.ap_ptk==1);
        assert(l.head==(mode==3?5:4)&&!memcmp(l.supp_ptk,l.auth_ptk,16));
        address(&l,&backend,ticket);
    }else{
        assert(l.state!=WPA_COMPLETED&&!l.authorized&&!l.ptk&&!l.gtk&&!l.ap_ptk);
        assert(!nb_poll(&backend,7,1)&&!l.management_frames);
        assert(nb_lost(&backend,7,1,ticket,1)&&session->phase==NS_DRAINING);
        assert(nb_retire(&backend,7,2,ticket,1,2)&&nb_detach(&backend,7,1,2));
    }
#ifndef EXO_ARM_LAB
    printf("WPA2 in-memory %s: %u EAPOL messages PASS\n",mode==1?"wrong PMK":mode==2?"damaged message 3":"valid PMK",l.head);
#endif
    /* Repeat a retired completion: no callback, sticky replay fault. */
    uint8_t duplicate[32]={0};duplicate[0]=0x12;
    lab_le32(duplicate+4,l.capture_id);duplicate[14]=60;
    struct wrx_route ended={.backend=&backend,.epoch=7,.ticket=ticket,.eapol=deliver_key,.ctx=&l};
    assert(wrx_replay(&l.replay,1,duplicate,sizeof duplicate,8,&ended)==MR_BAD);
    assert(l.replay.fault&&!ended.delivered);
    assert(wrx_replay(&l.replay,1,duplicate,sizeof duplicate,8,&ended)==MR_FAULT);
    wst_close(l.supp);
    wpa_auth_sta_deinit(l.peer);wpa_deinit(l.auth);
    forced_memzero(&l,sizeof l);
}
static void station_policy(void)
{
    static const uint8_t valid[24]={48,22,1,0,0,15,172,4,1,0,0,15,172,4,1,0,0,15,172,2,0,0,0,0};
    uint8_t ie[24];
    for(size_t n=20;n<=24;n+=2){
        memcpy(ie,valid,sizeof ie);ie[1]=n-2;
        assert(wst_rsn_supported(ie,n));
        for(size_t cut=0;cut<n;cut++)assert(!wst_rsn_supported(ie,cut));
    }
    for(unsigned offset=0;offset<20;offset++)for(unsigned v=0;v<256;v++){
        memcpy(ie,valid,sizeof ie);ie[offset]=v;
        assert(wst_rsn_supported(ie,sizeof ie)==(v==valid[offset]));
    }
    for(unsigned cap=0;cap<256;cap++){
        memcpy(ie,valid,sizeof ie);ie[20]=cap;
        assert(wst_rsn_supported(ie,sizeof ie)==!(cap&64));
    }
    for(unsigned offset=22;offset<24;offset++)for(unsigned v=1;v<256;v++){
        memcpy(ie,valid,sizeof ie);ie[offset]=v;
        assert(!wst_rsn_supported(ie,sizeof ie));
    }
}
int main(void)
{
    station_policy();
#ifndef EXO_ARM_LAB
    wpa_debug_level=MSG_WARNING;wpa_debug_show_keys=0;
#endif
#ifdef EXO_ARM_LAB
    for(unsigned i=0;i<16;i++){
        assert(!eloop_init());
        run(i%4);
        eloop_destroy();
    }
#else
    assert(!eloop_init());random_init(NULL);
    run(0);run(1);run(2);
    random_deinit();eloop_destroy();
#endif
    return 0;
}
