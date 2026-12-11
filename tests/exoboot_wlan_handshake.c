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
#include "../exoboot/core/network_session.h"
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
    unsigned mode;
};
static int enqueue(struct lab *l,unsigned to_sta,const u8 *data,size_t n)
{
    assert(l->tail<16&&n<=sizeof l->q[0].bytes&&n>=4);
    struct packet *p=&l->q[l->tail++];p->to_sta=to_sta;p->len=n;
    memcpy(p->bytes,data,n);return 0;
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
    struct ns_session session={0};uint64_t ticket=0;
    struct nw_cache cache={.epoch=1,.sequence=1,.count=1,
        .ap={{.bssid={2,1,2,3,4,5},.ssid={'I','E','E','E'},.ssid_len=4,.security=NW_WPA2,.mhz=2412}}};
    assert(ns_begin(&session,&cache,0,0,NS_BACKEND|NS_EXCLUSIVE,&ticket));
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
    struct wpa_sm_ctx *sc=os_zalloc(sizeof *sc);assert(sc);
    *sc=(struct wpa_sm_ctx){.ctx=&l,.set_state=set_state,.get_state=get_state,
        .deauthenticate=deauth,.set_key=supp_key,.get_network_ctx=network,.get_bssid=bssid,
        .ether_send=supp_send,.get_beacon_ie=beacon,.cancel_auth_timeout=cancel,
        .alloc_eapol=alloc_eapol,.mlme_setprotection=protect};
    l.supp=wpa_sm_init(sc);assert(l.supp);
    struct rsn_supp_config cfg={.network_ctx=&l,.allowed_pairwise_cipher=WPA_CIPHER_CCMP,
        .ssid=(const u8 *)"IEEE",.ssid_len=4};
    wpa_sm_set_config(l.supp,&cfg);wpa_sm_set_own_addr(l.supp,sta);
    assert(!wpa_sm_set_param(l.supp,WPA_PARAM_PROTO,WPA_PROTO_RSN));
    assert(!wpa_sm_set_param(l.supp,WPA_PARAM_PAIRWISE,WPA_CIPHER_CCMP));
    assert(!wpa_sm_set_param(l.supp,WPA_PARAM_GROUP,WPA_CIPHER_CCMP));
    assert(!wpa_sm_set_param(l.supp,WPA_PARAM_KEY_MGMT,WPA_KEY_MGMT_PSK));
    assert(!wpa_sm_set_param(l.supp,WPA_PARAM_RSN_ENABLED,1));
    u8 ie[128],pmk[32];size_t len=sizeof ie,ap_len;
    assert(!wpa_sm_set_assoc_wpa_ie_default(l.supp,ie,&len));
    const u8 *ap_ie=wpa_auth_get_wpa_ie(l.auth,&ap_len);
    assert(ap_ie&&ap_len&&!wpa_sm_set_ap_rsn_ie(l.supp,ap_ie,ap_len));
    assert(wpa_validate_wpa_ie(l.auth,l.peer,2412,ie,len,NULL,0,NULL,0,NULL,0,NULL)==WPA_IE_OK);
    memcpy(pmk,l.pmk,32);if(mode==1)pmk[0]^=1;
    wpa_sm_set_pmk(l.supp,pmk,32,NULL,NULL);forced_memzero(pmk,sizeof pmk);
    wpa_sm_notify_assoc(l.supp,ap);
    assert(!wpa_auth_sta_associated(l.auth,l.peer));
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
        assert(session.phase==NS_ASSOCIATING);
        if(mode==2&&l.head==3){assert(p->to_sta);p->bytes[p->len-1]^=1;}
        if(p->to_sta)wpa_sm_rx_eapol(l.supp,ap,p->bytes,p->len,FRAME_NOT_ENCRYPTED);
        else wpa_receive(l.auth,l.peer,p->bytes,p->len);
    }
    if(!mode||mode==3){
        assert(l.state==WPA_COMPLETED&&l.authorized&&l.ptk==1&&l.gtk==1&&l.ap_ptk==1);
        assert(l.head==(mode==3?5:4)&&!memcmp(l.supp_ptk,l.auth_ptk,16));
        assert(ns_associated(&session,ticket,&session.target,NS_BACKEND|NS_EXCLUSIVE|NS_LINK_AUTH,1));
        assert(session.phase==NS_ADDRESSING);
    }else{
        assert(l.state!=WPA_COMPLETED&&!l.authorized&&!l.ptk&&!l.gtk&&!l.ap_ptk);
        assert(ns_disconnect(&session,ticket,1)&&session.phase==NS_DRAINING);
    }
#ifndef EXO_ARM_LAB
    printf("WPA2 in-memory %s: %u EAPOL messages PASS\n",mode==1?"wrong PMK":mode==2?"damaged message 3":"valid PMK",l.head);
#endif
    wpa_sm_notify_disassoc(l.supp);wpa_sm_deinit(l.supp);
    wpa_auth_sta_deinit(l.peer);wpa_deinit(l.auth);
    forced_memzero(&l,sizeof l);
}
int main(void)
{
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
