/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FAT_BOOT_H
#define EXO_FAT_BOOT_H
#include "el_torito.h"
#define EXO_FAT_DIR_LIMIT 65536u
#define EXO_FAT_FILE_LIMIT (64u*1024u*1024u)
struct exo_fat {
    const struct exo_block *disk;
    unsigned char *scratch;
    uint32_t total,fat,root,data,clusters,root_cluster,root_sectors;
    unsigned spc,bits;
};
struct exo_fat_entry {uint32_t cluster,size;unsigned attr;};
/* Read-only FAT12/16/32 short-name boot path. No LFN, mutation or mount
 * state. Caller owns immutable source, separate aligned sector scratch
 * (also disjoint from any nested backend scratch) and output buffer. */
static inline int exo_fat_open(struct exo_fat *f,const struct exo_block *b,
    void *scratch,size_t capacity)
{
    if(!f||!exo_block_valid(b)||!b->readonly||b->sector_size!=512||!scratch||capacity<512)return -1;
    if(exo_block_read(b,0,1,scratch,capacity))return -1;
    const unsigned char *p=scratch;
    if((p[0]!=0xeb&&p[0]!=0xe9)||p[510]!=0x55||p[511]!=0xaa||exo_et_le16(p+11)!=512)return -1;
    unsigned spc=p[13],res=exo_et_le16(p+14),nf=p[16],roots=exo_et_le16(p+17);
    uint32_t t16=exo_et_le16(p+19),t32=exo_iso_le32(p+32),f16=exo_et_le16(p+22);
    uint32_t fs=f16?f16:exo_iso_le32(p+36),total=t16?t16:t32;
    if(!spc||spc>128||(spc&(spc-1))||!res||!nf||nf>2||!fs||
       (!!t16==!!t32)||total>b->sectors)return -1;
    uint64_t root=res+(uint64_t)nf*fs,rs=((uint64_t)roots*32+511)/512,data=root+rs;
    if(data>=total)return -1;
    uint32_t clusters=(uint32_t)((total-data)/spc);
    unsigned bits=clusters<4085?12:clusters<65525?16:32;
    uint32_t rc=bits==32?exo_iso_le32(p+44):0;
    uint64_t need=((uint64_t)(clusters+2)*bits+7)/8;
    if(!clusters||clusters>0x0fffffed||need>(uint64_t)fs*512||
       (bits==32&&(f16||roots||rc<2||rc>clusters+1||exo_et_le16(p+40)&0x80||exo_et_le16(p+42)))||
       (bits!=32&&(!f16||!roots||roots%16)))return -1;
    *f=(struct exo_fat){b,scratch,total,res,(uint32_t)root,(uint32_t)data,clusters,rc,(uint32_t)rs,spc,bits};
    return 0;
}
static inline int exo_fat_cluster(const struct exo_fat *f,uint32_t c)
{
    uint32_t limit=f->bits==12?0xff0u:f->bits==16?0xfff0u:0x0ffffff0u;
    return c>=2&&c<=f->clusters+1&&c<limit;
}
/* Return 1 for EOC, 0 for a valid next cluster, -1 otherwise. */
static inline int exo_fat_next(const struct exo_fat *f,uint32_t c,uint32_t *next)
{
    if(!exo_fat_cluster(f,c))return -1;
    uint64_t off=f->bits==12?c+c/2:(uint64_t)c*(f->bits/8);
    unsigned n=f->bits==32?4:2,idx=(unsigned)(off%512);
    uint32_t x=0;
    if(exo_block_read(f->disk,f->fat+off/512,1,f->scratch,512))return -1;
    for(unsigned i=0;i<n;i++){
        if(idx==512){if(exo_block_read(f->disk,f->fat+off/512+1,1,f->scratch,512))return -1;idx=0;}
        x|=(uint32_t)f->scratch[idx++]<<(8*i);
    }
    if(f->bits==12)x=(c&1)?x>>4:x&0xfff;
    else if(f->bits==32)x&=0x0fffffff;
    uint32_t eoc=f->bits==12?0xff8:f->bits==16?0xfff8:0x0ffffff8;
    if(x>=eoc)return 1;
    if(!exo_fat_cluster(f,x)||x==c)return -1;
    *next=x;return 0;
}
static inline uint64_t exo_fat_lba(const struct exo_fat *f,uint32_t c)
{return f->data+(uint64_t)(c-2)*f->spc;}
/* Scan bounded directory sectors, reject duplicate matching names. */
static inline int exo_fat_find(const struct exo_fat *f,uint32_t cluster,
    const char name[11],struct exo_fat_entry *out)
{
    if(!f||!name||!out)return -1;
    int fixed=!cluster&&f->bits!=32;
    uint32_t c=cluster?cluster:f->root_cluster;
    unsigned limit=fixed?f->root_sectors:f->spc;
    struct exo_fat_entry q={0};unsigned found=0,visited=0;
    for(;;){
        if(!fixed&&!exo_fat_cluster(f,c))return -1;
        uint64_t lba=fixed?f->root:exo_fat_lba(f,c);
        for(unsigned j=0;j<limit;j++){
            if(visited++>=EXO_FAT_DIR_LIMIT||exo_block_read(f->disk,lba+j,1,f->scratch,512))return -1;
            for(unsigned k=0;k<512;k+=32){
                const unsigned char *p=f->scratch+k;
                if(!p[0])goto done;
                if(p[0]==0xe5||(p[11]&8)||p[11]==0x0f||memcmp(p,name,11))continue;
                if(found++||p[11]&0xc0)return -1;
                q.cluster=exo_et_le16(p+26);
                if(f->bits==32)q.cluster|=(uint32_t)exo_et_le16(p+20)<<16;
                q.size=exo_iso_le32(p+28);q.attr=p[11];
                if(!exo_fat_cluster(f,q.cluster))return -1;
            }
        }
        if(fixed)break;
        uint32_t next;int rc=exo_fat_next(f,c,&next);
        if(rc<0)return -1;
        if(rc>0)break;
        c=next;
    }
done:
    if(found!=1)return -1;
    *out=q;return 0;
}
static inline int exo_fat_boot_entry(const struct exo_fat *f,int arm64,struct exo_fat_entry *out)
{
    struct exo_fat_entry a,b,c;
    if(exo_fat_find(f,0,"EFI        ",&a)||!(a.attr&16)||
       exo_fat_find(f,a.cluster,"BOOT       ",&b)||!(b.attr&16)||
       exo_fat_find(f,b.cluster,arm64?"BOOTAA64EFI":"BOOTX64 EFI",&c)||
       (c.attr&16)||!c.size||c.size>EXO_FAT_FILE_LIMIT||!out)return -1;
    *out=c;return 0;
}
/* Exact chain length required. Cycles cannot reach EOC at expected end.
 * Failure can leave partial bytes; used remains zero. */
static inline int exo_fat_read_file(const struct exo_fat *f,const struct exo_fat_entry *e,
    void *out,size_t capacity,size_t *used)
{
    if(!used)return -1;
    *used=0;
    if(!f||!e||!out||(e->attr&24)||!e->size||e->size>EXO_FAT_FILE_LIMIT||e->size>capacity)return -1;
    size_t left=e->size;unsigned char *p=out;uint32_t c=e->cluster;
    while(left){
        if(!exo_fat_cluster(f,c))return -1;
        uint64_t lba=exo_fat_lba(f,c);
        for(unsigned i=0;i<f->spc&&left;i++){
            if(exo_block_read(f->disk,lba+i,1,f->scratch,512))return -1;
            size_t n=left<512?left:512;memcpy(p,f->scratch,n);p+=n;left-=n;
        }
        uint32_t next;int rc=exo_fat_next(f,c,&next);
        if(!left){if(rc!=1)return -1;break;}
        if(rc)return -1;
        c=next;
    }
    *used=e->size;return 0;
}
#endif
