/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_IPC_H
#define MEAPI_IPC_H
#include "usb_command.h"
/* Transport-neutral single-client mailbox. The platform must map dedicated
 * shared memory and provide ordered, coherent 32-bit loads/stores. Neither
 * a volatile cast nor this protocol supplies cache coherence or isolation.
 * Only the provisioning owner initializes it, with both peers stopped.
 * No physical address, pointer or native ABI crosses the boundary. */
enum { MI_MAGIC=0, MI_GENERATION=1, MI_HEARTBEAT=2, MI_REQUEST=3,
       MI_RESPONSE=11, MI_REQ_SEQ=19, MI_RESP_SEQ=20, MI_FAULT=21, MI_WORDS=32 };
#define MEAPI_IPC_MAGIC 0x3149504du /* MPI1 */
enum meapi_ipc_result { MI_OK, MI_WAIT, MI_BUSY, MI_INVALID, MI_LOST };
struct meapi_ipc_bus {
    void *ctx;
    uint32_t (*load)(void *,unsigned);
    void (*store)(void *,unsigned,uint32_t);
};
struct meapi_ipc_peer { uint32_t generation,sequence; unsigned pending,failed; };
static inline uint32_t mi_get(const struct meapi_ipc_bus *b,unsigned i){
    return b->load(b->ctx,i);
}
static inline void mi_put(const struct meapi_ipc_bus *b,unsigned i,uint32_t v){
    b->store(b->ctx,i,v);
}
static inline int mi_valid(const struct meapi_ipc_bus *b,uint32_t g){
    return g&&mi_get(b,MI_MAGIC)==MEAPI_IPC_MAGIC&&mi_get(b,MI_GENERATION)==g&&!mi_get(b,MI_FAULT);
}
static inline int mi_init(const struct meapi_ipc_bus *b,uint32_t generation){
    if(!generation)return 0;
    mi_put(b,MI_MAGIC,0);
    for(unsigned i=1;i<MI_WORDS;i++)mi_put(b,i,0);
    mi_put(b,MI_GENERATION,generation);
    mi_put(b,MI_MAGIC,MEAPI_IPC_MAGIC);
    return 1;
}
static inline int mi_attach(struct meapi_ipc_peer *p,const struct meapi_ipc_bus *b,uint32_t generation){
    if(!mi_valid(b,generation)||mi_get(b,MI_REQ_SEQ)||mi_get(b,MI_RESP_SEQ))return 0;
    p->generation=generation;p->sequence=1;p->pending=p->failed=0;return 1;
}
static inline void mi_frame_write(const struct meapi_ipc_bus *b,unsigned offset,const uint8_t *f){
    for(unsigned i=0;i<8;i++)mi_put(b,offset+i,exo_cmd_get(f+4*i));
}
static inline void mi_frame_read(const struct meapi_ipc_bus *b,unsigned offset,uint8_t *f){
    for(unsigned i=0;i<8;i++)exo_cmd_put(f+4*i,mi_get(b,offset+i));
}
static inline enum meapi_ipc_result mi_submit(struct meapi_ipc_peer *p,const struct meapi_ipc_bus *b,uint32_t op){
    if(p->failed||!mi_valid(b,p->generation)){p->failed=1;return MI_LOST;}
    if(p->pending)return MI_BUSY;
    if(op!=EXO_PING&&op!=EXO_STATUS)return MI_INVALID;
    if(!p->sequence||p->sequence==UINT32_MAX)return MI_LOST;
    if(mi_get(b,MI_REQ_SEQ)!=p->sequence-1||mi_get(b,MI_RESP_SEQ)!=p->sequence-1)return MI_LOST;
    uint8_t f[EXO_CMD_SIZE];
    exo_cmd_frame(f,p->sequence,op,0,0,0);
    mi_frame_write(b,MI_REQUEST,f);
    mi_put(b,MI_REQ_SEQ,p->sequence);p->pending=op;
    return MI_OK;
}
static inline enum meapi_ipc_result mi_receive(struct meapi_ipc_peer *p,const struct meapi_ipc_bus *b,uint32_t *a,uint32_t *v){
    if(p->failed||!mi_valid(b,p->generation)){p->failed=1;return MI_LOST;}
    if(!p->pending||!a||!v)return MI_INVALID;
    uint32_t seq=mi_get(b,MI_RESP_SEQ);
    if(seq==p->sequence-1)return MI_WAIT;
    if(seq!=p->sequence){p->failed=1;return MI_LOST;}
    uint8_t f[EXO_CMD_SIZE];mi_frame_read(b,MI_RESPONSE,f);
    if(!mi_valid(b,p->generation)||mi_get(b,MI_RESP_SEQ)!=seq||
       exo_cmd_get(f)!=EXO_CMD_MAGIC||exo_cmd_get(f+4)!=EXO_CMD_VERSION||
       exo_cmd_get(f+8)!=seq||exo_cmd_get(f+12)!=p->pending||
       exo_cmd_get(f+16)||exo_cmd_get(f+28)!=exo_cmd_crc(f,28)){p->failed=1;return MI_LOST;}
    *a=exo_cmd_get(f+20);*v=exo_cmd_get(f+24);
    p->pending=0;++p->sequence;return MI_OK;
}
/* Responder owns heartbeat and response only. The caller schedules a tick
 * independently of the requester, and passes non-sensitive status values.
 * A corrupt or unexpected sequence is terminal until explicit reprovision. */
static inline enum meapi_ipc_result mi_service(const struct meapi_ipc_bus *b,uint32_t generation,uint32_t a,uint32_t v){
    if(!mi_valid(b,generation))return MI_LOST;
    mi_put(b,MI_HEARTBEAT,mi_get(b,MI_HEARTBEAT)+1);
    uint32_t req=mi_get(b,MI_REQ_SEQ),resp=mi_get(b,MI_RESP_SEQ);
    if(req==resp)return MI_WAIT;
    if(!req||req==UINT32_MAX||req!=resp+1){mi_put(b,MI_FAULT,1);return MI_LOST;}
    uint8_t f[EXO_CMD_SIZE];mi_frame_read(b,MI_REQUEST,f);
    if(!mi_valid(b,generation)||mi_get(b,MI_REQ_SEQ)!=req)return MI_LOST;
    unsigned status=exo_cmd_check(f,sizeof f,req);
    uint32_t op=exo_cmd_get(f+12);
    if(status){mi_put(b,MI_FAULT,1);return MI_INVALID;}
    if(op==EXO_PING){a=EXO_CMD_VERSION;v=3;}
    else if(op!=EXO_STATUS){mi_put(b,MI_FAULT,1);return MI_INVALID;}
    exo_cmd_frame(f,req,op,0,a,v);
    mi_frame_write(b,MI_RESPONSE,f);
    mi_put(b,MI_RESP_SEQ,req);
    return MI_OK;
}
#endif
