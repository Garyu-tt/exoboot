/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_BLOCK_H
#define EXO_BLOCK_H
#include <stdint.h>
#include <stddef.h>
enum exo_block_result { EXO_BLK_OK=0, EXO_BLK_INVALID=-1, EXO_BLK_RANGE=-2,
    EXO_BLK_READONLY=-3, EXO_BLK_UNSUPPORTED=-4, EXO_BLK_IO=-5 };
/* Backend contract: zero means all bytes transferred, nonzero means I/O
 * failure. No hidden retries. The caller owns the backend and serializes I/O.
 * A failed write may have partially modified media; no atomicity promised. */
struct exo_block_ops {
    int (*read)(void *, uint64_t, void *, size_t);
    int (*write)(void *, uint64_t, const void *, size_t);
    int (*flush)(void *);
};
struct exo_block {
    const struct exo_block_ops *ops;
    void *context;
    uint64_t sectors;
    uint32_t sector_size;
    unsigned readonly;
};
static inline int exo_block_valid(const struct exo_block *b)
{
    return b && b->ops && b->ops->read && b->sectors &&
        (b->sector_size==512 || b->sector_size==2048 || b->sector_size==4096) &&
        b->sectors <= UINT64_MAX/b->sector_size;
}
static inline int exo_block_span(const struct exo_block *b, uint64_t lba,
    size_t count, size_t capacity, uint64_t *off, size_t *len)
{
    if (!exo_block_valid(b) || !off || !len || !count) return EXO_BLK_INVALID;
    if (lba >= b->sectors || count > b->sectors-lba ||
        count > SIZE_MAX/b->sector_size) return EXO_BLK_RANGE;
    size_t n=count*b->sector_size;
    if (capacity<n) return EXO_BLK_INVALID;
    *off=lba*b->sector_size; *len=n;
    return EXO_BLK_OK;
}
static inline int exo_block_read(const struct exo_block *b, uint64_t lba,
    size_t count, void *buf, size_t capacity)
{
    uint64_t off; size_t len;
    if (!buf) return EXO_BLK_INVALID;
    int rc=exo_block_span(b,lba,count,capacity,&off,&len);
    if (rc) return rc;
    return b->ops->read(b->context,off,buf,len)?EXO_BLK_IO:EXO_BLK_OK;
}
static inline int exo_block_write(const struct exo_block *b, uint64_t lba,
    size_t count, const void *buf, size_t capacity)
{
    uint64_t off; size_t len;
    if (!buf) return EXO_BLK_INVALID;
    int rc=exo_block_span(b,lba,count,capacity,&off,&len);
    if (rc) return rc;
    if (b->readonly) return EXO_BLK_READONLY;
    if (!b->ops->write) return EXO_BLK_UNSUPPORTED;
    return b->ops->write(b->context,off,buf,len)?EXO_BLK_IO:EXO_BLK_OK;
}
static inline int exo_block_flush(const struct exo_block *b)
{
    if (!exo_block_valid(b)) return EXO_BLK_INVALID;
    if (b->readonly) return EXO_BLK_OK;
    if (!b->ops->flush) return EXO_BLK_UNSUPPORTED;
    return b->ops->flush(b->context)?EXO_BLK_IO:EXO_BLK_OK;
}
#endif
