/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_PARTITION_INSPECT_H
#define EXO_PARTITION_INSPECT_H
#include "../core/block.h"
#include <string.h>
enum exo_partition_kind { EXO_PART_NONE,EXO_PART_MBR,EXO_PART_GPT };
struct exo_partition_info { enum exo_partition_kind kind; unsigned entries; };
static inline uint32_t exo_pt_le32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static inline uint64_t exo_pt_le64(const unsigned char *p)
{return exo_pt_le32(p)|((uint64_t)exo_pt_le32(p+4)<<32);}
static inline uint32_t exo_pt_crc(uint32_t crc,const unsigned char *p,size_t n)
{
    while(n--){crc^=*p++;for(unsigned j=0;j<8;j++)
        crc=(crc>>1)^(UINT32_C(0xedb88320)&(0u-(crc&1u)));}
    return crc;
}
/* Primary partition table inspection, no writes, no filesystem parsing.
 * GPT subset: 512-byte logical sectors, 128-byte entries, <= 4096 slots.
 * Checks primary header/entry array CRC and bounds; no backup GPT
 * comparison, overlap detection, EBR traversal or full disk verification.
 * Caller owns exclusive, DMA-compatible scratch. */
static inline int exo_partition_inspect(const struct exo_block *b,void *scratch,
    size_t capacity,struct exo_partition_info *out)
{
    if(!exo_block_valid(b)||b->sector_size!=512||!b->readonly||
       !scratch||capacity<512||!out)return EXO_BLK_INVALID;
    unsigned char *p=scratch;
    struct exo_partition_info next={0};
    int rc=exo_block_read(b,0,1,p,capacity);
    if(rc)return rc;
    if(p[510]!=0x55||p[511]!=0xaa){*out=next;return 0;}
    unsigned protective=0;
    for(unsigned i=0;i<4;i++){
        const unsigned char *e=p+446+16*i;
        unsigned type=e[4];
        if(!type)continue;
        uint32_t first=exo_pt_le32(e+8),count=exo_pt_le32(e+12);
        if(type==0xee){if(first!=1||!count)return EXO_BLK_INVALID;protective++;continue;}
        if(!first||!count||first>=b->sectors||count>b->sectors-first)return EXO_BLK_INVALID;
        next.entries++;
    }
    if(!protective){next.kind=next.entries?EXO_PART_MBR:EXO_PART_NONE;*out=next;return 0;}
    if(protective!=1||next.entries)return EXO_BLK_UNSUPPORTED;
    rc=exo_block_read(b,1,1,p,capacity);if(rc)return rc;
    uint32_t size=exo_pt_le32(p+12),header_crc=exo_pt_le32(p+16);
    if(memcmp(p,"EFI PART",8)||exo_pt_le32(p+8)!=0x10000||
       size<92||size>512||exo_pt_le32(p+20)||exo_pt_le64(p+24)!=1)
        return EXO_BLK_INVALID;
    memset(p+16,0,4);
    if((exo_pt_crc(UINT32_MAX,p,size)^UINT32_MAX)!=header_crc)return EXO_BLK_INVALID;
    uint64_t backup=exo_pt_le64(p+32),first=exo_pt_le64(p+40),last=exo_pt_le64(p+48),
        table=exo_pt_le64(p+72);
    uint32_t count=exo_pt_le32(p+80),width=exo_pt_le32(p+84),expected=exo_pt_le32(p+88);
    if(width!=128||count>4096)return EXO_BLK_UNSUPPORTED;
    uint64_t sectors=((uint64_t)count*width+511)/512;
    if(!count||backup!=b->sectors-1||first<2||last<first||last>=backup||
       table<2||table>=first||sectors>first-table)return EXO_BLK_INVALID;
    uint32_t crc=UINT32_MAX;
    next.kind=EXO_PART_GPT;next.entries=0;
    for(uint32_t i=0;i<count;){
        rc=exo_block_read(b,table+i/4,1,p,capacity);if(rc)return rc;
        unsigned n=count-i<4?count-i:4;
        crc=exo_pt_crc(crc,p,n*128);
        for(unsigned j=0;j<n;j++,i++){
            const unsigned char *e=p+j*128;
            unsigned nonzero=0;for(unsigned k=0;k<16;k++)nonzero|=e[k];
            if(!nonzero)continue;
            uint64_t start=exo_pt_le64(e+32),end=exo_pt_le64(e+40);
            if(start<first||end<start||end>last)return EXO_BLK_INVALID;
            next.entries++;
        }
    }
    if((crc^UINT32_MAX)!=expected)return EXO_BLK_INVALID;
    *out=next;return 0;
}
#endif
