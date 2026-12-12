/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_CREDENTIAL_ENTRY_H
#define EXO_CREDENTIAL_ENTRY_H
#include <stdint.h>
#include <stddef.h>
/* Offline entry primitive. Evidence is supplied by a trusted, serialized
 * supervisor, not by a remote client. No hardware isolation claimed.
 * The real UI must prove every gate before using this with real secrets. */
#define CE_MAX 64u
enum ce_kind { CE_WLAN_PASSPHRASE=1, CE_IPMI_PASSWORD=2 };
enum ce_phase { CE_IDLE, CE_ENTRY, CE_CONFIRM, CE_READY };
enum ce_gate {
    CE_LOCAL_INPUT=1u, CE_REMOTE_INPUT_QUIESCED=2u,
    CE_CAPTURE_QUIESCED=4u, CE_LOCAL_SCREENSHOT_BLOCKED=8u,
    CE_CONSUMER_READY=16u, CE_ALL=31u
};
struct ce_entry {
    uint32_t generation;
    enum ce_kind kind;
    enum ce_phase phase;
    unsigned length,confirmation_length;
    unsigned char secret[CE_MAX],confirmation[CE_MAX];
};
/* Volatile writes keep zeroization observable to the compiler.
 * Does not erase CPU registers, caller copies or physical remnants. */
static inline void ce_zero(void *p,size_t n)
{
    volatile unsigned char *b=(volatile unsigned char *)p;
    while(n--)*b++=0;
}
static inline void ce_cancel(struct ce_entry *e)
{
    if(!e)return;
    uint32_t generation=e->generation;
    ce_zero(e,sizeof *e);
    e->generation=generation;
}
static inline int ce_begin(struct ce_entry *e,uint32_t generation,
    enum ce_kind kind,unsigned gates)
{
    if(!e||e->phase!=CE_IDLE||!generation||generation<=e->generation||
       gates!=CE_ALL||(kind!=CE_WLAN_PASSPHRASE&&kind!=CE_IPMI_PASSWORD))return 0;
    ce_cancel(e);e->generation=generation;e->kind=kind;e->phase=CE_ENTRY;
    return 1;
}
static inline int ce_guard(struct ce_entry *e,uint32_t generation,unsigned gates)
{
    if(!e||e->phase==CE_IDLE||generation!=e->generation)return 0;
    if(gates!=CE_ALL){ce_cancel(e);return 0;}
    return 1;
}
static inline unsigned ce_limit(enum ce_kind kind)
{return kind==CE_WLAN_PASSPHRASE?63u:CE_MAX;}
static inline unsigned ce_minimum(enum ce_kind kind)
{return kind==CE_WLAN_PASSPHRASE?8u:12u;}
static inline int ce_append(struct ce_entry *e,uint32_t generation,unsigned gates,unsigned char c)
{
    if(!ce_guard(e,generation,gates)||(e->phase!=CE_ENTRY&&e->phase!=CE_CONFIRM)||
       c<32||c>126)return 0;
    unsigned *n=e->phase==CE_ENTRY?&e->length:&e->confirmation_length;
    unsigned char *b=e->phase==CE_ENTRY?e->secret:e->confirmation;
    if(*n>=ce_limit(e->kind))return 0;
    b[(*n)++]=c;return 1;
}
static inline int ce_backspace(struct ce_entry *e,uint32_t generation,unsigned gates)
{
    if(!ce_guard(e,generation,gates)||(e->phase!=CE_ENTRY&&e->phase!=CE_CONFIRM))return 0;
    unsigned *n=e->phase==CE_ENTRY?&e->length:&e->confirmation_length;
    unsigned char *b=e->phase==CE_ENTRY?e->secret:e->confirmation;
    if(!*n)return 0;
    b[--*n]=0;return 1;
}
static inline int ce_clear(struct ce_entry *e,uint32_t generation,unsigned gates)
{
    if(!ce_guard(e,generation,gates)||(e->phase!=CE_ENTRY&&e->phase!=CE_CONFIRM))return 0;
    if(e->phase==CE_ENTRY){ce_zero(e->secret,CE_MAX);e->length=0;}
    else{ce_zero(e->confirmation,CE_MAX);e->confirmation_length=0;}
    return 1;
}
/* No plaintext display. Caller must also suppress capture of key positions. */
static inline int ce_mask(struct ce_entry *e,uint32_t generation,unsigned gates,char out[CE_MAX+1])
{
    if(!out)return 0;
    out[0]=0;
    if(!ce_guard(e,generation,gates))return 0;
    unsigned n=e->phase==CE_CONFIRM?e->confirmation_length:e->length;
    for(unsigned i=0;i<n;i++)out[i]='*';
    out[n]=0;return 1;
}
static inline int ce_next(struct ce_entry *e,uint32_t generation,unsigned gates)
{
    if(!ce_guard(e,generation,gates))return 0;
    if(e->phase==CE_ENTRY){
        if(e->length<ce_minimum(e->kind))return 0;
        e->phase=CE_CONFIRM;return 1;
    }
    if(e->phase!=CE_CONFIRM)return 0;
    unsigned diff=e->length^e->confirmation_length;
    for(unsigned i=0;i<CE_MAX;i++)diff|=e->secret[i]^e->confirmation[i];
    if(diff){ce_cancel(e);return 0;}
    ce_zero(e->confirmation,CE_MAX);e->confirmation_length=0;
    e->phase=CE_READY;return 1;
}
typedef int (*ce_consume)(void *,enum ce_kind,const unsigned char *,unsigned);
/* Consumer must synchronously copy/derive what it needs, not retain pointer
 * or reenter this editor. Erase on either success or refusal. */
static inline int ce_deliver(struct ce_entry *e,uint32_t generation,unsigned gates,
    ce_consume consume,void *ctx)
{
    if(!ce_guard(e,generation,gates)||e->phase!=CE_READY)return 0;
    int ok=consume&&consume(ctx,e->kind,e->secret,e->length)==1;
    ce_cancel(e);return ok;
}
#endif
