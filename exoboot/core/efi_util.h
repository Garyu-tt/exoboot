/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_UTIL_H
#define EXO_EFI_UTIL_H
#include "efi_memory_call.h"
#include "efi_tables.h"
#define EXO_EFI_UTIL_MAX (16u*1024u*1024u)
/* Bounded boot-time utility calls. Validate complete spans before
 * writes, use host scratch only; CopyMem supports overlapping ranges.
 * EFI CopyMem/SetMem are void: a rejected invocation is reported to
 * the diagnostic runtime as an error in RAX, not a UEFI status contract. */
static inline uint64_t exo_efi_util_dispatch(struct exo_efi_memory_call *c,
    unsigned slot,const uint64_t a[5])
{
    if(!c||!c->memory||c->memory->exited||!a)return EXO_EFI_UNSUPPORTED;
    unsigned char buf[512];
    if(slot==EXO_EFI_BS_CALCULATE_CRC32){
        if(!a[1]||a[1]>EXO_EFI_UTIL_MAX||
           exo_efi_call_span(c,a[0],(size_t)a[1],1,EXO_GMEM_READ)||
           exo_efi_call_span(c,a[2],4,4,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
        uint32_t crc=UINT32_MAX;
        for(size_t off=0;off<a[1];){
            size_t n=(size_t)a[1]-off;if(n>sizeof buf)n=sizeof buf;
            if(exo_gmem_read(c->ram,a[0]+off,buf,n))return EXO_EFI_INVALID;
            for(size_t i=0;i<n;i++){
                crc^=buf[i];
                for(unsigned j=0;j<8;j++)crc=(crc>>1)^(0xedb88320u&(0u-(crc&1u)));
            }
            off+=n;
        }
        return exo_efi_call_put(c,a[2],~crc,4)?EXO_EFI_INVALID:0;
    }
    if(slot!=EXO_EFI_BS_COPY_MEM&&slot!=EXO_EFI_BS_SET_MEM)return EXO_EFI_UNSUPPORTED;
    unsigned copy=slot==EXO_EFI_BS_COPY_MEM;
    uint64_t length=copy?a[2]:a[1];
    if(length>EXO_EFI_UTIL_MAX||(!copy&&a[2]>255))return EXO_EFI_INVALID;
    if(!length)return 0;
    size_t size=(size_t)length;
    if(exo_efi_call_span(c,a[0],size,1,EXO_GMEM_WRITE)||
       (copy&&exo_efi_call_span(c,a[1],size,1,EXO_GMEM_READ)))return EXO_EFI_INVALID;
    if(!copy)memset(buf,(unsigned char)a[2],sizeof buf);
    unsigned backward=copy&&a[0]>a[1]&&a[0]-a[1]<length;
    for(size_t done=0;done<size;){
        size_t n=size-done;if(n>sizeof buf)n=sizeof buf;
        size_t off=backward?size-done-n:done;
        if((copy&&exo_gmem_read(c->ram,a[1]+off,buf,n))||
           exo_gmem_write(c->ram,a[0]+off,buf,n))return EXO_EFI_INVALID;
        done+=n;
    }
    return 0;
}
#endif
