/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_ADMIN_H
#define MEAPI_ADMIN_H
#include "meapi_mux.h"
#include "../core/profile_paths.h"
enum { MA_CHALLENGE=0x200, MA_POWER=0x201, MA_BEGIN=0x202, MA_DATA=0x203,
       MA_FINISH=0x204, MA_ACTIVATE=0x205, MA_POINTER=0x206, MA_ABORT=0x207, MA_INFO=0x208, MA_GAMEPAD=0x209, MA_PCIE_EVIDENCE=0x20a, MA_UPDATE_PREFLIGHT=0x20b, MA_PCIE_SUPPLIES=0x20c, MA_UPHY_CLOCK=0x20d, MA_PCIE_FPS=0x20e, MA_AB_STATUS=0x20f, MA_WATCHDOG_STATUS=0x210,
       MA_R228_START=0x211, MA_R228_STATUS=0x212, MA_R228_READ=0x213,
       MA_LD14_ASSET_STATUS=0x214, MA_LD14_ASSET_BEGIN=0x215,
       MA_LD14_ASSET_DATA=0x216, MA_LD14_ASSET_FINISH=0x217,
       MA_LD14_ASSET_ABORT=0x218,
       MA_LINUX_DIRECT14_START=0x219, MA_LINUX_DIRECT14_STATUS=0x21a,
       MA_LINUX_DIRECT14_READ=0x21b,
       MA_TELEMETRY_SNAPSHOT=0x21c, MA_TELEMETRY_HISTORY=0x21d,
       MA_INTERFACE=0x21e, /* Negotiated, owner-authenticated shared interface. */
       MA_LD16_RESERVATIONS=0x226, /* Separate from the interface and 0x21f..0x225 jobs. */
       MA_LD16_SD_TEST=0x227, MA_LD16_SD_STATUS=0x228,
       MA_PCIE_EVIDENCE_VERSION=1, MA_PCIE_EVIDENCE_WORDS=8, MA_PCIE_SUPPLY_WORDS=8,
       MA_TAG=32, MA_MAX_BODY=480, MA_MAX_IMAGE=2*1024*1024 };
#define MA_R228_ACTION ((uint32_t)0x80000211u)
#define MA_LINUX_DIRECT14_ACTION ((uint32_t)0x80000219u)
#define MA_LD16_SD_ACTION ((uint32_t)0x80000227u)
static inline int ma_r228_quarantine_allowed(uint32_t op){
    return op==MA_R228_STATUS||op==MA_R228_READ;
}
static inline int ma_linux_direct14_quarantine_allowed(uint32_t op){
    return op==MA_LINUX_DIRECT14_STATUS||op==MA_LINUX_DIRECT14_READ;
}
typedef int (*ma_sha)(void*,const void*,uint32_t);
static inline int ma_tag(ma_sha sha,const uint8_t *key,const uint8_t *nonce,
                         uint32_t gen,uint32_t seq,const uint8_t *body,size_t n,uint8_t *tag){
    if(!sha||n<4||n>MA_MAX_BODY)return 0;
    uint8_t inner[64+32+8+MA_MAX_BODY] __attribute__((aligned(64)));
    uint8_t outer[96] __attribute__((aligned(64))),digest[32] __attribute__((aligned(64)));
    for(unsigned i=0;i<64;i++){
        uint8_t k=i<32?key[i]:0;inner[i]=k^0x36;outer[i]=k^0x5c;
    }
    memcpy(inner+64,nonce,32);exo_cmd_put(inner+96,gen);exo_cmd_put(inner+100,seq);
    memcpy(inner+104,body,n);
    if(sha(digest,inner,104+n))return 0;
    memcpy(outer+64,digest,32);
    return !sha(tag,outer,96);
}
static inline int ma_equal(const uint8_t *a,const uint8_t *b,size_t n){
    unsigned diff=0;while(n--)diff|=*a++^*b++;return diff==0;
}
static inline int ma_verify(ma_sha sha,const uint8_t *key,const uint8_t *nonce,
                            uint32_t gen,uint32_t seq,const uint8_t *payload,size_t n){
    uint8_t tag[32] __attribute__((aligned(64)));
    if(n<4+MA_TAG||n>MEAPI_MUX_PAYLOAD||!gen||!seq)return 0;
    return ma_tag(sha,key,nonce,gen,seq,payload,n-MA_TAG,tag)&&ma_equal(tag,payload+n-MA_TAG,MA_TAG);
}
static inline int ma_image_valid(const uint8_t *p,size_t n){
    return p&&n>=0xa0&&n<=MA_MAX_IMAGE&&exo_cmd_get(p+0x98)==0x43544347u&&exo_nyx_profile_matches(EXO_STORAGE_PROFILE,p,n);
}
static inline int ma_chunk_valid(uint32_t off,size_t n,uint32_t received,uint32_t size){
    return off==received&&received<=size&&n>0&&n<=MA_MAX_BODY-8&&n<=size-received;
}
#endif
