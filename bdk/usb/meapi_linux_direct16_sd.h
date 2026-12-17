/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_SD_H
#define EXO_MEAPI_LD16_SD_H
#include "meapi_linux_direct16_release.h"
#include "../../exoboot/core/nyx_ab.h"

#ifdef EXO_LD16_SD_INPUTS
#include "../../bootloader/skrillex_linux_direct16_inputs.h"
enum { LD16_SD_VERSION = 2, LD16_SD_INPUT_BYTES = 128 };
#else
enum { LD16_SD_VERSION = 1 };
#endif
enum { LD16_SD_RETIRED = 1, LD16_SD_REFUSED, LD16_SD_UNCERTAIN,
       LD16_SD_READY_MASK = 0x1c1, LD16_SD_OFF_MASK = 0x100, LD16_SD_BYTES = 48 };

struct ld16_sd_probe {
    uint32_t sequence, session, result, start_ms, end_ms;
    uint32_t busy_before, busy_after, flags_before, flags_after, sd_before, sd_after;
};

static inline uint32_t ld16_sd_trial_sequence(const struct ab_state *ab, uint32_t marker)
{
    return ab_trial_running(ab, marker) && ab->good == 0 && ab->trial == 1 &&
        ab->tries == 1 && ab->seq <= UINT32_MAX - 2 ? ab->seq : 0;
}

/* Reserve once, before an ACK can be queued. Dropping an unacknowledged
 * connection consumes this boot's chance without executing the action. */
static inline int ld16_sd_reserve(struct ld16_sd_probe *p, uint32_t version,
                                  uint32_t seq, uint32_t session)
{
    if (!p || p->session || p->result || !seq || seq > UINT32_MAX - 2 || seq != p->sequence ||
        version != LD16_SD_VERSION || !session || session == UINT32_MAX)
        return 0;
    p->session = session;
    return 1;
}

/* Require positive readback from the same formerly live USB session.
 * A stale record or a transition from STARTING can never enter this path. */
static inline int ld16_sd_released(const struct ld16_sd_probe *p,
                                    const struct exo_ld16_release *r)
{
    return p && r && p->sequence && p->session && !p->result &&
        r->current == p->session && r->released == p->session &&
        r->first_flags == 7 && r->last_flags == 7 &&
        r->first_busy == EXO_LD16_BUSY_SD && r->last_busy == EXO_LD16_BUSY_SD;
}

struct ld16_sd_ops {
    uint32_t (*ticks)(void), (*busy)(void), (*flags)(void), (*card)(void);
    int (*eligible)(void), (*ready)(void), (*retire)(void);
};

/* No post-ACK host input or retries. Only the v2 retirement callback
 * reads files, using a fresh read-only, guarded SD transaction.
 * The card-ready barrier uses the regular SD status command. Any failure
 * from this point is uncertain and must prevent automatic remount. */
static inline int ld16_sd_run(struct ld16_sd_probe *p,
                              const struct exo_ld16_release *r, const struct ld16_sd_ops *ops)
{
    if (!p || p->result || !p->session || !ops || !ops->ticks || !ops->busy ||
        !ops->flags || !ops->card || !ops->eligible || !ops->ready || !ops->retire)
        return 0;
    p->start_ms = ops->ticks();
    p->busy_before = ops->busy();
    p->flags_before = ops->flags();
    p->sd_before = ops->card();
    const int allow = ld16_sd_released(p, r) && p->busy_before == EXO_LD16_BUSY_SD &&
        p->flags_before == 7 && p->sd_before == LD16_SD_READY_MASK && ops->eligible() == 1;
    p->result = LD16_SD_REFUSED;
    if (allow) {
        p->result = LD16_SD_UNCERTAIN;
        if (ops->ready() != 1 || ops->eligible() != 1 ||
            ops->card() != LD16_SD_READY_MASK || ops->busy() != EXO_LD16_BUSY_SD ||
            ops->flags() != 7 || ops->retire() != 1)
            return 0;
    }
    p->busy_after = ops->busy();
    p->flags_after = ops->flags();
    p->sd_after = ops->card();
    p->end_ms = ops->ticks();
    if (allow) {
        if (p->busy_after || p->flags_after != 7 || p->sd_after != LD16_SD_OFF_MASK)
            return 0;
        p->result = LD16_SD_RETIRED;
    }
    return 1;
}

static inline size_t ld16_sd_report(const struct ld16_sd_probe *p, uint32_t current,
                                     uint8_t *out, size_t cap)
{
    if (!p || !p->sequence || !p->session || !current || current - 1 != p->session ||
        p->sequence > UINT32_MAX - 2 ||
        ((p->busy_before | p->busy_after) & ~(uint32_t)EXO_LD16_BUSY_KNOWN) ||
        ((p->flags_before | p->flags_after) & ~UINT32_C(7)) ||
        ((p->sd_before | p->sd_after) & ~UINT32_C(0x1ff)) ||
        (p->result != LD16_SD_RETIRED && p->result != LD16_SD_REFUSED) ||
        !out || cap < LD16_SD_BYTES) return 0;
    if (p->result == LD16_SD_RETIRED &&
        (p->busy_before != EXO_LD16_BUSY_SD || p->busy_after ||
         p->flags_before != 7 || p->flags_after != 7 ||
         p->sd_before != LD16_SD_READY_MASK || p->sd_after != LD16_SD_OFF_MASK))
        return 0;
    const uint32_t fields[] = { LD16_SD_VERSION, p->sequence, p->session, p->result,
        p->start_ms, p->end_ms, p->busy_before, p->busy_after, p->flags_before,
        p->flags_after, p->sd_before, p->sd_after };
    _Static_assert(sizeof fields == LD16_SD_BYTES, "SD probe schema");
    for (size_t i = 0; i < sizeof fields / sizeof *fields; ++i)
        exo_cmd_put(out + 4*i, fields[i]);
    return sizeof fields;
}
#ifdef EXO_LD16_SD_INPUTS
static inline size_t ld16_sd_input_report(const struct ld16_sd_probe *p, uint32_t current,
    const struct exo_ld16_input_result result[2], uint8_t *out, size_t cap)
{
    static const uint8_t zero[32] = {0};
    if (!p || !result || !out || cap < LD16_SD_INPUT_BYTES) return 0;
    for (size_t i = 0; i < 2; ++i) {
        const struct exo_ld16_input_result *r = result + i;
        const int empty = skr_r228_profile13_digest_matches(r->sha256, zero);
        const int match = skr_r228_profile13_digest_matches(r->sha256, ld16_inputs[i].sha256);
        if (p->result == LD16_SD_REFUSED) {
            if (r->code || r->size || !empty) return 0;
        } else if (r->code == LD16_INPUT_MISSING) {
            if (r->size || !empty) return 0;
        } else if (r->code == LD16_INPUT_SIZE) {
            if (r->size == ld16_inputs[i].size || !empty) return 0;
        } else if (r->size != ld16_inputs[i].size || empty ||
                   r->code != (match ? LD16_INPUT_VERIFIED : LD16_INPUT_HASH)) return 0;
    }
    if (ld16_sd_report(p,current,out,cap) != LD16_SD_BYTES) return 0;
    for (size_t i = 0; i < 2; ++i) {
        uint8_t *item = out + LD16_SD_BYTES + 40 * i;
        exo_cmd_put(item, result[i].code);
        exo_cmd_put(item + 4, result[i].size);
        for (size_t b = 0; b < 32; ++b) item[8+b] = result[i].sha256[b];
    }
    return LD16_SD_INPUT_BYTES;
}
#endif
#endif
