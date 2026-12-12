/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_scan.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned byte=0;byte<256;byte++)
    for(unsigned len=0;len<=32;len++)
    for(unsigned sec=0;sec<=NW_UNKNOWN;sec++){
        struct nw_cache a={.epoch=1,.sequence=2,.observed_at=0xffffff00u,.count=1};
        a.ap[0]=(struct nw_ap){.bssid={2,1},.ssid_len=len,.security=sec,.mhz=2412};
        memset(a.ap[0].ssid,byte,len);
        struct nw_cache b=a;
        struct wp_list l={0};struct wd_draft d={0};assert(wd_begin(&d,&l));
        int ok=len&&sec==NW_OPEN;
        assert(ws_add(&d,&a,&b,0,0)==(ok?WS_ADDED:WS_UNSUPPORTED));
        if(ok){
            assert(d.list.count==1&&d.list.item[0].len==len&&!d.list.item[0].automatic);
            assert(!memcmp(d.list.item[0].ssid,a.ap[0].ssid,32));
            assert(ws_add(&d,&a,&b,0,0)==WS_DUPLICATE);
        }else assert(wd_state(&d)==WD_CLEAN);
        cases++;
    }
    struct nw_cache a={.epoch=1,.sequence=1,.count=1,.ap={{.bssid={2},.ssid_len=1,.ssid={'x'},.mhz=2412}}};
    struct wp_list l={0};struct wd_draft d={0};assert(wd_begin(&d,&l));
    for(unsigned mode=0;mode<8;mode++){
        struct nw_cache b=a;uint32_t now=0;unsigned i=0;
        if(mode==0)b.epoch++;
        if(mode==1)b.sequence++;
        if(mode==2)b.observed_at++;
        if(mode==3)b.ap[0].bssid[1]++;
        if(mode==4)b.ap[0].ssid[0]='y';
        if(mode==5)b.ap[0].security=NW_WPA2;
        if(mode==6)now=NW_TTL_MS;
        if(mode==7)i=1;
        assert(ws_add(&d,&a,&b,now,i)==(mode==7?WS_INVALID:WS_STALE));
        assert(wd_state(&d)==WD_CLEAN);cases++;
    }
    printf("WLAN cached selection: %u cases PASS\n",cases);
}
