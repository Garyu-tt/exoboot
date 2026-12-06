/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_IMAGE_H
#define EXO_EFI_IMAGE_H
#include "el_torito.h"
/* Read-only 512-byte view of a selected El Torito EFI FAT boot image.
 * Caller owns immutable ISO and exclusive aligned 2048-byte scratch.
 * This checks BPB geometry, not FAT consistency, signatures or bootability.
 * Output buffers must not alias scratch. */
struct exo_efi_image {
    const struct exo_block *iso;
    unsigned char *scratch;
    uint64_t base,sectors;
};
static inline int exo_efi_image_read(void *ctx,uint64_t off,void *buf,size_t n)
{
    struct exo_efi_image *v=ctx;
    if(!v||!buf||!n||off%512||n%512||off/512>=v->sectors||
       n/512>v->sectors-off/512)return -1;
    unsigned char *p=buf;
    while(n){
        uint64_t pos=off/512;
        size_t within=(size_t)(pos%4)*512;
        size_t take=2048-within;if(take>n)take=n;
        if(exo_block_read(v->iso,v->base+pos/4,1,v->scratch,2048))return -1;
        memcpy(p,v->scratch+within,take);off+=take;p+=take;n-=take;
    }
    return 0;
}
static const struct exo_block_ops exo_efi_image_ops={exo_efi_image_read,0,0};
/* Attach by catalog index, revalidating ISO/catalog rather than trusting
 * a caller-provided extent. EFI load count 0/1 is not an image length;
 * otherwise conservatively constrain the BPB extent to the count. */
static inline int exo_efi_image_attach(struct exo_efi_image *v,struct exo_block *out,
    const struct exo_block *iso,unsigned index,void *scratch,size_t capacity)
{
    if(!v||!out||out==iso||!scratch||capacity<2048)return EXO_BLK_INVALID;
    struct exo_iso_info info;struct exo_et_catalog catalog;
    int rc=exo_iso_inspect(iso,scratch,capacity,&info);if(rc)return rc;
    rc=exo_et_inspect(iso,scratch,capacity,&catalog);if(rc)return rc;
    if(index>=catalog.count)return EXO_BLK_RANGE;
    const struct exo_et_entry *e=&catalog.entries[index];
    if(e->platform!=EXO_ET_EFI||e->media)return EXO_BLK_UNSUPPORTED;
    rc=exo_block_read(iso,e->image_lba,1,scratch,capacity);if(rc)return rc;
    const unsigned char *p=scratch;
    if((p[0]!=0xeb&&p[0]!=0xe9)||p[510]!=0x55||p[511]!=0xaa||
       exo_et_le16(p+11)!=512)return EXO_BLK_UNSUPPORTED;
    unsigned spc=p[13],reserved=exo_et_le16(p+14),fats=p[16];
    unsigned roots=exo_et_le16(p+17);
    uint32_t small=exo_et_le16(p+19),large=exo_iso_le32(p+32);
    uint32_t fat16=exo_et_le16(p+22),fat32=exo_iso_le32(p+36);
    if(!spc||spc>128||(spc&(spc-1))||!reserved||!fats||fats>2||
       (!!small==!!large))return EXO_BLK_INVALID;
    uint64_t total=small?small:large,fat=fat16?fat16:fat32;
    if(!fat||(!fat16&&roots)||(fat16&&!roots))return EXO_BLK_INVALID;
    uint64_t overhead=reserved+(uint64_t)fats*fat+((uint64_t)roots*32+511)/512;
    if(overhead>=total||total>(uint64_t)(info.volume_blocks-e->image_lba)*4||
       (e->load_sectors>1&&total>e->load_sectors))return EXO_BLK_RANGE;
    /* Avoid treating a too-small data region as an ordinary FAT volume. */
    uint64_t clusters=(total-overhead)/spc;
    if(!clusters||(!fat16&&clusters<65525)||(fat16&&clusters>=65525))return EXO_BLK_INVALID;
    uint64_t entries=clusters+2;
    uint64_t needed=clusters<4085?(entries*3+1)/2:clusters<65525?entries*2:entries*4;
    if(needed>fat*512)return EXO_BLK_INVALID;
    *v=(struct exo_efi_image){iso,scratch,e->image_lba,total};
    *out=(struct exo_block){&exo_efi_image_ops,v,total,512,1};
    return EXO_BLK_OK;
}
#endif
