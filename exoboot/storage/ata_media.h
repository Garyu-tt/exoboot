/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ATA_MEDIA_H
#define EXO_ATA_MEDIA_H
#include "../core/virtual_media.h"
#include <string.h>
/* Synchronous ATA command subset, not a taskfile/PIO/DMA/AHCI controller.
 * Caller supplies decoded LBA/count and trusted bounce buffer. No direct
 * guest pointer access. Only 512-byte sectors are advertised in R12. */
#define EXO_ATA_MAX_SECTORS (UINT64_C(1)<<48)
#define EXO_ATA_ID 0xec
#define EXO_ATA_READ 0x20
#define EXO_ATA_WRITE 0x30
#define EXO_ATA_READ_EXT 0x24
#define EXO_ATA_WRITE_EXT 0x34
#define EXO_ATA_FLUSH 0xe7
#define EXO_ATA_FLUSH_EXT 0xea
enum exo_ata_error { EXO_ATA_OK=0, EXO_ATA_ABRT=4, EXO_ATA_IDNF=16, EXO_ATA_UNC=64 };
static inline void exo_ata_word(unsigned char *p,unsigned word,uint16_t v)
{p[word*2]=(unsigned char)v;p[word*2+1]=(unsigned char)(v>>8);}
static inline void exo_ata_text(unsigned char *p,unsigned word,unsigned words,const char *s)
{
    size_t n=strlen(s);
    for(unsigned i=0;i<words;i++){
        unsigned j=i*2;
        unsigned char a=j<n?(unsigned char)s[j]:' ';
        unsigned char b=j+1<n?(unsigned char)s[j+1]:' ';
        exo_ata_word(p,word+i,(uint16_t)((a<<8)|b));
    }
}
static inline int exo_ata_identify(const struct exo_media_geometry *g,void *buf,size_t capacity)
{
    if(!g||!buf||capacity<512||g->sector_size!=512||!g->sectors||
       g->sectors>=EXO_ATA_MAX_SECTORS)return EXO_ATA_ABRT;
    unsigned char *p=buf;memset(p,0,512);
    exo_ata_word(p,0,0x0040);
    exo_ata_text(p,10,10,"EXOBOOT-VDISK");
    exo_ata_text(p,23,4,"R12");
    exo_ata_text(p,27,20,"Exoboot Virtual ATA Disk");
    exo_ata_word(p,49,1u<<9); /* LBA; no DMA advertised */
    exo_ata_word(p,53,0);
    uint32_t lba28=(uint32_t)(g->sectors>0x0fffffff?0x0fffffff:g->sectors);
    exo_ata_word(p,60,(uint16_t)lba28);exo_ata_word(p,61,(uint16_t)(lba28>>16));
    exo_ata_word(p,80,1u<<6); /* ATA/ATAPI-6 */
    exo_ata_word(p,83,0x7400); /* valid, LBA48, FLUSH/FLUSH EXT */
    exo_ata_word(p,86,0x3400);
    exo_ata_word(p,87,0x4000);
    for(unsigned i=0;i<4;i++)exo_ata_word(p,100+i,(uint16_t)(g->sectors>>(16*i)));
    exo_ata_word(p,106,0x4000); /* default 512 logical bytes */
    p[510]=0xa5;
    unsigned sum=0;for(unsigned i=0;i<511;i++)sum+=p[i];p[511]=(unsigned char)(0u-sum);
    return EXO_ATA_OK;
}
/* count_field is the decoded 8- or 16-bit taskfile count (zero encodes
 * 256/65536). Capacity limits the actual transfer before any backend I/O.
 * Read-only writes are ABRT; range errors IDNF; backend failures UNC. */
static inline int exo_ata_execute(const struct exo_media_bus *bus,unsigned cmd,
    uint64_t lba,uint32_t count_field,void *buf,size_t capacity)
{
    struct exo_media_geometry g;
    if(exo_media_geometry(bus,EXO_MEDIA_SYSTEM,&g)||g.sector_size!=512||
       !g.sectors||g.sectors>=EXO_ATA_MAX_SECTORS)return EXO_ATA_ABRT;
    if(cmd==EXO_ATA_ID){
        if(lba||count_field)return EXO_ATA_ABRT;
        return exo_ata_identify(&g,buf,capacity);
    }
    if(cmd==EXO_ATA_FLUSH||cmd==EXO_ATA_FLUSH_EXT){
        if(lba||count_field||buf||capacity)return EXO_ATA_ABRT;
        return exo_media_io(bus,EXO_MEDIA_SYSTEM,EXO_MEDIA_FLUSH,0,0,NULL,0)?EXO_ATA_UNC:EXO_ATA_OK;
    }
    int ext=cmd==EXO_ATA_READ_EXT||cmd==EXO_ATA_WRITE_EXT;
    int write=cmd==EXO_ATA_WRITE||cmd==EXO_ATA_WRITE_EXT;
    if(!ext&&cmd!=EXO_ATA_READ&&cmd!=EXO_ATA_WRITE)return EXO_ATA_ABRT;
    uint32_t max=ext?65536u:256u;
    uint64_t limit=ext?EXO_ATA_MAX_SECTORS:(UINT64_C(1)<<28);
    if(count_field>=max||!buf||(write&&g.readonly))return EXO_ATA_ABRT;
    uint32_t count=count_field?count_field:max;
    if(lba>=limit||count>limit-lba||lba>=g.sectors||count>g.sectors-lba)return EXO_ATA_IDNF;
    if(count>capacity/512)return EXO_ATA_ABRT;
    int rc=exo_media_io(bus,EXO_MEDIA_SYSTEM,write?EXO_MEDIA_WRITE:EXO_MEDIA_READ,lba,count,buf,capacity);
    return rc==EXO_BLK_OK?EXO_ATA_OK:rc==EXO_BLK_RANGE?EXO_ATA_IDNF:
        rc==EXO_BLK_IO?EXO_ATA_UNC:EXO_ATA_ABRT;
}
#endif
