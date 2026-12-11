/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_SD_SAVE_H
#define EXO_WLAN_SD_SAVE_H
#include <storage/sd.h>
#include "wlan_draft_save.h"
/* Opt-in adapter for the serialized local SD session. Caller must
 * exclude other local FAT users and retire any prior raw I/O.
 * No GUI binding or physical qualification. Keep this context alive
 * on uncertain release; no forced cleanup or automatic retry. */
struct wd_sd_context {
    struct sd_fat_ticket ticket;
    unsigned fault;
};
static inline int wd_sd_claim(void *ctx)
{
    struct wd_sd_context *s=ctx;
    if(!s||s->fault)return -1;
    if(s->ticket.generation)return 0;
    int rc=sd_fat_begin(&s->ticket);
    if(rc<0)s->fault=1;
    return rc;
}
static inline int wd_sd_release(void *ctx)
{
    struct wd_sd_context *s=ctx;
    if(!s||s->fault||!s->ticket.generation)return 0;
    if(!sd_fat_end(&s->ticket)){
        s->fault=1;return 0;
    }
    s->ticket=(struct sd_fat_ticket){0};
    return 1;
}
static inline enum wd_save_result wd_sd_save(struct wd_sd_context *ctx,
    struct wd_draft *draft,enum wp_source *source)
{
    if(!ctx)return WD_BAD_DRAFT;
    if(ctx->fault)return WD_UNCERTAIN;
    const struct wd_storage storage={ctx,wd_sd_claim,wd_sd_release};
    return wd_save(draft,source,&storage);
}
#endif
