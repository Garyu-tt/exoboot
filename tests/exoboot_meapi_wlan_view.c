/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_wlan.h"
int main(void)
{
    struct nw_cache c={0};
    assert(nw_view_state(nw_runtime_cache(),0)==NW_VIEW_NO_SAMPLE);
    assert(nw_runtime_cache()==nw_runtime_cache());
    assert(nw_view_state(0,0)==NW_VIEW_INVALID);
    assert(nw_view_state(&c,0)==NW_VIEW_NO_SAMPLE);
    nw_reset(&c,1);assert(nw_view_state(&c,0)==NW_VIEW_NO_SAMPLE);
    c.sequence=1;c.observed_at=0xffffff00u;
    assert(nw_view_state(&c,0)==NW_VIEW_EMPTY);
    c.count=1;
    assert(nw_view_state(&c,0)==NW_VIEW_AVAILABLE);
    assert(nw_view_state(&c,c.observed_at+NW_TTL_MS-1)==NW_VIEW_AVAILABLE);
    assert(nw_view_state(&c,c.observed_at+NW_TTL_MS)==NW_VIEW_EXPIRED);
    c.count=33;assert(nw_view_state(&c,0)==NW_VIEW_INVALID);
    struct nw_ap ap={0};char out[NW_SSID_DISPLAY_SIZE];
    assert(nw_display_ssid(&ap,out)&&!strcmp(out,"(Hidden SSID)"));
    for(unsigned byte=0;byte<256;byte++){
        ap.ssid_len=32;memset(ap.ssid,byte,32);
        assert(nw_display_ssid(&ap,out));
        unsigned plain=byte>=32&&byte<=126&&byte!=35&&byte!=92;
        assert(strlen(out)==(plain?32:128));
        for(unsigned i=0;i<strlen(out);i++)assert(out[i]>=32&&out[i]<=126&&out[i]!='#');
        if(!plain){
            char want[5];snprintf(want,sizeof want,"\\x%02X",byte);
            for(unsigned i=0;i<32;i++)assert(!memcmp(out+4*i,want,4));
        }
    }
    ap.ssid_len=33;assert(!nw_display_ssid(&ap,out));
    assert(!nw_display_ssid(NULL,out)&&!nw_display_ssid(&ap,NULL));
    for(unsigned s=0;s<256;s++)assert(nw_display_security(s));
    puts("WLAN view: 256 byte values, 256 security values, cache lifecycle PASS");
}
