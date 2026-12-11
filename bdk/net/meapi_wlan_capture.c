/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_wlan_capture.h"
static enum wc_result wc_import_mode(struct nw_cache *cache,const struct wc_capture *c,fb_hash_fn sha256,int d11ac)
{
    if(!cache||!c||!c->platform||!sha256||!c->epoch||!c->sequence||
        cache->epoch!=c->epoch||c->sequence<=cache->sequence||
        c->count>NW_MAX_AP||(c->count&&!c->records))return WC_INPUT;
    const struct wp_state *p=c->platform;
    if(p->epoch!=c->epoch||p->phase!=WP_READY||p->evidence!=WP_ALL||
       (uint32_t)(c->now-p->last_seen)>=WP_QUALIFY_MS)return WC_PLATFORM;
    struct fb_identity actual=c->observed;
    if(mp_inspect(c->pci.data,c->pci.size,&actual.pci)!=MP_OK)return WC_PCI;
    struct fb_manifest m;
    if(!fb_manifest_decode(c->manifest.data,c->manifest.size,c->manifest_pin,sha256,&m))
        return WC_MANIFEST;
    if(!fb_check(&m,&actual,c->blobs,sha256))return WC_BUNDLE;
    int ok=d11ac?fm_publish_d11ac(cache,c->epoch,c->sequence,c->records,c->count,c->now):
        fm_publish(cache,c->epoch,c->sequence,c->records,c->count,c->now);
    if(!ok)return WC_SCAN;
    return WC_OK;
}

enum wc_result wc_import(struct nw_cache *cache,const struct wc_capture *c,fb_hash_fn sha256)
{
    return wc_import_mode(cache,c,sha256,0);
}
enum wc_result wc_import_d11ac(struct nw_cache *cache,const struct wc_capture *c,fb_hash_fn sha256)
{
    return wc_import_mode(cache,c,sha256,1);
}
