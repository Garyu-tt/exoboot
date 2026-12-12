/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_MUX_H
#define EXO_MEAPI_MUX_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "usb_command.h"
/* Single-owner broker, independent of wire transport. No DMA pointers cross
 * channel boundaries. The link driver retains its own in-flight buffer.
 * Queue admission is not authentication or permission to execute a request. */
#define MEAPI_MUX_MAGIC 0x31584d45u /* EMX1 */
#define MEAPI_MUX_HEADER 24u
#define MEAPI_MUX_PAYLOAD 512u
#define MEAPI_MUX_DEPTH 4u
#define MEAPI_MUX_FRAME (MEAPI_MUX_HEADER+MEAPI_MUX_PAYLOAD)
enum meapi_channel { MEAPI_MANAGEMENT, MEAPI_FILES, MEAPI_HID, MEAPI_GUEST, MEAPI_CHANNELS };
enum meapi_mux_result { MUX_OK, MUX_EMPTY, MUX_FULL, MUX_INVALID, MUX_SEQUENCE, MUX_STALE };
struct meapi_packet {
    uint32_t sequence;
    uint16_t length;
    uint8_t channel;
    uint8_t payload[MEAPI_MUX_PAYLOAD];
};
struct meapi_lane {
    struct meapi_packet items[MEAPI_MUX_DEPTH];
    uint32_t expected;
    uint8_t read, count;
};
struct meapi_mux {
    struct meapi_lane lanes[MEAPI_CHANNELS];
    uint32_t generation;
    uint8_t cursor, management_streak;
};
/* Called by the link owner only after old transport transactions are stopped.
 * The externally negotiated nonzero generation must not be reused. */
static inline int meapi_mux_init(struct meapi_mux *m,uint32_t generation){
    if(!m||!generation)return 0;
    memset(m,0,sizeof *m);
    m->generation=generation;
    m->cursor=1;
    for(unsigned i=0;i<MEAPI_CHANNELS;i++)m->lanes[i].expected=1;
    return 1;
}
/* 6 little-endian words: magic, channel, generation, sequence, length, CRC.
 * CRC covers the first 20 bytes and payload, not the CRC field itself. */
static inline uint32_t meapi_mux_crc(const uint8_t *f,size_t n){
    uint32_t c=~0u;
    for(size_t i=0;i<n;i++){
        if(i>=20&&i<24)continue;
        c^=f[i];
        for(unsigned bit=0;bit<8;bit++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
    }
    return ~c;
}
static inline size_t meapi_mux_encode(uint8_t *f,size_t cap,uint32_t gen,
    unsigned ch,uint32_t seq,const void *data,size_t n){
    if(!f||!gen||!seq||seq==UINT32_MAX||ch>=MEAPI_CHANNELS||
       !data||!n||n>MEAPI_MUX_PAYLOAD||cap<MEAPI_MUX_HEADER+n)return 0;
    exo_cmd_put(f,MEAPI_MUX_MAGIC);exo_cmd_put(f+4,ch);
    exo_cmd_put(f+8,gen);exo_cmd_put(f+12,seq);exo_cmd_put(f+16,(uint32_t)n);
    memcpy(f+MEAPI_MUX_HEADER,data,n);
    exo_cmd_put(f+20,meapi_mux_crc(f,MEAPI_MUX_HEADER+n));
    return MEAPI_MUX_HEADER+n;
}
/* Full lane consumes neither the sequence nor any other lane's slots.
 * Caller retries the same sequence only after receiving explicit FULL. */
static inline enum meapi_mux_result meapi_mux_ingest(struct meapi_mux *m,const uint8_t *f,size_t n){
    if(!m||!m->generation||!f||n<MEAPI_MUX_HEADER||n>MEAPI_MUX_FRAME)return MUX_INVALID;
    uint32_t ch=exo_cmd_get(f+4),seq=exo_cmd_get(f+12),len=exo_cmd_get(f+16);
    if(exo_cmd_get(f)!=MEAPI_MUX_MAGIC||ch>=MEAPI_CHANNELS||!len||
       len!=n-MEAPI_MUX_HEADER||exo_cmd_get(f+20)!=meapi_mux_crc(f,n))return MUX_INVALID;
    if(exo_cmd_get(f+8)!=m->generation)return MUX_STALE;
    struct meapi_lane *l=&m->lanes[ch];
    if(!seq||seq==UINT32_MAX||seq!=l->expected)return MUX_SEQUENCE;
    if(l->count==MEAPI_MUX_DEPTH)return MUX_FULL;
    struct meapi_packet *p=&l->items[(l->read+l->count)%MEAPI_MUX_DEPTH];
    memset(p,0,sizeof *p);
    p->sequence=seq;p->length=(uint16_t)len;p->channel=(uint8_t)ch;
    memcpy(p->payload,f+MEAPI_MUX_HEADER,len);
    ++l->count;++l->expected;
    return MUX_OK;
}
/* At most two management packets before servicing another nonempty lane.
 * Other channels rotate fairly. Selection cost is bounded by channel count.
 * Caller must finish/copy the dequeued packet before submitting another DMA. */
static inline enum meapi_mux_result meapi_mux_next(struct meapi_mux *m,struct meapi_packet *p){
    if(!m||!p||!m->generation)return MUX_INVALID;
    unsigned ch=MEAPI_CHANNELS;
    if(m->lanes[0].count&&m->management_streak<2)ch=0;
    else{
        for(unsigned i=0;i<MEAPI_CHANNELS-1;i++){
            unsigned k=1+(m->cursor-1+i)%(MEAPI_CHANNELS-1);
            if(m->lanes[k].count){ch=k;m->cursor=(uint8_t)(1+k%(MEAPI_CHANNELS-1));break;}
        }
        if(ch==MEAPI_CHANNELS&&m->lanes[0].count)ch=0;
    }
    if(ch==MEAPI_CHANNELS)return MUX_EMPTY;
    struct meapi_lane *l=&m->lanes[ch];
    *p=l->items[l->read];
    l->read=(uint8_t)((l->read+1)%MEAPI_MUX_DEPTH);--l->count;
    if(ch==0){if(m->management_streak<2)++m->management_streak;}
    else m->management_streak=0;
    return MUX_OK;
}
#endif
