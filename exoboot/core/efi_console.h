/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_CONSOLE_H
#define EXO_EFI_CONSOLE_H
#include "efi_pool_protocol.h"
#define EXO_EFI_TEXT_OUT_BYTES 80u
#define EXO_EFI_TEXT_MODE_BYTES 24u
#define EXO_EFI_TEXT_LIMIT 1024u
#define EXO_EFI_TEXT_COLS 80u
#define EXO_EFI_TEXT_ROWS 25u
static const unsigned char exo_efi_text_out_guid[16]={
    0xc2,0x77,0x74,0x38,0xc7,0x69,0xd2,0x11,0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b};
enum exo_efi_text_method {EXO_TEXT_RESET,EXO_TEXT_OUTPUT,EXO_TEXT_TEST,
    EXO_TEXT_QUERY,EXO_TEXT_SET_MODE,EXO_TEXT_SET_ATTRIBUTE,EXO_TEXT_CLEAR,
    EXO_TEXT_CURSOR,EXO_TEXT_VISIBLE};
struct exo_efi_text {
    struct exo_efi_services *services;
    uint64_t interface,mode;
    unsigned col,row,attribute,visible;
    uint16_t cells[EXO_EFI_TEXT_COLS*EXO_EFI_TEXT_ROWS];
    unsigned char attributes[EXO_EFI_TEXT_COLS*EXO_EFI_TEXT_ROWS];
};
static inline void exo_text_clear(struct exo_efi_text *t)
{
    for(size_t i=0;i<EXO_EFI_TEXT_COLS*EXO_EFI_TEXT_ROWS;i++){
        t->cells[i]=' ';t->attributes[i]=(unsigned char)t->attribute;
    }
    t->col=t->row=0;
}
static inline int exo_text_publish(const struct exo_efi_text *t)
{
    unsigned char b[24]={0};
    exo_efi_mem_put(b,1,4);exo_efi_mem_put(b+8,t->attribute,4);
    exo_efi_mem_put(b+12,t->col,4);exo_efi_mem_put(b+16,t->row,4);
    b[20]=(unsigned char)t->visible;
    return exo_gmem_write(t->services->memory.ram,t->mode,b,sizeof b);
}
/* Host-owned text grid, guest-visible mode object. Caller reserves all
 * interface/mode memory and serializes access. No real display output. */
static inline int exo_text_init(struct exo_efi_text *t,struct exo_efi_services *s,
    uint64_t interface,uint64_t mode)
{
    if(!t||!s||!s->memory.memory||s->memory.memory->exited||
       exo_efi_call_span(&s->memory,interface,80,8,EXO_GMEM_READ)||
       exo_efi_call_span(&s->memory,mode,24,4,EXO_GMEM_WRITE)||
       exo_efi_call_overlap(interface,80,mode,24))return -1;
    memset(t,0,sizeof *t);t->services=s;t->interface=interface;t->mode=mode;
    t->attribute=7;t->visible=1;exo_text_clear(t);return exo_text_publish(t);
}
static inline int exo_text_table(const struct exo_efi_text *t,const uint64_t methods[9],
    void *out,size_t cap)
{
    if(!t||!methods||!out||cap<80)return -1;
    unsigned char b[80]={0};
    for(unsigned i=0;i<9;i++){
        if(!methods[i])return -1;
        exo_efi_mem_put(b+8*i,methods[i],8);
    }
    exo_efi_mem_put(b+72,t->mode,8);memcpy(out,b,80);return 0;
}
static inline void exo_text_newline(struct exo_efi_text *t)
{
    if(++t->row<EXO_EFI_TEXT_ROWS)return;
    t->row=EXO_EFI_TEXT_ROWS-1;
    const size_t n=(EXO_EFI_TEXT_ROWS-1)*EXO_EFI_TEXT_COLS;
    memmove(t->cells,t->cells+EXO_EFI_TEXT_COLS,n*sizeof t->cells[0]);
    memmove(t->attributes,t->attributes+EXO_EFI_TEXT_COLS,n);
    for(size_t i=n;i<n+EXO_EFI_TEXT_COLS;i++){
        t->cells[i]=' ';t->attributes[i]=(unsigned char)t->attribute;
    }
}
/* Preflight complete bounded UTF-16LE string; only ASCII printable and
 * CR/LF/BS supported. No mutation for malformed or unsupported strings. */
static inline uint64_t exo_text_string(struct exo_efi_text *t,uint64_t ptr,unsigned test)
{
    uint16_t chars[EXO_EFI_TEXT_LIMIT];size_t n=0;
    if(!ptr||ptr%2||ptr>UINT64_MAX-2*EXO_EFI_TEXT_LIMIT)return EXO_EFI_INVALID;
    for(;n<EXO_EFI_TEXT_LIMIT;n++){
        unsigned char b[2];
        if(exo_gmem_read(t->services->memory.ram,ptr+2*n,b,2))return EXO_EFI_INVALID;
        unsigned c=b[0]|((unsigned)b[1]<<8);
        if(!c)break;
        if(c!=8&&c!=10&&c!=13&&(c<32||c>126))return EXO_EFI_UNSUPPORTED;
        chars[n]=(uint16_t)c;
    }
    if(n==EXO_EFI_TEXT_LIMIT)return EXO_EFI_INVALID;
    if(test)return 0;
    for(size_t i=0;i<n;i++){
        unsigned c=chars[i];
        if(c==13)t->col=0;
        else if(c==10)exo_text_newline(t);
        else if(c==8){
            if(t->col)t->col--;
            else if(t->row){t->row--;t->col=EXO_EFI_TEXT_COLS-1;}
        }else{
            size_t p=t->row*EXO_EFI_TEXT_COLS+t->col;
            t->cells[p]=(uint16_t)c;t->attributes[p]=(unsigned char)t->attribute;
            if(++t->col==EXO_EFI_TEXT_COLS){t->col=0;exo_text_newline(t);}
        }
    }
    return 0;
}
static inline uint64_t exo_text_dispatch(void *context,unsigned method,const uint64_t a[5])
{
    struct exo_efi_text *t=context;
    if(!t||!a||!t->services||t->services->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    struct exo_efi_memory_call *c=&t->services->memory;
    if(a[0]!=t->interface||exo_efi_call_span(c,t->mode,24,4,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    switch(method){
    case EXO_TEXT_RESET:
        if(a[1]>1)return EXO_EFI_INVALID;
        t->attribute=7;t->visible=1;exo_text_clear(t);break;
    case EXO_TEXT_OUTPUT:{
        uint64_t rc=exo_text_string(t,a[1],0);if(rc)return rc;break;}
    case EXO_TEXT_TEST:return exo_text_string(t,a[1],1);
    case EXO_TEXT_QUERY:
        if(a[1])return EXO_EFI_UNSUPPORTED;
        if(exo_efi_call_span(c,a[2],8,8,EXO_GMEM_WRITE)||
           exo_efi_call_span(c,a[3],8,8,EXO_GMEM_WRITE)||
           exo_efi_call_overlap(a[2],8,a[3],8))return EXO_EFI_INVALID;
        if(exo_efi_call_put(c,a[2],EXO_EFI_TEXT_COLS,8)||
           exo_efi_call_put(c,a[3],EXO_EFI_TEXT_ROWS,8))return EXO_EFI_INVALID;
        return 0;
    case EXO_TEXT_SET_MODE:
        if(a[1])return EXO_EFI_UNSUPPORTED;
        exo_text_clear(t);break;
    case EXO_TEXT_SET_ATTRIBUTE:
        if(a[1]>0x7f)return EXO_EFI_UNSUPPORTED;
        t->attribute=(unsigned)a[1];break;
    case EXO_TEXT_CLEAR:exo_text_clear(t);break;
    case EXO_TEXT_CURSOR:
        if(a[1]>=EXO_EFI_TEXT_COLS||a[2]>=EXO_EFI_TEXT_ROWS)return EXO_EFI_UNSUPPORTED;
        t->col=(unsigned)a[1];t->row=(unsigned)a[2];break;
    case EXO_TEXT_VISIBLE:
        if(a[1]>1)return EXO_EFI_INVALID;
        t->visible=(unsigned)a[1];break;
    default:return EXO_EFI_UNSUPPORTED;
    }
    return exo_text_publish(t)?EXO_EFI_INVALID:0;
}
#endif
