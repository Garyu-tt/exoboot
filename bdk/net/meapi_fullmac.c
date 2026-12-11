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

/* Channel bit layout and sideband offsets adapted from Linux brcmu_d11.h
 * and brcmutil/d11.c (ISC; Copyright (c) 2010, 2013 Broadcom Corporation).
 * Conservative channel-plan subset; not a country/channel authorization. */
static int fm_in_plan(unsigned center,unsigned first,unsigned last,unsigned step)
{
    return center>=first&&center<=last&&(center-first)%step==0;
}
int fm_d11ac_frequency(uint16_t spec,uint16_t *mhz)
{
    if(!mhz)return 0;
    unsigned center=spec&255u,side=(spec>>8)&7u;
    unsigned band=spec&0xc000u,width=spec&0x3800u,n=0;
    switch(width){
    case 0x1000:n=1;break;
    case 0x1800:n=2;break;
    case 0x2000:n=4;break;
    default:return 0;
    }
    if(side>=n)return 0;
    unsigned ok=0;
    if(band==0){
        if(n==1)ok=center>=1&&center<=14;
        if(n==2)ok=center>=3&&center<=11;
    }else if(band==0xc000){
        if(n==1)ok=fm_in_plan(center,36,64,4)||fm_in_plan(center,100,144,4)||
            fm_in_plan(center,149,165,4);
        if(n==2)ok=fm_in_plan(center,38,62,8)||fm_in_plan(center,102,142,8)||
            fm_in_plan(center,151,159,8);
        if(n==4)ok=fm_in_plan(center,42,58,16)||fm_in_plan(center,106,138,16)||
            center==155;
    }
    if(!ok)return 0;
    int ctl=(int)center+4*(int)side-2*((int)n-1);
    *mhz=(uint16_t)(band?5000+5*ctl:ctl==14?2484:2407+5*ctl);
    return 1;
}
int fm_publish_d11ac(struct nw_cache *cache,uint32_t epoch,uint32_t sequence,
    const struct fm_record *records,unsigned count,uint32_t now)
{
    if(!cache||count>NW_MAX_AP||(count&&!records))return 0;
    struct fm_record qualified[NW_MAX_AP];
    for(unsigned i=0;i<count;i++){
        const struct fm_record *r=&records[i];
        uint16_t mhz;
        if(!r->data||r->size<FM_BSS_FIXED||r->size>FM_BSS_MAX||
           le32(r->data)!=FM_BSS_VERSION||le32(r->data+4)!=r->size||
           !fm_d11ac_frequency((uint16_t)le16(r->data+72),&mhz)||
           (r->mhz&&r->mhz!=mhz))return 0;
        /* ctl_ch, when provided, must agree with chanspec control channel. */
        unsigned ctl=mhz==2484?14:mhz<2500?(mhz-2407)/5:(mhz-5000)/5;
        if(r->data[88]&&r->data[88]!=ctl)return 0;
        qualified[i]=(struct fm_record){r->data,r->size,mhz};
    }
    return fm_publish(cache,epoch,sequence,qualified,count,now);
}

/* Linux brcmfmac fwil_types.h: buflen, version, count and BSS vector.
 * Linux's enclosing scan result is host-endian; this adapter explicitly
 * defines normalized LE bytes, not a claim about raw firmware framing. */
int fm_publish_scan_list(struct nw_cache *cache,uint32_t epoch,uint32_t sequence,
    const uint8_t *data,size_t size,uint32_t now)
{
    if(!cache||!data||!epoch||!sequence||size<FM_SCAN_HEADER||
       size>FM_SCAN_MAX||le32(data)!=size||le32(data+4)!=FM_BSS_VERSION)return 0;
    uint32_t count=le32(data+8);
    if(count>NW_MAX_AP)return 0;
    struct fm_record records[NW_MAX_AP];
    size_t at=FM_SCAN_HEADER;
    for(unsigned i=0;i<count;i++){
        if(size-at<FM_BSS_FIXED)return 0;
        uint32_t len=le32(data+at+4);
        if(len<FM_BSS_FIXED||len>FM_BSS_MAX||len>size-at)return 0;
        records[i]=(struct fm_record){data+at,len,0};
        at+=len;
    }
    if(at!=size)return 0;
    return fm_publish_d11ac(cache,epoch,sequence,records,count,now);
}
