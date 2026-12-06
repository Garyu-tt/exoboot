/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_AMD64_CALL_H
#define EXO_EFI_AMD64_CALL_H
#include "efi_tables.h"
#include "guest_memory.h"
/* Synthetic AMD64 EFI service trap range. Runtime must intercept RIP
 * before fetching any instruction there. No host execution, no CPU
 * privilege transition, no actual Skrillex integration. Addresses and
 * stack pointers are identity-mapped guest linear/physical addresses.
 * Caller reserves the entire range, serializes guest state and mappings,
 * validates subsequent instruction fetch and implements service handlers. */
#define EXO_EFI_TRAP_STRIDE 16u
#define EXO_EFI_TRAP_BYTES (EXO_EFI_BS_SLOTS*EXO_EFI_TRAP_STRIDE)
#define EXO_EFI_TRAP_UNSUPPORTED UINT64_C(0x8000000000000003)
struct exo_efi_amd64_regs {
    uint64_t rip,rsp,rax,rcx,rdx,r8,r9;
};
typedef uint64_t (*exo_efi_trap_dispatch)(void *,unsigned,const uint64_t[5]);
static inline int exo_efi_canonical48(uint64_t a)
{
    return (a>>47)==0||(a>>47)==0x1ffff;
}
static inline int exo_efi_trap_range(uint64_t base)
{
    return base&&!(base%EXO_EFI_TRAP_STRIDE)&&
        base<=UINT64_MAX-EXO_EFI_TRAP_BYTES&&exo_efi_canonical48(base)&&
        exo_efi_canonical48(base+EXO_EFI_TRAP_BYTES-1);
}
static inline int exo_efi_trap_slots(uint64_t base,uint64_t slots[EXO_EFI_BS_SLOTS])
{
    if(!slots||!exo_efi_trap_range(base))return -1;
    for(unsigned i=0;i<EXO_EFI_BS_SLOTS;i++)
        slots[i]=i==EXO_EFI_BS_RESERVED?0:base+i*EXO_EFI_TRAP_STRIDE;
    return 0;
}
static inline uint64_t exo_efi_trap_le64(const unsigned char *p)
{
    uint64_t v=0;
    for(unsigned i=0;i<8;i++)v|=(uint64_t)p[i]<<(8*i);
    return v;
}
/* Explicit subset with known arities. Unsupported services return
 * EFI_UNSUPPORTED without calling the backend. Non-status-returning
 * services are not emulated; caller must not advertise this as UEFI. */
static inline unsigned exo_efi_trap_arity(unsigned slot)
{
    switch(slot){
    case EXO_EFI_BS_ALLOCATE_PAGES:
    case EXO_EFI_BS_EXIT:return 4;
    case EXO_EFI_BS_FREE_PAGES:return 2;
    case EXO_EFI_BS_GET_MEMORY_MAP:
    case EXO_EFI_BS_LOCATE_HANDLE:
    case EXO_EFI_BS_LOCATE_HANDLE_BUFFER:return 5;
    case EXO_EFI_BS_ALLOCATE_POOL:return 3;
    case EXO_EFI_BS_FREE_POOL:return 1;
    case EXO_EFI_BS_HANDLE_PROTOCOL:return 3;
    case EXO_EFI_BS_LOCATE_PROTOCOL:return 3;
    case EXO_EFI_BS_EXIT_BOOT_SERVICES:return 2;
    case EXO_EFI_BS_CALCULATE_CRC32:
    case EXO_EFI_BS_COPY_MEM:
    case EXO_EFI_BS_SET_MEM:return 3;
    default:return 0;
    }
}
/* 1 = handled call (including EFI error); 0 = not a trap;
 * -1 = malformed trap entry, registers and service state unchanged.
 * Microsoft x64 ABI: RCX/RDX/R8/R9, fifth argument at RSP+40;
 * simulate RET after the handler. No register clobbers beyond RAX/RSP/RIP. */
static inline int exo_efi_amd64_call(uint64_t base,const struct exo_gmem *ram,
    struct exo_efi_amd64_regs *r,exo_efi_trap_dispatch dispatch,void *ctx)
{
    if(!r||!dispatch||!exo_efi_trap_range(base))return -1;
    if(r->rip<base||r->rip-base>=EXO_EFI_TRAP_BYTES)return 0;
    uint64_t off=r->rip-base;
    unsigned slot=(unsigned)(off/EXO_EFI_TRAP_STRIDE);
    if(off%EXO_EFI_TRAP_STRIDE||slot==EXO_EFI_BS_RESERVED||
       r->rsp%16!=8||r->rsp>UINT64_MAX-48||
       !exo_efi_canonical48(r->rsp)||!exo_efi_canonical48(r->rsp+47))return -1;
    unsigned char word[8];
    if(exo_gmem_read(ram,r->rsp,word,8))return -1;
    uint64_t ret=exo_efi_trap_le64(word);
    if(!ret||!exo_efi_canonical48(ret)||
       (ret>=base&&ret-base<EXO_EFI_TRAP_BYTES))return -1;
    unsigned n=exo_efi_trap_arity(slot);
    uint64_t a[5]={0};
    if(n>0)a[0]=r->rcx;
    if(n>1)a[1]=r->rdx;
    if(n>2)a[2]=r->r8;
    if(n>3)a[3]=r->r9;
    if(n>4){
        if(exo_gmem_read(ram,r->rsp+40,word,8))return -1;
        a[4]=exo_efi_trap_le64(word);
    }
    uint64_t status=n?dispatch(ctx,slot,a):EXO_EFI_TRAP_UNSUPPORTED;
    r->rax=status;r->rsp+=8;r->rip=ret;return 1;
}
#endif
