/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FS_SESSION_H
#define EXO_FS_SESSION_H
#include "storage_owner.h"
/* Cooperative mounted filesystem lifecycle. Trusted backend must own
 * all filesystem handles, lower-layer I/O, caches and media identity.
 * No actual FatFS/SD binding. Callbacks synchronous, no reentry. */
enum fs_phase { FS_CLOSED,FS_OPENING,FS_MOUNTED,FS_CLOSING,FS_FAULT };
struct fs_ops {
    unsigned (*evidence)(void *);
    int (*mount)(void *);
    int (*flush)(void *);
    int (*unmount)(void *);
};
struct fs_session {
    struct so_medium *medium;
    const struct fs_ops *ops;
    void *ctx;
    struct so_ticket ticket;
    enum fs_phase phase;
};
static inline int fs_fault(struct fs_session *s)
{
    if(so_match(s->medium,&s->ticket))s->medium->state=SO_FAULT;
    s->phase=FS_FAULT;return 0;
}
static inline int fs_held(const struct fs_session *s)
{
    return s&&so_verify(s->medium)&&so_match(s->medium,&s->ticket)&&s->medium->state==SO_HELD&&
        !s->medium->inflight;
}
/* 1 mounted, 0 busy/unavailable, -1 quarantined.
 * Mount callback may perform lower-layer block operations using ticket.
 * Do not expose mounted-file API to other callers during transitions. */
static inline int fs_open(void *ctx)
{
    struct fs_session *s=ctx;
    if(s&&s->phase==FS_FAULT)return -1;
    if(!s||s->phase!=FS_CLOSED||!s->medium||!s->ops||
       !s->ops->evidence||!s->ops->mount||!s->ops->flush||!s->ops->unmount||
       s->medium->state!=SO_IDLE)return s&&s->medium&&s->medium->state==SO_FAULT?-1:0;
    s->phase=FS_OPENING;
    if(!so_claim(s->medium,SO_FAT,SO_READ|SO_WRITE,
                 s->ops->evidence(s->ctx),&s->ticket)){
        s->phase=s->medium->state==SO_FAULT?FS_FAULT:FS_CLOSED;
        return s->phase==FS_FAULT?-1:0;
    }
    if(s->ops->mount(s->ctx)!=1||!fs_held(s)){fs_fault(s);return -1;}
    s->phase=FS_MOUNTED;return 1;
}
/* Close all handles in backend, flush, unmount, retire block I/O, then
 * release. Failure quarantines; do not remount or report clean save.
 * No proof of power-loss durability beyond trusted backend contract. */
static inline int fs_close(void *ctx)
{
    struct fs_session *s=ctx;
    if(!s||s->phase!=FS_MOUNTED)return 0;
    if(!fs_held(s))return fs_fault(s);
    s->phase=FS_CLOSING;
    if(s->ops->flush(s->ctx)!=1||!fs_held(s))return fs_fault(s);
    if(s->ops->unmount(s->ctx)!=1||!fs_held(s))return fs_fault(s);
    if(!so_drain(s->medium,&s->ticket)||
       !so_release(s->medium,&s->ticket,s->ops->evidence(s->ctx)))return fs_fault(s);
    s->ticket=(struct so_ticket){0};s->phase=FS_CLOSED;return 1;
}
#endif
