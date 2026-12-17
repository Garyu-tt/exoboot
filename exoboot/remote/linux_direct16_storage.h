/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_REMOTE_LINUX_DIRECT16_STORAGE_H
#define EXOBOOT_REMOTE_LINUX_DIRECT16_STORAGE_H

#include "../core/block.h"
#include "linux_direct16_wire.h"
#include <string.h>

enum {
    EXO_LD16_STORAGE_READ = 1, EXO_LD16_STORAGE_WRITE = 2, EXO_LD16_STORAGE_FLUSH = 3,
    EXO_LD16_STORAGE_FRAME = 64, EXO_LD16_STORAGE_BYTES = 65536
};

/* One serialized owner pins independent backends, a private scratch buffer
 * and two bounce buffers of EXO_LD16_STORAGE_BYTES each. The owner controls
 * cache handoff, transfer retirement and publication. No guest pointers. */
struct exo_ld16_storage {
    uint64_t generation;
    uint32_t next_sequence;
    unsigned busy, quarantined;
    const struct exo_block *dev[2];
    uint8_t *scratch, *bounce[2];
};

static inline int exo_ld16_storage_separate(const void *a, size_t n,
                                             const void *b, size_t m)
{
    const uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
    return a && b && n <= UINTPTR_MAX - x && m <= UINTPTR_MAX - y &&
           (x + n <= y || y + m <= x);
}

static inline int exo_ld16_storage_devices(const struct exo_block *raw,
                                            const struct exo_block *iso)
{
    if (!raw && !iso) return 0;
    if (raw && (!exo_block_valid(raw) || raw->sector_size != 512 || raw->readonly > 1 ||
                (!raw->readonly && (!raw->ops->write || !raw->ops->flush))))
        return 0;
    if (iso && (!exo_block_valid(iso) || iso->sector_size != 2048 || iso->readonly != 1))
        return 0;
    return !raw || !iso || (raw != iso && raw->context != iso->context);
}

/* Fresh zero-initialized session only. Rebinding a used session could
 * execute a stale write again after an uncertain result. */
static inline int exo_ld16_storage_init(struct exo_ld16_storage *s, uint64_t generation,
    const struct exo_block *raw, const struct exo_block *iso,
    uint8_t *scratch, uint8_t *bounce0, uint8_t *bounce1)
{
    if (!s || s->generation || s->next_sequence || s->busy || s->quarantined ||
        !generation || !exo_ld16_storage_devices(raw, iso))
        return 0;
    const void *areas[] = {s, scratch, bounce0, bounce1, raw, iso};
    const size_t n = EXO_LD16_STORAGE_BYTES;
    const size_t sizes[] = {sizeof *s, n, n, n, sizeof *raw, sizeof *iso};
    for (unsigned i = 1; i < sizeof areas / sizeof areas[0]; ++i) {
        if (i >= 4 && !areas[i]) continue;
        for (unsigned j = 0; j < i; ++j)
            if (areas[j] && !exo_ld16_storage_separate(areas[i], sizes[i], areas[j], sizes[j]))
                return 0;
    }
    *s = (struct exo_ld16_storage){
        .generation = generation, .next_sequence = 1, .dev = {raw, iso},
        .scratch = scratch, .bounce = {bounce0, bounce1}
    };
    return 1;
}

static inline int exo_ld16_storage_frame_ok(const struct exo_ld16_storage *s,
                                             const void *p, size_t size)
{
    const size_t n = EXO_LD16_STORAGE_BYTES;
    if (size != EXO_LD16_STORAGE_FRAME || !exo_ld16_storage_separate(p, size, s, sizeof *s) ||
        !exo_ld16_storage_separate(p, size, s->scratch, n)) return 0;
    for (unsigned i = 0; i < 2; ++i) {
        if (!exo_ld16_storage_separate(p, size, s->bounce[i], n) ||
            (s->dev[i] && !exo_ld16_storage_separate(p, size, s->dev[i], sizeof *s->dev[i])))
            return 0;
    }
    return 1;
}

/* Return 1 for a complete reply, including an I/O error in word 13.
 * Invalid requests return 0 without a reply or backend call. A callback
 * must finish synchronously. Reentry or a backend failure quarantines both
 * devices and all borrowed buffers until independent owner recovery. */
static inline int exo_ld16_storage_serve(struct exo_ld16_storage *s,
    const uint8_t *request, size_t request_bytes, uint8_t *response, size_t response_bytes)
{
    if (!s || !s->generation || s->quarantined) return 0;
    if (s->busy) {
        s->quarantined = 1;
        return 0;
    }
    if (!exo_ld16_storage_frame_ok(s, request, request_bytes) ||
        !exo_ld16_storage_frame_ok(s, response, response_bytes) ||
        !exo_ld16_storage_separate(request, request_bytes, response, response_bytes))
        return 0;

    /* All decisions and echoed fields use the same local snapshot. */
    uint32_t w[16];
    for (unsigned i = 0; i < 16; ++i)
        w[i] = exo_cmd_get(request + 4 * i);
    const uint64_t generation = w[2] | ((uint64_t)w[3] << 32);
    const uint32_t seq = w[4], op = w[5], dev = w[6], index = w[7];
    const uint64_t lba = w[8] | ((uint64_t)w[9] << 32);
    const uint32_t count = w[10];
    if (w[0] != UINT32_C(0x3153444c) || w[1] != 1 || generation != s->generation ||
        !seq || seq == UINT32_MAX || seq != s->next_sequence || index != (seq & 1u) ||
        dev > 1 || !s->dev[dev] || op < EXO_LD16_STORAGE_READ || op > EXO_LD16_STORAGE_FLUSH ||
        (op != EXO_LD16_STORAGE_WRITE && w[12]) || w[13] || w[14] ||
        w[15] != linux_direct14_crc32c(w, 15))
        return 0;
    if (!exo_ld16_storage_devices(s->dev[0], s->dev[1])) {
        s->quarantined = 1;
        return 0;
    }
    const struct exo_block *b = s->dev[dev];
    if (w[11] != b->sector_size ||
        (op != EXO_LD16_STORAGE_READ && (dev || b->readonly))) return 0;
    size_t bytes = 0;
    if (op == EXO_LD16_STORAGE_FLUSH) {
        if (lba || count) return 0;
    } else {
        uint64_t offset;
        if (exo_block_span(b, lba, count, EXO_LD16_STORAGE_BYTES, &offset, &bytes))
            return 0;
        if (op == EXO_LD16_STORAGE_WRITE) {
            memcpy(s->scratch, s->bounce[index], bytes);
            if (exo_ld16_crc_bytes(s->scratch, bytes) != w[12]) return 0;
        }
    }

    /* Consume this sequence before the first possible side effect.
     * UINT32_MAX is a terminal sentinel and can never wrap to one. */
    s->busy = 1;
    ++s->next_sequence;
    int rc;
    if (op == EXO_LD16_STORAGE_READ)
        rc = exo_block_read(b, lba, count, s->scratch, bytes);
    else if (op == EXO_LD16_STORAGE_WRITE)
        rc = exo_block_write(b, lba, count, s->scratch, bytes);
    else
        rc = exo_block_flush(b);
    if (rc != EXO_BLK_OK) s->quarantined = 1;

    w[0] = UINT32_C(0x3152444c);
    w[12] = 0;
    if (!s->quarantined && op == EXO_LD16_STORAGE_READ) {
        w[12] = exo_ld16_crc_bytes(s->scratch, bytes);
        memcpy(s->bounce[index], s->scratch, bytes);
    }
    w[13] = s->quarantined ? 1u : 0u;
    w[14] = w[15];
    w[15] = linux_direct14_crc32c(w, 15);
    for (unsigned i = 0; i < 16; ++i)
        exo_cmd_put(response + 4 * i, w[i]);
    s->busy = 0;
    return 1;
}

#endif
