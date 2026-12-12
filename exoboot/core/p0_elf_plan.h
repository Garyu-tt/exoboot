/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_ELF_PLAN_H
#define EXOBOOT_P0_ELF_PLAN_H
#include "p0_reservation_layout.h"
#include "p0_return_record.h"
/* Narrow offline reader for the two-segment, file-backed AArch64
 * diagnostic ET_EXEC. No dynamic linking, relocation or physical writes. */
struct exo_p0_elf_segment {
    struct exo_p0_span mapped;
    uint64_t offset, bytes;
    unsigned flags;
};
struct exo_p0_elf_plan {
    uint64_t entry;
    struct exo_p0_elf_segment segment[2];
};
static inline int exo_p0_elf_plan(const uint8_t *b,size_t n,
    struct exo_p0_span window,uint64_t granule,struct exo_p0_elf_plan *out)
{
    if(!b||!out||n<64||granule<4096||(granule&(granule-1))||
       !window.length||window.length>UINT64_MAX-window.base||
       (window.base&(granule-1))||(window.length&(granule-1)))return 0;
    if(b[0]!=0x7f||b[1]!='E'||b[2]!='L'||b[3]!='F'||
       b[4]!=2||b[5]!=1||b[6]!=1||b[7]!=0||
       exo_p0_return_read32(b+16)!=0x00b70002u||
       exo_p0_return_read32(b+20)!=1||exo_p0_return_read32(b+48)||
       exo_p0_return_read32(b+52)!=0x00380040u||
       b[56]!=2||b[57])return 0;
    uint64_t ph=exo_p0_return_read64(b+32);
    if(ph<64||ph>n||n-ph<112)return 0;
    struct exo_p0_elf_plan v={0};
    v.entry=exo_p0_return_read64(b+24);
    for(unsigned i=0;i<2;i++){
        const uint8_t *p=b+(size_t)ph+56*i;
        unsigned flags=exo_p0_return_read32(p+4);
        uint64_t off=exo_p0_return_read64(p+8),va=exo_p0_return_read64(p+16);
        uint64_t bytes=exo_p0_return_read64(p+32),align=exo_p0_return_read64(p+48);
        if(exo_p0_return_read32(p)!=1||flags!=(i?4u:5u)||
           va!=exo_p0_return_read64(p+24)||!bytes||
           bytes!=exo_p0_return_read64(p+40)||
           off<ph+112||off>n||bytes>n-off||
           align<granule||(align&(align-1))||
           (off&(align-1))||(va&(align-1))||
           bytes>UINT64_MAX-(granule-1))return 0;
        uint64_t rounded=(bytes+granule-1)&~(granule-1);
        if(va<window.base||va>window.base+window.length||
           rounded>window.base+window.length-va)return 0;
        if(i&&(va<v.segment[0].mapped.base+v.segment[0].mapped.length||
              off<v.segment[0].offset+v.segment[0].bytes))return 0;
        v.segment[i]=(struct exo_p0_elf_segment){{va,rounded},off,bytes,flags};
    }
    if(v.entry!=v.segment[0].mapped.base||v.segment[0].bytes<4||
       (v.entry&3))return 0;
    *out=v;return 1;
}
/* Stage into caller-owned ordinary writable bytes, never an executable
 * mapping. Source and destination must be disjoint; no output bytes are
 * modified unless the complete file and capacity have passed validation.
 * The caller must keep source stable and own the destination exclusively. */
static inline int exo_p0_elf_stage(const uint8_t *b,size_t n,
    struct exo_p0_span window,uint64_t granule,uint8_t *dst,size_t capacity)
{
    struct exo_p0_elf_plan p;
    if(!dst||window.length>capacity||!exo_p0_elf_plan(b,n,window,granule,&p))return 0;
    uintptr_t src=(uintptr_t)b,d=(uintptr_t)dst;
    if(n>UINTPTR_MAX-src||window.length>UINTPTR_MAX-d||
       (src<d+window.length&&d<src+n))return 0;
    for(size_t i=0;i<(size_t)window.length;i++)dst[i]=0;
    for(unsigned j=0;j<2;j++){
        size_t at=(size_t)(p.segment[j].mapped.base-window.base);
        size_t off=(size_t)p.segment[j].offset;
        for(size_t i=0;i<(size_t)p.segment[j].bytes;i++)dst[at+i]=b[off+i];
    }
    return 1;
}
#endif
