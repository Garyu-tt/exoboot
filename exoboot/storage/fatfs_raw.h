/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FATFS_RAW_H
#define EXO_FATFS_RAW_H
#include "../core/block.h"
#include <libs/fatfs/ff.h>
/* Attach only an existing, exclusively owned, open regular RAW/IMG file.
 * The caller opens/closes it and owns mounting and DMA alignment. No create,
 * resize, conversion, format detection, partition or physical-disk access. */
struct exo_fatfs_raw { FIL *file; uint64_t bytes; unsigned writable; };
static inline int exo_raw_seek(struct exo_fatfs_raw *r,uint64_t off,size_t n)
{
    if (!r || !r->file || !n || f_size(r->file)!=r->bytes ||
        off>r->bytes || n>r->bytes-off ||
        (uint64_t)(FSIZE_t)off!=off || (size_t)(UINT)n!=n)
        return -1;
    if (f_lseek(r->file,(FSIZE_t)off)!=FR_OK || f_tell(r->file)!=off)
        return -1;
    return 0;
}
static inline int exo_raw_read(void *ctx,uint64_t off,void *buf,size_t n)
{
    struct exo_fatfs_raw *r=ctx; UINT done=0;
    if (!buf || exo_raw_seek(r,off,n)) return -1;
    return f_read(r->file,buf,(UINT)n,&done)==FR_OK && done==n ? 0 : -1;
}
static inline int exo_raw_write(void *ctx,uint64_t off,const void *buf,size_t n)
{
    struct exo_fatfs_raw *r=ctx; UINT done=0;
    if (!r || !r->writable || !buf || exo_raw_seek(r,off,n)) return -1;
    return f_write(r->file,buf,(UINT)n,&done)==FR_OK && done==n ? 0 : -1;
}
static inline int exo_raw_flush(void *ctx)
{
    struct exo_fatfs_raw *r=ctx;
    if (!r || !r->file || !r->writable || f_size(r->file)!=r->bytes) return -1;
    return f_sync(r->file)==FR_OK ? 0 : -1;
}
static const struct exo_block_ops exo_raw_ops={exo_raw_read,exo_raw_write,exo_raw_flush};
/* Explicit writable opt-in; ISO (2048-byte blocks) is always read-only. On
 * failure the outputs are untouched; use a fresh context and block object. */
static inline int exo_raw_attach(struct exo_fatfs_raw *r,struct exo_block *b,
    FIL *file,uint32_t sector_size,int writable)
{
    if (!r || !b || !file || !(file->flag & FA_READ) ||
        (sector_size!=512 && sector_size!=2048 && sector_size!=4096))
        return EXO_BLK_INVALID;
    if (writable && (sector_size==2048 || !(file->flag & FA_WRITE)))
        return EXO_BLK_READONLY;
    uint64_t bytes=f_size(file);
    if (!bytes || bytes%sector_size) return EXO_BLK_INVALID;
    struct exo_block next={&exo_raw_ops,r,bytes/sector_size,sector_size,!writable};
    if (!exo_block_valid(&next)) return EXO_BLK_INVALID;
    *r=(struct exo_fatfs_raw){file,bytes,!!writable};
    *b=next;
    return EXO_BLK_OK;
}
#endif
