/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_STORAGE_OWNER_H
#define EXO_STORAGE_OWNER_H
#include <stdint.h>
/* Reference cooperative arbiter, one instance per physical medium.
 * A file-backed guest shares its backing medium's arbiter.
 * No hardware access or live BDK binding. Trusted serialized supervisor
 * supplies evidence; no concurrent caller, DMA or interrupt safety claim. */
enum so_owner { SO_NONE,SO_FAT,SO_USB,SO_RAW,SO_GUEST,SO_MAINTENANCE };
enum so_state { SO_IDLE,SO_HELD,SO_DRAIN,SO_FAULT };
enum so_access { SO_READ=1,SO_WRITE=2 };
enum so_evidence { SO_QUIET=1,SO_FLUSHED=2,SO_UNMOUNTED=4,SO_PRESENT=8,
    SO_READY=15 };
struct so_ticket { uint64_t generation;enum so_owner owner; };
struct so_medium {
    uint64_t generation;
    enum so_owner owner;
    enum so_state state;
    unsigned access,inflight;
    int (*verify)(void *); /* Optional trusted synchronous identity check. */
    void *verify_ctx;
};
/* No hardware or concurrent caller guarantees. Provider must not
 * reenter the arbiter. Once faulted, no provider calls or recovery. */
static inline int so_verify(struct so_medium *m)
{
    if(!m||m->state==SO_FAULT)return 0;
    if(m->verify&&m->verify(m->verify_ctx)!=1){m->state=SO_FAULT;return 0;}
    return 1;
}
static inline int so_match(const struct so_medium *m,const struct so_ticket *t)
{
    return m&&t&&t->generation&&t->generation==m->generation&&
        t->owner!=SO_NONE&&t->owner==m->owner;
}
/* No forced takeover. All prior I/O and caches must be retired first.
 * A read-only raw export also excludes local FAT (coherent snapshot). */
static inline int so_claim(struct so_medium *m,enum so_owner owner,
    unsigned access,unsigned evidence,struct so_ticket *out)
{
    if(!so_verify(m)||!out||m->state!=SO_IDLE||m->owner!=SO_NONE||m->inflight||
       owner<SO_FAT||owner>SO_MAINTENANCE||
       (access!=SO_READ&&access!=(SO_READ|SO_WRITE))||evidence!=SO_READY)return 0;
    if(m->generation==UINT64_MAX){m->state=SO_FAULT;return 0;}
    m->generation++;m->owner=owner;m->access=access;m->state=SO_HELD;
    *out=(struct so_ticket){m->generation,owner};return 1;
}
static inline int so_begin(struct so_medium *m,const struct so_ticket *t,unsigned access)
{
    if(!so_verify(m)||!so_match(m,t)||m->state!=SO_HELD||m->inflight||
       (access!=SO_READ&&access!=SO_WRITE)||!(m->access&access))return 0;
    m->inflight=1;return 1;
}
/* completion reports retired I/O, not merely a queued command.
 * Uncertain completion quarantines the medium. */
static inline int so_end(struct so_medium *m,const struct so_ticket *t,int retired)
{
    if(!so_verify(m)||!so_match(m,t)||!m->inflight||
       (m->state!=SO_HELD&&m->state!=SO_DRAIN))return 0;
    if(retired!=1){m->state=SO_FAULT;return 0;}
    m->inflight=0;return 1;
}
static inline int so_drain(struct so_medium *m,const struct so_ticket *t)
{
    if(!so_verify(m)||!so_match(m,t)||m->state!=SO_HELD)return 0;
    m->state=SO_DRAIN;return 1;
}
static inline int so_release(struct so_medium *m,const struct so_ticket *t,unsigned evidence)
{
    if(!so_verify(m)||!so_match(m,t)||m->state!=SO_DRAIN||m->inflight||evidence!=SO_READY)return 0;
    m->owner=SO_NONE;m->access=0;m->state=SO_IDLE;return 1;
}
static inline void so_removed(struct so_medium *m)
{
    if(m)m->state=SO_FAULT;
}
/* No recovery/reset API: physical retirement and media revalidation
 * must be designed separately. Never clear a live arbiter on timeout. */
#endif
