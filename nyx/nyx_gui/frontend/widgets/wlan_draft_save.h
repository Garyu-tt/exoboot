/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_DRAFT_SAVE_H
#define EXO_WLAN_DRAFT_SAVE_H
#include "wlan_draft.h"
#include "wlan_profiles_store.h"
/* Reference transaction adapter. claim must grant exclusive mounted FAT
 * access for the whole synchronous operation, including exclusion of
 * host USB writes and reentrant local I/O. release returns 1 only after
 * clean retirement. claim returns 1 on success, 0 busy, negative on
 * quarantined state. Failure leaves baseline unchanged; disk may have
 * changed and must be revalidated, not blindly retried.
 * Not a hardware arbiter; no USB state changes or implicit mounting. */
struct wd_storage {
    void *ctx;
    int (*claim)(void *);
    int (*release)(void *);
};
enum wd_save_result { WD_SAVED, WD_BUSY, WD_BAD_DRAFT, WD_CONFLICT, WD_IO, WD_UNCERTAIN };
static inline enum wd_save_result wd_save(struct wd_draft *d,
    enum wp_source *source,const struct wd_storage *storage)
{
    if(!d||!d->active||d->armed||!source||!storage||
       !storage->claim||!storage->release)return WD_BAD_DRAFT;
    if(*source!=WP_PRIMARY&&*source!=WP_RECOVERED&&*source!=WP_ABSENT)
        return WD_BAD_DRAFT;
    uint8_t check[WP_LIMIT];
    if(!wp_encode(&d->list,check,sizeof check)||
       !wp_encode(&d->original,check,sizeof check))return WD_BAD_DRAFT;
    int claim=storage->claim(storage->ctx);
    if(claim!=1)return claim<0?WD_UNCERTAIN:WD_BUSY;
    int changed=!wp_equal(&d->list,&d->original);
    enum wp_io result=wp_save(&d->list,&d->original,*source);
    if(storage->release(storage->ctx)!=1)return WD_UNCERTAIN;
    if(result==WP_OK){
        if(changed||*source==WP_ABSENT)*source=WP_PRIMARY;
        d->original=d->list;
    }
    return result==WP_OK?WD_SAVED:result==WP_CONFLICT?WD_CONFLICT:
        result==WP_INVALID?WD_BAD_DRAFT:WD_IO;
}
#endif
