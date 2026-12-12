/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_RETURN_RECORD_H
#define EXOBOOT_P0_RETURN_RECORD_H
#include <stddef.h>
#include "p0_ack_model.h"

enum { EXO_P0_RETURN_RECORD_BYTES = 40 };
struct exo_p0_return_record {
    struct exo_p0_observation observation;
    uint64_t value;
};

/* Byte codec for a stable, owner-synchronized snapshot only. It does not
 * publish to shared memory, synchronize caches, own a lease or attest to
 * entry and recovery. The firmware's V1 launch trailer is unchanged. */
static inline uint64_t exo_p0_return_read64(const uint8_t *in)
{
    uint64_t x = 0;
    for (unsigned k = 0; k < 8; ++k)
        x |= (uint64_t)in[k] << (8 * k);
    return x;
}
static inline void exo_p0_return_write64(uint8_t *out, uint64_t value)
{
    for (unsigned k = 0; k < 8; ++k)
        out[k] = (uint8_t)(value >> (8 * k));
}

static inline unsigned exo_p0_return_phase_wire(enum exo_p0_peer_phase phase)
{
    switch (phase) {
    case EXO_P0_PEER_STARTING: return 1;
    case EXO_P0_PEER_READY: return 2;
    case EXO_P0_PEER_COMPLETED: return 3;
    case EXO_P0_PEER_REFUSED: return 4;
    default: return 0;
    }
}
static inline int exo_p0_return_record_write(uint8_t *out, size_t len,
    struct exo_p0_return_record record)
{
    unsigned phase = exo_p0_return_phase_wire(record.observation.phase);
    struct exo_p0_identity id = record.observation.identity;
    if (!out || len != EXO_P0_RETURN_RECORD_BYTES || !phase ||
        !id.launch || !id.reservation || !id.generation || (phase != 3 && record.value))
        return 0;
    out[0]=0x50; out[1]=0x30; out[2]=0x52; out[3]=0x4d;  /* P0RM */
    out[4]=1; out[5]=(uint8_t)phase; out[6]=0; out[7]=0;
    exo_p0_return_write64(out + 8, id.launch);
    exo_p0_return_write64(out + 16, id.reservation);
    exo_p0_return_write64(out + 24, id.generation);
    exo_p0_return_write64(out + 32, record.value);
    return 1;
}
static inline int exo_p0_return_record_read(const uint8_t *in, size_t len,
    struct exo_p0_return_record *out)
{
    if (!in || !out || len != EXO_P0_RETURN_RECORD_BYTES ||
        in[0]!=0x50 || in[1]!=0x30 || in[2]!=0x52 || in[3]!=0x4d ||
        in[4]!=1 || in[6] || in[7])
        return 0;
    enum exo_p0_peer_phase phase;
    switch (in[5]) {
    case 1: phase = EXO_P0_PEER_STARTING; break;
    case 2: phase = EXO_P0_PEER_READY; break;
    case 3: phase = EXO_P0_PEER_COMPLETED; break;
    case 4: phase = EXO_P0_PEER_REFUSED; break;
    default: return 0;
    }
    struct exo_p0_identity id = {exo_p0_return_read64(in+8), exo_p0_return_read64(in+16),
                                 exo_p0_return_read64(in+24)};
    const uint64_t value = exo_p0_return_read64(in+32);
    if (!id.launch || !id.reservation || !id.generation ||
        (phase != EXO_P0_PEER_COMPLETED && value))
        return 0;
    *out = (struct exo_p0_return_record){{id, phase}, value};
    return 1;
}
#endif
