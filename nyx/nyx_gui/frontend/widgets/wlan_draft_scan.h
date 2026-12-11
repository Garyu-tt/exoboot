/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_DRAFT_SCAN_H
#define EXO_WLAN_DRAFT_SCAN_H
#include "wlan_draft_add.h"
#include "../../../../bdk/net/meapi_wlan.h"
enum ws_result { WS_ADDED,WS_STALE,WS_UNSUPPORTED,WS_DUPLICATE,WS_FULL,WS_INVALID };
static inline int ws_open_ap(const struct nw_ap *a)
{
    if(!a||!a->ssid_len||a->ssid_len>32||a->security!=NW_OPEN||
       !wp_nonzero(a->bssid,6)||(a->bssid[0]&1)||
       a->mhz<2300||a->mhz>7125||a->signal>100||a->active>1)return 0;
    for(unsigned i=a->ssid_len;i<32;i++)if(a->ssid[i])return 0;
    return 1;
}
/* Both snapshots are serialized, immutable for this call. A row from a
 * prior publication never selects a replacement row. Advertised Open
 * does not authenticate an AP; this only creates inactive metadata. */
static inline enum ws_result ws_add(struct wd_draft *draft,const struct nw_cache *shown,
    const struct nw_cache *current,uint32_t now,unsigned index)
{
    if(nw_view_state(shown,now)!=NW_VIEW_AVAILABLE||
       nw_view_state(current,now)!=NW_VIEW_AVAILABLE||
       shown->epoch!=current->epoch||shown->sequence!=current->sequence||
       shown->observed_at!=current->observed_at||shown->count!=current->count)
        return WS_STALE;
    if(index>=shown->count)return WS_INVALID;
    const struct nw_ap *a=&shown->ap[index],*b=&current->ap[index];
    if(memcmp(a->bssid,b->bssid,6)||a->ssid_len!=b->ssid_len||
       a->security!=b->security||a->mhz!=b->mhz||memcmp(a->ssid,b->ssid,32))
        return WS_STALE;
    if(!ws_open_ap(a)||!ws_open_ap(b))return WS_UNSUPPORTED;
    enum wd_add_result r=wd_add_open_bytes(draft,a->ssid,a->ssid_len);
    return r==WDA_OK?WS_ADDED:r==WDA_DUPLICATE?WS_DUPLICATE:r==WDA_FULL?WS_FULL:WS_INVALID;
}
#endif
