/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_fullmac.h"
#include <string.h>

/* Field layout from Linux brcmfmac fwil_types.h, brcmf_bss_info_le.
 * Explicit offsets avoid host packing and alignment dependencies.
 * Restrict the adapter to v109; other firmware layouts need qualification. */
static unsigned le16(const uint8_t *p)
{
    return p[0]|((unsigned)p[1]<<8);
}
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void put32(uint8_t *p,uint32_t v)
{
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));
}
int fm_decode(const struct fm_record *record,struct nw_ap *out)
{
    if(!record||!out||!record->data||record->size<FM_BSS_FIXED||
       record->size>FM_BSS_MAX||record->mhz<2300||record->mhz>7125)return 0;
    const uint8_t *p=record->data;
    if(le32(p)!=FM_BSS_VERSION||le32(p+4)!=record->size||p[18]>32||le32(p+52)>16)return 0;
    unsigned any=0;
    for(unsigned i=0;i<6;i++)any|=p[8+i];
    if(!any||(p[8]&1))return 0;
    unsigned off=le16(p+116);
    uint32_t len=le32(p+120);
    if(off<FM_BSS_FIXED||off>record->size||len>record->size-off)return 0;
    /* Validate IE framing only. Do not infer authentication or security. */
    size_t at=off,end=off+len;
    while(at<end){
        if(end-at<2||p[at+1]>end-at-2)return 0;
        at+=2u+p[at+1];
    }
    unsigned raw=le16(p+78);
    int rssi=raw>=32768u?(int)raw-65536:(int)raw;
    if(rssi>0||rssi< -127)return 0;
    struct nw_ap a={0};
    memcpy(a.bssid,p+8,6);
    a.ssid_len=p[18];memcpy(a.ssid,p+19,a.ssid_len);
    a.mhz=record->mhz;a.security=NW_UNKNOWN;
    /* Display-only linear mapping, not calibrated radio measurement. */
    a.signal=rssi<=-100?0:rssi>=-50?100:(uint8_t)((rssi+100)*2);
    *out=a;
    return 1;
}
int fm_publish(struct nw_cache *cache,uint32_t epoch,uint32_t sequence,
    const struct fm_record *records,unsigned count,uint32_t now)
{
    if(!cache||count>NW_MAX_AP||(count&&!records)||!epoch||!sequence)return 0;
    uint8_t wire[NW_HEADER+NW_MAX_AP*NW_RECORD]={0};
    memcpy(wire,"WLS1",4);wire[4]=1;wire[5]=(uint8_t)count;
    put32(wire+8,epoch);put32(wire+12,sequence);
    for(unsigned i=0;i<count;i++){
        struct nw_ap a;
        if(!fm_decode(&records[i],&a))return 0;
        uint8_t *p=wire+NW_HEADER+i*NW_RECORD;
        memcpy(p,a.bssid,6);p[6]=a.ssid_len;p[7]=a.security;
        p[8]=(uint8_t)a.mhz;p[9]=(uint8_t)(a.mhz>>8);p[10]=a.signal;
        memcpy(p+12,a.ssid,a.ssid_len);
    }
    return nw_publish(cache,wire,NW_HEADER+count*NW_RECORD,now);
}
