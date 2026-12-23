/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_REMOVABLE_MEDIA_H
#define EXO_REMOVABLE_MEDIA_H
#include "block.h"

/* Separate from the boot disk bus. Serialized trusted provider calls only.
 * Provider owns backing objects and grants exclusive ownership before insert.
 * Guest adapter must drain requests, unmount/eject, and acknowledge the
 * current generation before finish. No DMA, IRQ or controller here. */
enum exo_rm_slot { EXO_RM_USB0, EXO_RM_USB1, EXO_RM_ISO, EXO_RM_COUNT };
enum exo_rm_state { EXO_RM_EMPTY, EXO_RM_INSERTED, EXO_RM_EJECT_PENDING, EXO_RM_QUIESCED };
enum { EXO_RM_BUSY = -6, EXO_RM_STALE = -7 };
struct exo_rm_device {
    const struct exo_block *block;
    uint64_t backing_id, generation;
    enum exo_rm_state state;
};
struct exo_rm_manager {
    struct exo_rm_device slot[EXO_RM_COUNT];
    uint64_t epoch;
};
static inline int exo_rm_insert(struct exo_rm_manager *m, unsigned slot,
    const struct exo_block *b, uint64_t backing_id, uint64_t *generation)
{
    if (!m || slot >= EXO_RM_COUNT || !generation || !backing_id ||
        !exo_block_valid(b)) return EXO_BLK_INVALID;
    if ((slot == EXO_RM_ISO && (b->sector_size != 2048 || !b->readonly)) ||
        (slot != EXO_RM_ISO && b->sector_size != 512 && b->sector_size != 4096))
        return EXO_BLK_INVALID;
    if (!b->readonly && (!b->ops->write || !b->ops->flush))
        return EXO_BLK_UNSUPPORTED;
    if (m->slot[slot].state != EXO_RM_EMPTY || m->epoch == UINT64_MAX)
        return EXO_RM_BUSY;
    for (unsigned i = 0; i < EXO_RM_COUNT; ++i)
        if (m->slot[i].state != EXO_RM_EMPTY &&
            (m->slot[i].backing_id == backing_id || m->slot[i].block == b))
            return EXO_RM_BUSY;
    ++m->epoch;
    m->slot[slot] = (struct exo_rm_device){b, backing_id, m->epoch, EXO_RM_INSERTED};
    *generation = m->epoch;
    return EXO_BLK_OK;
}
static inline int exo_rm_check(const struct exo_rm_manager *m, unsigned slot,
    uint64_t generation)
{
    if (!m || slot >= EXO_RM_COUNT || !generation) return EXO_BLK_INVALID;
    if (m->slot[slot].state == EXO_RM_EMPTY ||
        m->slot[slot].generation != generation) return EXO_RM_STALE;
    return EXO_BLK_OK;
}
static inline int exo_rm_request_eject(struct exo_rm_manager *m, unsigned slot,
    uint64_t generation)
{
    int r = exo_rm_check(m, slot, generation);
    if (r) return r;
    if (m->slot[slot].state != EXO_RM_INSERTED) return EXO_RM_BUSY;
    m->slot[slot].state = EXO_RM_EJECT_PENDING;
    return EXO_BLK_OK;
}
static inline int exo_rm_ack_quiesced(struct exo_rm_manager *m, unsigned slot,
    uint64_t generation)
{
    int r = exo_rm_check(m, slot, generation);
    if (r) return r;
    if (m->slot[slot].state != EXO_RM_EJECT_PENDING) return EXO_RM_BUSY;
    m->slot[slot].state = EXO_RM_QUIESCED;
    return EXO_BLK_OK;
}
/* Pending eject still permits I/O while the guest unmounts. After its
 * acknowledgement all I/O stops; a failed flush retains the attachment
 * and identity. Only explicit finish retry is allowed, never force eject. */
static inline int exo_rm_finish_eject(struct exo_rm_manager *m, unsigned slot,
    uint64_t generation)
{
    int r = exo_rm_check(m, slot, generation);
    if (r) return r;
    if (m->slot[slot].state != EXO_RM_QUIESCED) return EXO_RM_BUSY;
    r = exo_block_flush(m->slot[slot].block);
    if (r) return r;
    m->slot[slot] = (struct exo_rm_device){0};
    return EXO_BLK_OK;
}
static inline int exo_rm_read(const struct exo_rm_manager *m, unsigned slot,
    uint64_t generation, uint64_t lba, size_t n, void *buffer, size_t capacity)
{
    int r = exo_rm_check(m, slot, generation);
    if (r) return r;
    if (m->slot[slot].state == EXO_RM_QUIESCED) return EXO_RM_BUSY;
    return exo_block_read(m->slot[slot].block, lba, n, buffer, capacity);
}
static inline int exo_rm_write(const struct exo_rm_manager *m, unsigned slot,
    uint64_t generation, uint64_t lba, size_t n, const void *buffer, size_t capacity)
{
    int r = exo_rm_check(m, slot, generation);
    if (r) return r;
    if (m->slot[slot].state == EXO_RM_QUIESCED) return EXO_RM_BUSY;
    return exo_block_write(m->slot[slot].block, lba, n, buffer, capacity);
}
#endif
