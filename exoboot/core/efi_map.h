/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_MAP_H
#define EXO_EFI_MAP_H
#include "efi_pe.h"
/* Stage a validated PE32+ application in caller-owned, nonaliasing
 * memory. This is not guest execution or an executable host mapping.
 * Supports only preferred-base loading and DIR64 base relocations.
 * On failure the staging buffer may contain partial data; discard it. */
static inline void exo_pe_put64(unsigned char *p,uint64_t v)
{for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(v>>(8*i));}
static inline int exo_efi_map_policy(const void *file,size_t n,unsigned machine,
    uint64_t base,void *staging,size_t capacity,uint64_t *entry,unsigned trusted_pic)
{
    struct exo_efi_pe_info q;
    if(!staging||!entry||base%4096||exo_efi_pe_inspect(file,n,machine,&q)||
       q.image_size>capacity||base>UINT64_MAX-q.image_size)return -1;
    const unsigned char *p=file;
    unsigned char *dst=staging;
    uint32_t pe=exo_pe_u32(p+60);
    const unsigned char *coff=p+pe+4,*o=coff+20,*s=o+exo_pe_u16(coff+16);
    unsigned dirs=exo_pe_u32(o+108);
    /* GNU PE linkers emit an empty import descriptor even with no imports.
     * Accept only a bounded, wholly file-backed, all-zero directory.
     * Actual imports, bound/delay imports, IAT and TLS remain unsupported. */
    if((dirs>9&&(exo_pe_u32(o+184)||exo_pe_u32(o+188)))||
       (dirs>11&&(exo_pe_u32(o+200)||exo_pe_u32(o+204)))||
       (dirs>12&&(exo_pe_u32(o+208)||exo_pe_u32(o+212)))||
       (dirs>13&&(exo_pe_u32(o+216)||exo_pe_u32(o+220))))return -1;
    uint32_t imp=dirs>1?exo_pe_u32(o+120):0,is=dirs>1?exo_pe_u32(o+124):0;
    if(imp||is){
        if(!imp||is<20||is>4096)return -1;
        unsigned empty=0;
        for(unsigned i=0;i<q.sections;i++){
            const unsigned char *a=s+40*i;
            uint32_t va=exo_pe_u32(a+12),raw=exo_pe_u32(a+16);
            if(imp>=va&&imp-va<=raw&&is<=raw-(imp-va)){
                const unsigned char *z=p+exo_pe_u32(a+20)+(imp-va);
                for(uint32_t j=0;j<is;j++)if(z[j])return -1;
                empty=1;break;
            }
        }
        if(!empty)return -1;
    }
    uint32_t rel=dirs>5?exo_pe_u32(o+152):0,rs=dirs>5?exo_pe_u32(o+156):0;
    if(!!rel!=!!rs||rs>q.image_size||rel>q.image_size-rs)return -1;
    if(trusted_pic>1)return -1;
    /* Explicit caller assertion of trusted position-independent code.
     * Restricted to zero-base AMD64 EFI with absent relocation directory
     * and no RELOCS_STRIPPED flag. Never infer PIC from an MZ signature. */
    unsigned pic=trusted_pic&&machine==EXO_PE_X64&&!q.preferred_base&&!rs&&
        !(exo_pe_u16(coff+18)&1);
    if(base!=q.preferred_base&&(!rs||(exo_pe_u16(coff+18)&1))&&!pic)return -1;
    memset(dst,0,q.image_size);memcpy(dst,p,q.header_size);
    for(unsigned i=0;i<q.sections;i++){
        const unsigned char *a=s+40*i;
        uint32_t va=exo_pe_u32(a+12),raw=exo_pe_u32(a+16);
        if(raw)memcpy(dst+va,p+exo_pe_u32(a+20),raw);
    }
    if(base!=q.preferred_base&&!pic){
        /* Relocation directory must be entirely file-backed in a section. */
        unsigned backed=0;
        for(unsigned i=0;i<q.sections;i++){
            const unsigned char *a=s+40*i;
            uint32_t va=exo_pe_u32(a+12),raw=exo_pe_u32(a+16);
            if(rel>=va&&rel-va<=raw&&rs<=raw-(rel-va))backed=1;
        }
        if(!backed||rel<q.header_size)return -1;
        uint32_t off=0,last_page=0;unsigned blocks=0;
        while(off<rs){
            if(rs-off<8)return -1;
            const unsigned char *b=dst+rel+off;
            uint32_t page=exo_pe_u32(b),size=exo_pe_u32(b+4);
            if(page%4096||page>=q.image_size||(blocks&&page<=last_page)||
               size<8||size%4||size>rs-off||size>8200)return -1;
            last_page=page;blocks++;
            unsigned char seen[512]={0};
            for(uint32_t i=8;i<size;i+=2){
                unsigned e=exo_pe_u16(b+i),type=e>>12,disp=e&4095;
                if(!type)continue;
                if(type!=10||disp>4088)return -1;
                uint32_t at=page+disp;
                if(at<q.header_size||at>q.image_size-8||
                   exo_pe_overlap(at,8,rel,rs))return -1;
                unsigned target=0;
                for(unsigned j=0;j<q.sections;j++){
                    const unsigned char *a=s+40*j;
                    uint32_t va=exo_pe_u32(a+12),raw=exo_pe_u32(a+16),vs=exo_pe_u32(a+8);
                    uint32_t span=raw>vs?raw:vs;
                    if(at>=va&&at-va<=span&&span-(at-va)>=8)target=1;
                }
                if(!target)return -1;
                for(unsigned j=disp;j<disp+8;j++){
                    if(seen[j/8]&(1u<<(j%8)))return -1;
                    seen[j/8]|=(unsigned char)(1u<<(j%8));
                }
                exo_pe_put64(dst+at,exo_pe_u64(dst+at)+(base-q.preferred_base));
            }
            off+=size;
        }
    }
    *entry=base+q.entry_rva;return 0;
}
static inline int exo_efi_map(const void *file,size_t n,unsigned machine,
    uint64_t base,void *staging,size_t capacity,uint64_t *entry)
{return exo_efi_map_policy(file,n,machine,base,staging,capacity,entry,0);}
#endif
