/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ISO9660_H
#define EXO_ISO9660_H
#include "../core/block.h"
#include <string.h>
#define EXO_ISO_SECTOR 2048u
#define EXO_ISO_DESCRIPTOR_START 16u
#define EXO_ISO_DESCRIPTOR_LIMIT 64u
struct exo_iso_info {
    uint32_t volume_blocks;
    char volume_id[33];
    unsigned boot_record_present;
    uint32_t boot_catalog_lba;
};
static inline uint32_t exo_iso_le32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static inline uint32_t exo_iso_be32(const unsigned char *p)
{return (uint32_t)p[3]|((uint32_t)p[2]<<8)|((uint32_t)p[1]<<16)|((uint32_t)p[0]<<24);}
/* Read-only bounded descriptor inspection, not filesystem mounting or boot.
 * Caller supplies scratch storage suitable for backend alignment. Outputs
 * remain unchanged on failure. Reject inconsistent endian copies, unsupported
 * logical block geometry, missing terminator and malformed identifiers. */
static inline int exo_iso_inspect(const struct exo_block *b,void *scratch,size_t capacity,
    struct exo_iso_info *out)
{
    if(!exo_block_valid(b)||b->sector_size!=EXO_ISO_SECTOR||!b->readonly||
        !scratch||capacity<EXO_ISO_SECTOR||!out)return EXO_BLK_INVALID;
    unsigned char *p=scratch;
    struct exo_iso_info next={0};
    int primary=0;
    for(unsigned i=0;i<EXO_ISO_DESCRIPTOR_LIMIT;i++){
        uint64_t lba=EXO_ISO_DESCRIPTOR_START+i;
        int rc=exo_block_read(b,lba,1,p,capacity);
        if(rc)return rc;
        if(memcmp(p+1,"CD001",5)||p[6]!=1)return EXO_BLK_INVALID;
        if(primary && lba>=next.volume_blocks)return EXO_BLK_INVALID;
        if(p[0]==255){
            if(!primary)return EXO_BLK_INVALID;
            *out=next;return EXO_BLK_OK;
        }
        if(p[0]==0){
            static const char sys[]="EL TORITO SPECIFICATION";
            if(!memcmp(p+7,sys,sizeof sys-1)){
                int pad_ok=1;
                for(size_t j=sizeof sys-1;j<32;j++)
                    if(p[7+j] && p[7+j]!=' ')pad_ok=0;
                if(pad_ok){
                    if(next.boot_record_present)return EXO_BLK_UNSUPPORTED;
                    next.boot_record_present=1;
                    next.boot_catalog_lba=exo_iso_le32(p+71);
                }
            }
        }else if(p[0]==1){
            uint32_t blocks=exo_iso_le32(p+80);
            if(primary||blocks!=exo_iso_be32(p+84)||blocks<=lba||
                blocks>b->sectors||p[128]!=0||p[129]!=8||p[130]!=8||p[131]!=0)
                return EXO_BLK_INVALID;
            next.volume_blocks=blocks;primary=1;
            for(unsigned j=0;j<32;j++){
                unsigned char c=p[40+j];
                next.volume_id[j]=(c>=32&&c<=126)?(char)c:'?';
            }
            size_t n=32;while(n&&next.volume_id[n-1]==' ')next.volume_id[--n]=0;
        }else if(p[0]!=2 && p[0]!=3)return EXO_BLK_UNSUPPORTED;
    }
    return EXO_BLK_UNSUPPORTED;
}
#endif
