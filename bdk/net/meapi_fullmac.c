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
/* Conservative display-only RSN subset. Selectors from IEEE 802.11
 * as named in Linux ieee80211.h; no authentication or cipher negotiation.
 * Unsupported, mixed and incomplete profiles remain UNKNOWN. */
static unsigned rsn_suite(const uint8_t *p)
{
    return p[0]==0&&p[1]==15&&p[2]==172?p[3]:256u;
}
static enum nw_security rsn_classify(const uint8_t *p,size_t n)
{
    if(n<8||le16(p)!=1)return NW_UNKNOWN;
    unsigned group=rsn_suite(p+2),pair_count=le16(p+6);
    p+=8;n-=8;
    if(!pair_count||pair_count>n/4)return NW_UNKNOWN;
    unsigned supported=group==4&&pair_count==1&&rsn_suite(p)==4;
    p+=pair_count*4;n-=pair_count*4;
    if(n<2)return NW_UNKNOWN;
    unsigned akm_count=le16(p);
    p+=2;n-=2;
    if(!akm_count||akm_count>n/4)return NW_UNKNOWN;
    unsigned akm=rsn_suite(p);
    supported=supported&&akm_count==1;
    p+=akm_count*4;n-=akm_count*4;
    unsigned caps=0;
    if(n){
        if(n<2)return NW_UNKNOWN;
        caps=le16(p);p+=2;n-=2;
    }
    if(n){
        if(n<2)return NW_UNKNOWN;
        unsigned count=le16(p);p+=2;n-=2;
        if(count>n/16)return NW_UNKNOWN;
        p+=count*16;n-=count*16;
        if(n){
            if(n!=4||rsn_suite(p)!=6||!(caps&128u))return NW_UNKNOWN;
        }
    }
    if(!supported||((caps&64u)&&!(caps&128u)))return NW_UNKNOWN;
    if(akm==2)return NW_WPA2;
    if(akm==1)return NW_ENTERPRISE;
    if(akm==8&&(caps&192u)==192u)return NW_WPA3;
    return NW_UNKNOWN;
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
    /* Advertised security is a hint, not proof of network authenticity. */
    size_t at=off,end=off+len;
    unsigned rsn_count=0,legacy_wpa=0,vendor=0;
    enum nw_security security=NW_UNKNOWN;
    while(at<end){
        if(end-at<2||p[at+1]>end-at-2)return 0;
        unsigned ie_len=p[at+1];
        const uint8_t *body=p+at+2;
        if(p[at]==48){rsn_count++;security=rsn_classify(body,ie_len);}
        if(p[at]==221)vendor=1;
        if(p[at]==221&&ie_len>=4&&body[0]==0&&body[1]==80&&body[2]==242&&body[3]==1)
            legacy_wpa=1;
        at+=2u+ie_len;
    }
    unsigned raw=le16(p+78);
    int rssi=raw>=32768u?(int)raw-65536:(int)raw;
    if(rssi>0||rssi< -127)return 0;
    struct nw_ap a={0};
    memcpy(a.bssid,p+8,6);
    a.ssid_len=p[18];memcpy(a.ssid,p+19,a.ssid_len);
    a.mhz=record->mhz;
    a.security=(rsn_count==1&&!legacy_wpa&&(le16(p+16)&16u))?security:NW_UNKNOWN;
    /* Open ESS only, not IBSS or unknown vendor security extensions.
     * A display hint, never an authorization or association decision. */
    if((le16(p+16)&19u)==1u&&!rsn_count&&!vendor)a.security=NW_OPEN;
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

int fm_escan_begin(struct fm_escan *s,const struct nw_cache *cache,
    uint32_t epoch,uint32_t sequence,uint16_t sync_id,uint32_t version,uint32_t now)
{
    if(!s||!cache||s->active||!epoch||epoch!=cache->epoch||
       !sequence||sequence<=cache->sequence||!version)return 0;
    /* Disallow replay of an already consumed sequence in this epoch,
     * including an aborted scan. Caller must not reset a live session. */
    if(s->epoch==epoch&&sequence<=s->sequence)return 0;
    *s=(struct fm_escan){.epoch=epoch,.sequence=sequence,.started=now,
        .version=version,.sync_id=sync_id,.active=1};
    return 1;
}
static enum fm_escan_result escan_fail(struct fm_escan *s)
{
    s->active=0;s->count=0;memset(s->ap,0,sizeof s->ap);
    return FM_ESCAN_FAILED;
}
enum fm_escan_result fm_escan_accept(struct fm_escan *s,struct nw_cache *cache,
    uint32_t epoch,uint32_t sequence,uint16_t sync_id,enum fm_escan_event event,
    const uint8_t *data,size_t size,uint32_t now)
{
    if(!s||!cache||!s->active||epoch!=s->epoch||sequence!=s->sequence||
       sync_id!=s->sync_id)return FM_ESCAN_IGNORED;
    if(cache->epoch!=epoch||cache->sequence>=sequence||
       (uint32_t)(now-s->started)>=FM_ESCAN_TIMEOUT_MS||
       s->count>NW_MAX_AP)return escan_fail(s);
    if(event==FM_ESCAN_ABORT)return escan_fail(s);
    if(event==FM_ESCAN_SUCCESS){
        if(data||size)return escan_fail(s);
        uint8_t wire[NW_HEADER+NW_MAX_AP*NW_RECORD]={0};
        memcpy(wire,"WLS1",4);wire[4]=1;wire[5]=(uint8_t)s->count;
        put32(wire+8,epoch);put32(wire+12,sequence);
        for(unsigned i=0;i<s->count;i++){
            const struct nw_ap *a=&s->ap[i];
            uint8_t *p=wire+NW_HEADER+i*NW_RECORD;
            memcpy(p,a->bssid,6);p[6]=a->ssid_len;p[7]=a->security;
            p[8]=(uint8_t)a->mhz;p[9]=(uint8_t)(a->mhz>>8);p[10]=a->signal;
            memcpy(p+12,a->ssid,32);
        }
        if(!nw_publish(cache,wire,NW_HEADER+s->count*NW_RECORD,now))return escan_fail(s);
        s->active=0;s->count=0;memset(s->ap,0,sizeof s->ap);
        return FM_ESCAN_PUBLISHED;
    }
    /* Multi-BSS event layout reviewed against Windows-for-Switch-Drivers
     * a9b8428ed5c01a022bb615a3201ac99e8c9b8f42, bcm.c SwWifiEvent,
     * and Linux brcmfmac fwil_types.h. Reuse our stricter v109 decoder.
     * Every record must validate before any new result can be published. */
    if(event!=FM_ESCAN_PARTIAL||!data||size<FM_ESCAN_HEADER+FM_BSS_FIXED||
       size>FM_ESCAN_HEADER+NW_MAX_AP*FM_BSS_MAX||le32(data)!=size||
       le32(data+4)!=s->version||le16(data+8)!=sync_id)
        return escan_fail(s);
    unsigned count=le16(data+10);
    if(!count||count>NW_MAX_AP)return escan_fail(s);
    size_t at=FM_ESCAN_HEADER;
    for(unsigned k=0;k<count;k++){
        if(size-at<FM_BSS_FIXED)return escan_fail(s);
        const uint8_t *p=data+at;
        uint32_t len=le32(p+4);
        if(len<FM_BSS_FIXED||len>FM_BSS_MAX||len>size-at)return escan_fail(s);
        uint16_t mhz;
        if(!fm_d11ac_frequency((uint16_t)le16(p+72),&mhz))return escan_fail(s);
        unsigned ctl=mhz==2484?14:mhz<2500?(mhz-2407)/5:(mhz-5000)/5;
        if(p[88]&&p[88]!=ctl)return escan_fail(s);
        struct fm_record row={p,len,mhz};
        struct nw_ap a;
        if(!fm_decode(&row,&a))return escan_fail(s);
        unsigned i;
        for(i=0;i<s->count;i++){
            if(memcmp(s->ap[i].bssid,a.bssid,6))continue;
            /* Latest observation wins, preserve known name on hidden beacon. */
            if(!a.ssid_len&&s->ap[i].ssid_len){
                a.ssid_len=s->ap[i].ssid_len;
                memcpy(a.ssid,s->ap[i].ssid,32);
            }
            s->ap[i]=a;break;
        }
        if(i==s->count){
            if(s->count==NW_MAX_AP)return escan_fail(s);
            s->ap[s->count++]=a;
        }
        at+=len;
    }
    if(at!=size)return escan_fail(s);
    return FM_ESCAN_PENDING;
}
