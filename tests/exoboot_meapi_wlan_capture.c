#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_wlan_capture.h"
extern unsigned char *SHA256(const unsigned char *,size_t,unsigned char *);
static unsigned calls;
static int sha(const uint8_t *p,size_t n,uint8_t out[32])
{
    calls++;return SHA256(p,n,out)==out;
}
static void unchanged(struct nw_cache *cache,const struct nw_cache *before,
                      struct wc_capture *c,enum wc_result expected)
{
    assert(wc_import(cache,c,sha)==expected);
    assert(!memcmp(cache,before,sizeof *cache));
}
int main(void)
{
    uint8_t pci[256]={0},manifest[FB_MANIFEST_SIZE]={0},raw[FM_BSS_FIXED+5]={0};
    uint8_t fw[]={1,2,3,4},nv[]={'a','=','1',0,0,0,0,0,2,0,253,255},reg[]={5,6,7};
    pci[0]=0xe4;pci[1]=0x14;pci[2]=0x34;pci[3]=0x12;
    pci[6]=0x10;pci[11]=2;pci[52]=64;pci[64]=MP_CAP_PCIE;pci[66]=2;
    memcpy(manifest,"FWM1",4);manifest[4]=1;manifest[8]=1;manifest[24]=123;manifest[28]=2;
    manifest[30]=0xe4;manifest[31]=0x14;manifest[32]=0x34;manifest[33]=0x12;manifest[40]=64;
    raw[0]=FM_BSS_VERSION;raw[4]=sizeof raw;raw[8]=2;raw[13]=1;
    raw[18]=1;raw[19]='A';raw[52]=1;raw[78]=196;raw[79]=255;
    raw[116]=FM_BSS_FIXED;raw[120]=5;raw[128]=0;raw[129]=3;
    raw[130]='a';raw[131]='b';raw[132]='c';
    struct fm_record record={raw,sizeof raw,5180};
    struct wp_state platform;
    assert(wp_init(&platform,7)&&wp_begin(&platform,7,0xffffff00u,WP_ALL));
    struct wc_capture c={.platform=&platform,.epoch=7,.sequence=1,.now=0x100,
        .pci={pci,sizeof pci},.manifest={manifest,sizeof manifest},
        .blobs={{fw,sizeof fw},{nv,sizeof nv},{reg,sizeof reg}},
        .records=&record,.count=1};
    c.observed.board[0]=1;c.observed.chip=123;c.observed.chip_rev=2;
    /* Caller PCI fields deliberately absent; captured bytes are authoritative. */
    for(unsigned i=0;i<FB_COUNT;i++){
        uint8_t *q=manifest+44+i*36;q[0]=c.blobs[i].size;
        assert(sha(c.blobs[i].data,c.blobs[i].size,q+4));
    }
    assert(sha(manifest,sizeof manifest,c.manifest_pin));
    struct nw_cache cache,before;
    nw_reset(&cache,7);
    calls=0;assert(wc_import(&cache,&c,sha)==WC_OK&&calls==4);
    assert(cache.count==1&&cache.ap[0].ssid[0]=='A'&&cache.ap[0].mhz==5180);
    before=cache;calls=0;unchanged(&cache,&before,&c,WC_INPUT);assert(!calls);
    c.sequence=2;
    for(unsigned bit=1;bit<=WP_DMA_DISABLED;bit<<=1){
        platform.evidence=WP_ALL^bit;calls=0;
        unchanged(&cache,&before,&c,WC_PLATFORM);assert(!calls);
    }
    platform.evidence=WP_ALL;platform.phase=WP_FAULT;
    unchanged(&cache,&before,&c,WC_PLATFORM);platform.phase=WP_READY;
    c.now=platform.last_seen+WP_QUALIFY_MS;
    unchanged(&cache,&before,&c,WC_PLATFORM);c.now=0x101;
    platform.epoch=8;unchanged(&cache,&before,&c,WC_PLATFORM);platform.epoch=7;
    pci[4]=4;unchanged(&cache,&before,&c,WC_PCI);pci[4]=0;
    pci[2]^=1;unchanged(&cache,&before,&c,WC_BUNDLE);pci[2]^=1;
    manifest[8]^=1;unchanged(&cache,&before,&c,WC_MANIFEST);manifest[8]^=1;
    c.observed.board[0]=2;unchanged(&cache,&before,&c,WC_BUNDLE);c.observed.board[0]=1;
    fw[0]^=1;unchanged(&cache,&before,&c,WC_BUNDLE);fw[0]^=1;
    raw[129]=4;unchanged(&cache,&before,&c,WC_SCAN);raw[129]=3;
    assert(wc_import(&cache,&c,sha)==WC_OK&&cache.sequence==2);
    c.sequence=3;raw[72]=42;raw[73]=0xe0;raw[88]=36;record.mhz=0;
    assert(wc_import_d11ac(&cache,&c,sha)==WC_OK&&cache.ap[0].mhz==5180);
    before=cache;c.sequence=4;raw[88]=40;
    assert(wc_import_d11ac(&cache,&c,sha)==WC_SCAN);
    assert(!memcmp(&cache,&before,sizeof cache));
    raw[88]=36;
    c.sequence=4;c.records=NULL;c.count=0;
    assert(wc_import(&cache,&c,sha)==WC_OK&&cache.count==0);
    puts("WLAN capture: real SHA-256, platform/PCI/manifest/bundle/scan integrated, atomic rejection PASS");
    return 0;
}
