/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_REMOTE_FRAME_H
#define EXO_REMOTE_FRAME_H
#include <stdint.h>
#include <stddef.h>
/* R01 outbound-only framing, not USB transport or authentication.
 * All remote commands/input/media writes are intentionally absent. */
#define EXO_REMOTE_HEADER 16u
#define EXO_REMOTE_MAX_PAYLOAD 65536u
enum exo_remote_type { EXO_REMOTE_HELLO=1, EXO_REMOTE_FRAME_CHUNK=2, EXO_REMOTE_TRACE=3 };
struct exo_remote_frame { uint32_t type,seq,length; };
static inline int exo_remote_payload_valid(uint32_t type,uint32_t len)
{
    switch(type){
    case EXO_REMOTE_HELLO:return len==0;
    case EXO_REMOTE_FRAME_CHUNK:return len>0 && len<=EXO_REMOTE_MAX_PAYLOAD;
    case EXO_REMOTE_TRACE:return len>=16 && len<=1552 && (len-16)%24==0;
    default:return 0;
    }
}
static inline void exo_remote_put32(unsigned char *p,uint32_t v)
{ for(unsigned i=0;i<4;i++){p[i]=(unsigned char)v;v>>=8;} }
static inline uint32_t exo_remote_get32(const unsigned char *p)
{ return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
/* Header: "EXR", version byte 1, type u32, seq u32, payload length u32.
 * Caller supplies a complete packet; no allocation and no implicit dispatch.
 * Payload is opaque, must be separately validated before use. */
static inline int exo_remote_encode(void *dst,size_t cap,const struct exo_remote_frame *f)
{
    if(!dst || cap<EXO_REMOTE_HEADER || !f ||
        !exo_remote_payload_valid(f->type,f->length))return -1;
    unsigned char *p=dst;p[0]='E';p[1]='X';p[2]='R';p[3]=1;
    exo_remote_put32(p+4,f->type);exo_remote_put32(p+8,f->seq);
    exo_remote_put32(p+12,f->length);return 0;
}
static inline int exo_remote_decode(const void *src,size_t bytes,struct exo_remote_frame *f)
{
    if(!src || !f || bytes<EXO_REMOTE_HEADER)return -1;
    const unsigned char *p=src;
    if(p[0]!='E'||p[1]!='X'||p[2]!='R'||p[3]!=1)return -1;
    struct exo_remote_frame next={exo_remote_get32(p+4),exo_remote_get32(p+8),exo_remote_get32(p+12)};
    if(!exo_remote_payload_valid(next.type,next.length) || bytes-EXO_REMOTE_HEADER!=next.length)return -1;
    *f=next;return 0;
}
#endif
