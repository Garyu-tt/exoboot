/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_PE_H
#define EXO_EFI_PE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define EXO_PE_X64 0x8664u
#define EXO_PE_ARM64 0xaa64u
#define EXO_PE_MAX_SECTIONS 96u
#define EXO_PE_MAX_IMAGE (256u*1024u*1024u)
struct exo_efi_pe_info {
    uint16_t machine,sections;
    uint32_t image_size,header_size,entry_rva;
    uint64_t preferred_base;
};
static inline uint16_t exo_pe_u16(const unsigned char *p)
{return (uint16_t)(p[0]|((unsigned)p[1]<<8));}
static inline uint32_t exo_pe_u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static inline uint64_t exo_pe_u64(const unsigned char *p)
{return exo_pe_u32(p)|((uint64_t)exo_pe_u32(p+4)<<32);}
static inline int exo_pe_pow2(uint32_t n){return n&&!(n&(n-1));}
static inline int exo_pe_overlap(uint32_t a,uint32_t n,uint32_t b,uint32_t m)
{return n&&m&&(a<=b?b-a<n:a-b<m);}
/* Metadata-only inspector of an in-memory untrusted EFI application file.
 * Conservative PE32+ subset; never executes, relocates or authenticates.
 * Output unchanged on rejection. No PE32, drivers or TE images. */
static inline int exo_efi_pe_inspect(const void *file,size_t n,unsigned machine,
    struct exo_efi_pe_info *out)
{
    const unsigned char *p=file;
    if(!p||!out||n<64||p[0]!='M'||p[1]!='Z'||
       (machine!=EXO_PE_X64&&machine!=EXO_PE_ARM64))return -1;
    uint32_t pe=exo_pe_u32(p+60);
    if(pe<64||pe>n||n-pe<24||memcmp(p+pe,"PE\0\0",4))return -1;
    const unsigned char *coff=p+pe+4;
    unsigned count=exo_pe_u16(coff+2),opt=exo_pe_u16(coff+16);
    if(exo_pe_u16(coff)!=machine||!count||count>EXO_PE_MAX_SECTIONS||
       !(exo_pe_u16(coff+18)&2)||opt<112||opt>n-pe-24)return -1;
    const unsigned char *o=coff+20;
    if(exo_pe_u16(o)!=0x20b||exo_pe_u16(o+68)!=10)return -1;
    uint32_t entry=exo_pe_u32(o+16),sa=exo_pe_u32(o+32),fa=exo_pe_u32(o+36);
    uint32_t image=exo_pe_u32(o+56),headers=exo_pe_u32(o+60),dirs=exo_pe_u32(o+108);
    uint64_t base=exo_pe_u64(o+24);
    size_t st=(size_t)pe+24+opt;
    if(dirs>16||dirs>(opt-112)/8||!exo_pe_pow2(sa)||!exo_pe_pow2(fa)||
       fa<512||fa>65536||sa<4096||sa<fa||!image||image>EXO_PE_MAX_IMAGE||
       image%sa||!headers||headers%fa||headers>image||headers>n||
       st>headers||count>(headers-st)/40||base%65536||
       base>UINT64_MAX-image||entry<headers||entry>=image)return -1;
    unsigned entry_ok=0;
    for(unsigned i=0;i<count;i++){
        const unsigned char *s=p+st+40*i;
        uint32_t vs=exo_pe_u32(s+8),va=exo_pe_u32(s+12);
        uint32_t raw=exo_pe_u32(s+16),pos=exo_pe_u32(s+20);
        uint32_t span=vs>raw?vs:raw;
        if(!span||va<headers||va%sa||va>=image||span>image-va||
           (raw&&(pos<headers||pos%fa||raw%fa||pos>n||raw>n-pos)))return -1;
        for(unsigned j=0;j<i;j++){
            const unsigned char *t=p+st+40*j;
            uint32_t tv=exo_pe_u32(t+8),tr=exo_pe_u32(t+16);
            if(exo_pe_overlap(va,span,exo_pe_u32(t+12),tv>tr?tv:tr)||
               exo_pe_overlap(pos,raw,exo_pe_u32(t+20),tr))return -1;
        }
        if(entry>=va&&entry-va<raw&&entry-va<vs&&
           (exo_pe_u32(s+36)&0x20000000u))entry_ok=1;
    }
    if(!entry_ok)return -1;
    *out=(struct exo_efi_pe_info){(uint16_t)machine,(uint16_t)count,image,headers,entry,base};
    return 0;
}
#endif
