/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_wlan.h"
#include <string.h>

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static int valid(const uint8_t *p)
{
    unsigned any=0;
    for(unsigned i=0;i<6;i++)any|=p[i];
    if(!any||(p[0]&1)||p[6]>32||p[7]>NW_UNKNOWN||p[10]>100||p[11]>1)return 0;
    unsigned mhz=p[8]|((unsigned)p[9]<<8);
    if(mhz<2300||mhz>7125)return 0;
    for(unsigned i=p[6];i<32;i++)if(p[12+i])return 0;
    return 1;
}
void nw_reset(struct nw_cache *c,uint32_t epoch)
{
    memset(c,0,sizeof *c);
    c->epoch=epoch;
}
int nw_publish(struct nw_cache *c,const uint8_t *data,size_t size,uint32_t now)
{
    if(!c||!data||!c->epoch||size<NW_HEADER||memcmp(data,"WLS1",4))return 0;
    if(data[4]!=1||data[6]||data[7]||le32(data+8)!=c->epoch)return 0;
    unsigned count=data[5];
    uint32_t seq=le32(data+12);
    if(count>NW_MAX_AP||size!=NW_HEADER+count*NW_RECORD||!seq||seq<=c->sequence)return 0;
    /* Validate the entire immutable snapshot before changing the cache. */
    unsigned active=0;
    for(unsigned i=0;i<count;i++){
        const uint8_t *p=data+NW_HEADER+i*NW_RECORD;
        if(!valid(p))return 0;
        active+=p[11];
        if(active>1)return 0;
        for(unsigned j=0;j<i;j++)
            if(!memcmp(p,data+NW_HEADER+j*NW_RECORD,6))return 0;
    }
    memset(c->ap,0,sizeof c->ap);
    for(unsigned i=0;i<count;i++){
        const uint8_t *p=data+NW_HEADER+i*NW_RECORD;
        struct nw_ap *a=&c->ap[i];
        memcpy(a->bssid,p,6);a->ssid_len=p[6];a->security=p[7];
        a->mhz=p[8]|((unsigned)p[9]<<8);a->signal=p[10];a->active=p[11];
        memcpy(a->ssid,p+12,32);
    }
    c->count=count;c->sequence=seq;c->observed_at=now;
    return 1;
}
unsigned nw_count(const struct nw_cache *c,uint32_t now)
{
    return c&&c->epoch&&c->sequence&&(uint32_t)(now-c->observed_at)<NW_TTL_MS?c->count:0;
}
struct nw_cache *nw_runtime_cache(void)
{
    static struct nw_cache cache;
    return &cache;
}
enum nw_view_state nw_view_state(const struct nw_cache *c,uint32_t now)
{
    if(!c||c->count>NW_MAX_AP)return NW_VIEW_INVALID;
    if(!c->epoch||!c->sequence)return NW_VIEW_NO_SAMPLE;
    if((uint32_t)(now-c->observed_at)>=NW_TTL_MS)return NW_VIEW_EXPIRED;
    return c->count?NW_VIEW_AVAILABLE:NW_VIEW_EMPTY;
}
int nw_display_ssid(const struct nw_ap *ap,char out[NW_SSID_DISPLAY_SIZE])
{
    if(!ap||!out||ap->ssid_len>32)return 0;
    if(!ap->ssid_len){memcpy(out,"(Hidden SSID)",14);return 1;}
    static const char hex[]="0123456789ABCDEF";
    unsigned pos=0;
    for(unsigned i=0;i<ap->ssid_len;i++){
        unsigned v=ap->ssid[i];
        if(v>=32&&v<=126&&v!=35&&v!=92)out[pos++]=(char)v;
        else {out[pos++]=92;out[pos++]='x';out[pos++]=hex[v>>4];out[pos++]=hex[v&15];}
    }
    out[pos]=0;return 1;
}
const char *nw_display_security(unsigned security)
{
    switch(security){
    case NW_OPEN:return "Open (advertised)";
    case NW_WPA2:return "WPA2-Personal";
    case NW_WPA3:return "SAE / WPA3";
    case NW_ENTERPRISE:return "Enterprise";
    default:return "Unknown";
    }
}
const char *nw_platform_status(void)
{
    return "WLAN: physical driver not available.";
}
