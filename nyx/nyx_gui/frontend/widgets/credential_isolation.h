/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_CREDENTIAL_ISOLATION_H
#define EXO_CREDENTIAL_ISOLATION_H
#include "credential_entry.h"

/* Offline lifecycle model. All observations must originate from a trusted
 * local supervisor. No runtime USB hooks, display access or remote commands.
 * Serialized calls; fresh monotonically increasing session generations. */
enum ci_phase { CI_PUBLIC, CI_DRAIN, CI_PRIVATE, CI_RESTORE };
enum ci_evidence {
    CI_POINTER_DRAINED=1u, CI_PAD_DRAINED=2u, CI_LVGL_NEUTRAL=4u,
    CI_CAPTURE_STOPPED=8u, CI_TX_DRAINED=16u, CI_DELTA_CLEARED=32u,
    CI_SCREENSHOT_BLOCKED=64u, CI_LOCAL_ORIGIN=128u,
    CI_DRAIN_ALL=255u,
    CI_PUBLIC_FRAME=256u, CI_SECRET_WIPED=512u,
    CI_RESTORE_ALL=CI_DRAIN_ALL|CI_PUBLIC_FRAME|CI_SECRET_WIPED
};
struct ci_session {
    uint32_t generation;
    enum ci_phase phase;
    struct ce_entry editor;
};
static inline int ci_public(const struct ci_session *s)
{return s&&s->phase==CI_PUBLIC;}
static inline int ci_begin(struct ci_session *s,uint32_t generation,int local)
{
    if(!ci_public(s)||local!=1||!generation||generation<=s->generation)return 0;
    s->generation=generation;s->phase=CI_DRAIN;return 1;
}
/* Suppress remote input/capture from DRAIN through RESTORE.
 * Cancellation does not automatically reopen the public surface. */
static inline void ci_abort(struct ci_session *s,uint32_t generation)
{
    if(!s||s->generation!=generation||s->phase==CI_PUBLIC)return;
    ce_cancel(&s->editor);s->phase=CI_RESTORE;
}
static inline int ci_enter(struct ci_session *s,uint32_t generation,
    enum ce_kind kind,unsigned evidence,int consumer_ready)
{
    if(!s||s->generation!=generation||s->phase!=CI_DRAIN||
       evidence!=CI_DRAIN_ALL||consumer_ready!=1)return 0;
    if(!ce_begin(&s->editor,generation,kind,CE_ALL))return 0;
    s->phase=CI_PRIVATE;return 1;
}
/* Each local event and periodic supervisor tick must revalidate evidence.
 * A failed observation wipes the secret and keeps the surface closed. */
static inline int ci_check(struct ci_session *s,uint32_t generation,
    unsigned evidence,int consumer_ready)
{
    if(!s||s->generation!=generation||s->phase!=CI_PRIVATE)return 0;
    if(evidence!=CI_DRAIN_ALL||consumer_ready!=1||s->editor.phase==CE_IDLE){
        ci_abort(s,generation);return 0;
    }
    return 1;
}
static inline int ci_key(struct ci_session *s,uint32_t generation,
    unsigned evidence,int consumer_ready,unsigned char c)
{
    return ci_check(s,generation,evidence,consumer_ready)&&
        ce_append(&s->editor,generation,CE_ALL,c);
}
static inline int ci_next(struct ci_session *s,uint32_t generation,
    unsigned evidence,int consumer_ready)
{
    if(!ci_check(s,generation,evidence,consumer_ready))return 0;
    int ok=ce_next(&s->editor,generation,CE_ALL);
    if(s->editor.phase==CE_IDLE)ci_abort(s,generation);
    return ok;
}
static inline int ci_submit(struct ci_session *s,uint32_t generation,
    unsigned evidence,int consumer_ready,ce_consume consume,void *ctx)
{
    if(!ci_check(s,generation,evidence,consumer_ready)||s->editor.phase!=CE_READY)return 0;
    int ok=ce_deliver(&s->editor,generation,CE_ALL,consume,ctx);
    ci_abort(s,generation);return ok;
}
static inline int ci_restore(struct ci_session *s,uint32_t generation,unsigned evidence)
{
    if(!s||s->generation!=generation||s->phase!=CI_RESTORE||
       evidence!=CI_RESTORE_ALL||s->editor.phase!=CE_IDLE)return 0;
    s->phase=CI_PUBLIC;return 1;
}
#endif
