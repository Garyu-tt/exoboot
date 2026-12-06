/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_PROTOCOL_TRAP_H
#define EXO_EFI_PROTOCOL_TRAP_H
#include "efi_amd64_call.h"
#define EXO_EFI_PROTOCOL_TRAP_LIMIT 128u
#define EXO_EFI_METHOD_MAX_ARGS 10u
typedef uint64_t (*exo_efi_wide_dispatch)(void *,unsigned,const uint64_t[10]);
/* Fixed method entrypoints, registered by trusted firmware setup.
 * Each reserves a 16-byte guest address cell; only its first byte
 * is a valid entry. No execution or host pointer exposure. */
struct exo_efi_method_trap {
    uint64_t target;
    unsigned method,arity;
    exo_efi_trap_dispatch dispatch;
    void *context;
    exo_efi_wide_dispatch wide;
};
struct exo_efi_protocol_traps {
    struct exo_efi_method_trap methods[EXO_EFI_PROTOCOL_TRAP_LIMIT];
    size_t count;
};
static inline int exo_efi_method_add(struct exo_efi_protocol_traps *t,uint64_t target,
    unsigned method,unsigned arity,exo_efi_trap_dispatch dispatch,void *context)
{
    if(!t||t->count>=EXO_EFI_PROTOCOL_TRAP_LIMIT||!target||
       target%16||target>UINT64_MAX-16||
       !exo_efi_canonical48(target)||!exo_efi_canonical48(target+15)||
       !arity||arity>5||!dispatch)return -1;
    for(size_t i=0;i<t->count;i++)
        if(t->methods[i].target==target)return -1;
    t->methods[t->count++]=(struct exo_efi_method_trap){target,method,arity,dispatch,context,NULL};
    return 0;
}
static inline int exo_efi_method_add_wide(struct exo_efi_protocol_traps *t,uint64_t target,
    unsigned method,unsigned arity,exo_efi_wide_dispatch dispatch,void *context)
{
    if(!t||t->count>=EXO_EFI_PROTOCOL_TRAP_LIMIT||!target||
       target%16||target>UINT64_MAX-16||
       !exo_efi_canonical48(target)||!exo_efi_canonical48(target+15)||
       !arity||arity>EXO_EFI_METHOD_MAX_ARGS||!dispatch)return -1;
    for(size_t i=0;i<t->count;i++)
        if(t->methods[i].target==target)return -1;
    t->methods[t->count++]=(struct exo_efi_method_trap){target,method,arity,NULL,context,dispatch};
    return 0;
}
static inline const struct exo_efi_method_trap *exo_efi_method_find(
    const struct exo_efi_protocol_traps *t,uint64_t address)
{
    if(!t||t->count>EXO_EFI_PROTOCOL_TRAP_LIMIT)return NULL;
    for(size_t i=0;i<t->count;i++)
        if(address>=t->methods[i].target&&address-t->methods[i].target<16)return &t->methods[i];
    return NULL;
}
/* Router covers boot table plus protocol method cells. Register only
 * method cells outside the boot trap range. On malformed entry no
 * callbacks execute and registers are unchanged. The runtime must
 * validate guest fetch on return, reserve trap addresses and freeze
 * mappings during calls. Only identity-mapped AMD64 is modeled. */
static inline int exo_efi_route_call(const struct exo_efi_protocol_traps *t,
    uint64_t boot,const struct exo_gmem *ram,struct exo_efi_amd64_regs *r,
    exo_efi_trap_dispatch boot_dispatch,void *boot_context)
{
    if(!t||t->count>EXO_EFI_PROTOCOL_TRAP_LIMIT||!r||!boot_dispatch||
       !exo_efi_trap_range(boot))return -1;
    for(size_t i=0;i<t->count;i++)
        if(t->methods[i].target>=boot&&t->methods[i].target-boot<EXO_EFI_TRAP_BYTES)
            return -1;
    unsigned is_boot=r->rip>=boot&&r->rip-boot<EXO_EFI_TRAP_BYTES;
    const struct exo_efi_method_trap *m=exo_efi_method_find(t,r->rip);
    if(!is_boot&&!m)return 0;
    if(r->rsp%16!=8||r->rsp>UINT64_MAX-48||
       !exo_efi_canonical48(r->rsp)||!exo_efi_canonical48(r->rsp+47))return -1;
    unsigned char word[8];
    if(exo_gmem_read(ram,r->rsp,word,8))return -1;
    uint64_t ret=exo_efi_trap_le64(word);
    if(!ret||!exo_efi_canonical48(ret)||exo_efi_method_find(t,ret)||
       (ret>=boot&&ret-boot<EXO_EFI_TRAP_BYTES))return -1;
    if(is_boot)return exo_efi_amd64_call(boot,ram,r,boot_dispatch,boot_context);
    if(r->rip!=m->target||!m->arity||m->arity>EXO_EFI_METHOD_MAX_ARGS||
       (!!m->wide==!!m->dispatch)||(!m->wide&&m->arity>5))return -1;
    uint64_t a[EXO_EFI_METHOD_MAX_ARGS]={r->rcx};
    if(m->arity>1)a[1]=r->rdx;
    if(m->arity>2)a[2]=r->r8;
    if(m->arity>3)a[3]=r->r9;
    for(unsigned i=4;i<m->arity;i++){
        uint64_t off=40+8*(i-4);
        if(r->rsp>UINT64_MAX-off-8||!exo_efi_canonical48(r->rsp+off+7)||
           exo_gmem_read(ram,r->rsp+off,word,8))return -1;
        a[i]=exo_efi_trap_le64(word);
    }
    uint64_t status=m->wide?m->wide(m->context,m->method,a):m->dispatch(m->context,m->method,a);
    r->rax=status;r->rsp+=8;r->rip=ret;return 1;
}
#endif
