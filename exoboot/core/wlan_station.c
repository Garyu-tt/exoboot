/* SPDX-License-Identifier: GPL-2.0-only */
#include "utils/includes.h"
#include "utils/common.h"
#include "rsn_supp/wpa.h"
#include "wlan_station.h"
/* Use the upstream parser, but admit only an explicit RSN PSK/CCMP
 * profile. No legacy cipher, SAE, PMF-required or transition mode. */
int wst_rsn_supported(const uint8_t *ie,size_t n)
{
    struct wpa_ie_data d;
    if(!ie||(n!=20&&n!=22&&n!=24)||ie[0]!=48||ie[1]!=n-2||
       ie[8]!=1||ie[9]||ie[14]!=1||ie[15]||
       (n==24&&(ie[22]||ie[23]))||wpa_parse_wpa_ie_rsn(ie,n,&d))return 0;
    return d.proto==WPA_PROTO_RSN&&d.has_group&&d.has_pairwise&&
        d.group_cipher==WPA_CIPHER_CCMP&&d.pairwise_cipher==WPA_CIPHER_CCMP&&
        d.key_mgmt==WPA_KEY_MGMT_PSK&&!(d.capabilities&WPA_CAPABILITY_MFPR)&&
        !d.num_pmkid;
}
static int own_mac(const uint8_t *m)
{
    unsigned any=0;
    if(!m||m[0]&1)return 0;
    for(unsigned i=0;i<6;i++)any|=m[i];
    return any!=0;
}
struct wpa_sm *wst_open(const struct wpa_sm_ctx *ctx,
    const uint8_t *ssid,size_t ssid_len,const uint8_t own[6],
    const uint8_t *rsn,size_t rsn_len,uint8_t *assoc,size_t *assoc_len)
{
    uint8_t ie[128];size_t len=sizeof ie;
    if(!ctx||!ctx->set_state||!ctx->get_state||!ctx->deauthenticate||
       !ctx->set_key||!ctx->get_network_ctx||!ctx->get_bssid||
       !ctx->ether_send||!ctx->get_beacon_ie||!ctx->cancel_auth_timeout||
       !ctx->alloc_eapol||!ctx->mlme_setprotection||
       !ssid||!ssid_len||ssid_len>32||!own_mac(own)||!assoc||!assoc_len||
       !wst_rsn_supported(rsn,rsn_len))return NULL;
    struct wpa_sm_ctx *copy=os_zalloc(sizeof *copy);
    if(!copy)return NULL;
    *copy=*ctx;
    struct wpa_sm *sm=wpa_sm_init(copy);
    if(!sm){os_free(copy);return NULL;}
    struct rsn_supp_config cfg={.network_ctx=ctx->ctx,.allowed_pairwise_cipher=WPA_CIPHER_CCMP,
        .ssid=ssid,.ssid_len=ssid_len};
    wpa_sm_set_config(sm,&cfg);wpa_sm_set_own_addr(sm,own);
    if(wpa_sm_set_param(sm,WPA_PARAM_PROTO,WPA_PROTO_RSN)||
       wpa_sm_set_param(sm,WPA_PARAM_PAIRWISE,WPA_CIPHER_CCMP)||
       wpa_sm_set_param(sm,WPA_PARAM_GROUP,WPA_CIPHER_CCMP)||
       wpa_sm_set_param(sm,WPA_PARAM_KEY_MGMT,WPA_KEY_MGMT_PSK)||
       wpa_sm_set_param(sm,WPA_PARAM_RSN_ENABLED,1)||
       wpa_sm_set_assoc_wpa_ie_default(sm,ie,&len)||len>*assoc_len||
       wpa_sm_set_ap_rsn_ie(sm,rsn,rsn_len)){
        wpa_sm_deinit(sm);return NULL;
    }
    memcpy(assoc,ie,len);*assoc_len=len;return sm;
}
void wst_close(struct wpa_sm *sm)
{
    if(sm){wpa_sm_notify_disassoc(sm);wpa_sm_deinit(sm);}
}
