/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_KEYBOARD_H
#define EXO_EFI_KEYBOARD_H
#include "efi_pool_protocol.h"
#define EXO_EFI_KEY_QUEUE 64u
#define EXO_EFI_KEY_NOT_READY EXO_EFI_ERROR(6)
#define EXO_EFI_TEXT_IN_BYTES 24u
static const unsigned char exo_efi_text_in_guid[16]={
    0xc1,0x77,0x74,0x38,0xc7,0x69,0xd2,0x11,0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b};
struct exo_efi_key {uint16_t scan,unicode;};
struct exo_efi_keyboard {
    struct exo_efi_services *services;
    uint64_t interface,event;
    struct exo_efi_key queue[EXO_EFI_KEY_QUEUE];
    unsigned head,count;
};
/* Serialized, caller-owned virtual input queue. Only an authorized
 * host input producer may enqueue keys; no device capture is performed.
 * The event is a caller-supplied opaque guest token; no event scheduler. */
static inline int exo_efi_keyboard_init(struct exo_efi_keyboard *k,
    struct exo_efi_services *s,uint64_t interface,uint64_t event)
{
    if(!k||!s||!s->memory.memory||s->memory.memory->exited||!event||
       exo_efi_call_span(&s->memory,interface,24,8,EXO_GMEM_READ))return -1;
    memset(k,0,sizeof *k);k->services=s;k->interface=interface;k->event=event;return 0;
}
static inline int exo_efi_keyboard_table(const struct exo_efi_keyboard *k,
    uint64_t reset,uint64_t read,void *out,size_t cap)
{
    if(!k||!reset||!read||!out||cap<24)return -1;
    unsigned char b[24];
    exo_efi_mem_put(b,reset,8);exo_efi_mem_put(b+8,read,8);
    exo_efi_mem_put(b+16,k->event,8);memcpy(out,b,24);return 0;
}
static inline int exo_efi_keyboard_ready(const struct exo_efi_keyboard *k)
{return k&&k->services&&!k->services->memory.memory->exited&&k->count!=0;}
/* Standard basic UEFI scan keys 1..0x17 or printable UCS-2,
 * CR/BS/TAB. No surrogate/control sequences, no modifier state. */
static inline int exo_efi_keyboard_push(struct exo_efi_keyboard *k,uint16_t scan,uint16_t unicode)
{
    if(!k||!k->services||k->services->memory.memory->exited||
       k->count>=EXO_EFI_KEY_QUEUE||(!scan==!unicode)||scan>0x17||
       (unicode&&((unicode<32&&unicode!=8&&unicode!=9&&unicode!=13)||
        unicode==127||(unicode>=0xd800&&unicode<=0xdfff))))return -1;
    k->queue[(k->head+k->count)%EXO_EFI_KEY_QUEUE]=(struct exo_efi_key){scan,unicode};
    k->count++;return 0;
}
/* EFI_SIMPLE_TEXT_INPUT_PROTOCOL Reset and ReadKeyStroke. A failed
 * pointer validation never consumes a key. Empty returns NOT_READY
 * without changing guest RAM. After exit all methods are unsupported. */
static inline uint64_t exo_efi_keyboard_dispatch(void *ctx,unsigned method,const uint64_t a[5])
{
    struct exo_efi_keyboard *k=ctx;
    if(!k||!a||!k->services||k->services->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    if(a[0]!=k->interface)return EXO_EFI_INVALID;
    if(method==0){
        if(a[1]>1)return EXO_EFI_INVALID;
        k->head=k->count=0;memset(k->queue,0,sizeof k->queue);return 0;
    }
    if(method!=1)return EXO_EFI_UNSUPPORTED;
    if(exo_efi_call_span(&k->services->memory,a[1],4,2,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    if(!k->count)return EXO_EFI_KEY_NOT_READY;
    struct exo_efi_key key=k->queue[k->head];unsigned char b[4];
    exo_efi_mem_put(b,key.scan,2);exo_efi_mem_put(b+2,key.unicode,2);
    if(exo_gmem_write(k->services->memory.ram,a[1],b,4))return EXO_EFI_INVALID;
    k->queue[k->head]=(struct exo_efi_key){0};k->head=(k->head+1)%EXO_EFI_KEY_QUEUE;k->count--;
    return 0;
}
#endif
