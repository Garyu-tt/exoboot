/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EL_TORITO_H
#define EXO_EL_TORITO_H
#include "iso9660.h"
#define EXO_ET_MAX_ENTRIES 62u
#define EXO_ET_BIOS 0u
#define EXO_ET_EFI 0xefu
struct exo_et_entry {
    uint32_t image_lba;
    uint16_t load_sectors,load_segment;
    uint8_t platform,media;
};
struct exo_et_catalog {
    unsigned count;
    struct exo_et_entry entries[EXO_ET_MAX_ENTRIES];
};
static inline uint16_t exo_et_le16(const unsigned char *p)
{return (uint16_t)((unsigned)p[0]|((unsigned)p[1]<<8));}
static inline int exo_et_zero(const unsigned char *p)
{for(unsigned i=0;i<32;i++)if(p[i])return 0;return 1;}
/* Only no-emulation boot entries are exposed. EFI counts 0/1 may not
 * describe the full embedded image; preserve the raw field and do not infer
 * an image extent. Caller must validate the embedded filesystem separately. */
static inline int exo_et_add(struct exo_et_catalog *c,const unsigned char *p,
    uint8_t platform,uint32_t volume)
{
    if(p[0]!=0x88 && p[0]!=0)return EXO_BLK_INVALID;
    if(p[0]==0)return EXO_BLK_OK;
    if(p[1]!=0 || (platform!=EXO_ET_BIOS && platform!=EXO_ET_EFI))
        return EXO_BLK_OK;
    uint32_t lba=exo_iso_le32(p+8);
    uint16_t sectors=exo_et_le16(p+6);
    if(!lba || lba>=volume || (platform==EXO_ET_BIOS && !sectors) ||
        (uint64_t)sectors*512u>(uint64_t)(volume-lba)*2048u ||
        c->count>=EXO_ET_MAX_ENTRIES)return EXO_BLK_INVALID;
    c->entries[c->count++]=(struct exo_et_entry){lba,sectors,exo_et_le16(p+2),platform,p[1]};
    return EXO_BLK_OK;
}
/* R03 supports catalogs contained within one 2048-byte sector, without
 * selection-criteria extension records. Larger/extended catalogs fail
 * explicitly instead of claiming completeness. Scratch and output must not
 * overlap. All output is committed only on successful validation. */
static inline int exo_et_inspect(const struct exo_block *b,void *scratch,
    size_t capacity,struct exo_et_catalog *out)
{
    if(!out)return EXO_BLK_INVALID;
    struct exo_iso_info iso;
    int rc=exo_iso_inspect(b,scratch,capacity,&iso);
    if(rc)return rc;
    if(!iso.boot_record_present)return EXO_BLK_UNSUPPORTED;
    if(!iso.boot_catalog_lba || iso.boot_catalog_lba>=iso.volume_blocks)
        return EXO_BLK_INVALID;
    rc=exo_block_read(b,iso.boot_catalog_lba,1,scratch,capacity);
    if(rc)return rc;
    const unsigned char *p=scratch;
    unsigned checksum=0;
    for(unsigned i=0;i<32;i+=2)checksum+=exo_et_le16(p+i);
    if(p[0]!=1 || p[30]!=0x55 || p[31]!=0xaa || (checksum&0xffff))
        return EXO_BLK_INVALID;
    struct exo_et_catalog next={0};
    rc=exo_et_add(&next,p+32,p[1],iso.volume_blocks);
    if(rc)return rc;
    unsigned i=2;
    if(exo_et_zero(p+i*32)){
        for(;i<64;i++)if(!exo_et_zero(p+i*32))return EXO_BLK_UNSUPPORTED;
        *out=next;return EXO_BLK_OK;
    }
    while(i<64){
        const unsigned char *h=p+i*32;
        if(h[0]!=0x90 && h[0]!=0x91)return EXO_BLK_UNSUPPORTED;
        unsigned final=h[0]==0x91, count=exo_et_le16(h+2);
        uint8_t platform=h[1];
        ++i;
        if(!count || count>64-i)return EXO_BLK_UNSUPPORTED;
        for(unsigned j=0;j<count;j++,i++){
            const unsigned char *entry=p+i*32;
            if(entry[0]==0x44)return EXO_BLK_UNSUPPORTED;
            /* Nonzero selection criteria are not evaluated in this revision. */
            for(unsigned k=12;k<32;k++)if(entry[k])return EXO_BLK_UNSUPPORTED;
            rc=exo_et_add(&next,entry,platform,iso.volume_blocks);
            if(rc)return rc;
        }
        if(final){
            for(;i<64;i++)if(!exo_et_zero(p+i*32))return EXO_BLK_UNSUPPORTED;
            *out=next;return EXO_BLK_OK;
        }
    }
    return EXO_BLK_UNSUPPORTED;
}
#endif
