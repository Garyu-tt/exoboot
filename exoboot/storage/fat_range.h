/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FAT_RANGE_H
#define EXO_FAT_RANGE_H
#include "fat_boot.h"
/* Validate the complete chain before exposing a regular file. Immutable
 * source required throughout the handle lifetime. No allocation. */
static inline int exo_fat_validate_file(const struct exo_fat *f,const struct exo_fat_entry *e)
{
    if(!f||!e||(e->attr&24)||!e->size||e->size>EXO_FAT_FILE_LIMIT)return -1;
    uint32_t c=e->cluster;
    uint64_t bytes=(uint64_t)f->spc*512;
    uint32_t count=(uint32_t)((e->size+bytes-1)/bytes);
    if(!count||count>f->clusters)return -1;
    for(uint32_t i=0;i<count;i++){
        uint32_t next;int rc=exo_fat_next(f,c,&next);
        if(i+1==count)return rc==1?0:-1;
        if(rc)return -1;
        c=next;
    }
    return -1;
}
/* Bounded partial read from a previously validated immutable chain.
 * Caller owns nonaliasing output. A failure may leave partial bytes. */
static inline int exo_fat_read_range(const struct exo_fat *f,const struct exo_fat_entry *e,
    uint64_t offset,void *out,size_t n)
{
    if(!f||!e||(e->attr&24)||e->size>EXO_FAT_FILE_LIMIT||offset>e->size||
       n>e->size-offset||(!out&&n))return -1;
    if(!n)return 0;
    uint32_t c=e->cluster;
    uint64_t cluster_bytes=(uint64_t)f->spc*512;
    for(uint64_t i=0;i<offset/cluster_bytes;i++){
        uint32_t next;if(exo_fat_next(f,c,&next))return -1;c=next;
    }
    size_t within=(size_t)(offset%cluster_bytes);
    unsigned char *p=out;
    while(n){
        if(!exo_fat_cluster(f,c))return -1;
        uint64_t lba=exo_fat_lba(f,c)+within/512;
        size_t start=within%512,take=512-start;if(take>n)take=n;
        if(exo_block_read(f->disk,lba,1,f->scratch,512))return -1;
        memcpy(p,f->scratch+start,take);p+=take;n-=take;within+=take;
        if(n&&within==cluster_bytes){
            uint32_t next;if(exo_fat_next(f,c,&next))return -1;c=next;within=0;
        }
    }
    return 0;
}
#endif
