/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MACHINE_PROFILE_STORE_H
#define EXO_MACHINE_PROFILE_STORE_H
#include "machine_profile_draft.h"
#include "../../../../bootloader/skrillex_handoff.h"
#include <storage/config_commit.h>

#define EXO_MP_LIMIT 1024u
#define EXO_MP_PATH_CAP 112u
struct exo_mp_snapshot {
    size_t size;
    char bytes[EXO_MP_LIMIT];
};
enum exo_mp_result {
    EXO_MP_OK, EXO_MP_INVALID, EXO_MP_CONFLICT, EXO_MP_IO,
    EXO_MP_BUSY, EXO_MP_UNCERTAIN
};
struct exo_mp_storage {
    void *ctx;
    int (*claim)(void *);
    int (*release)(void *);
};

/* The suffix namespace is reserved for editor transactions. Never treat
 * an incomplete stage as a committed profile. */
static inline int exo_mp_paths(const char *path, char *stage, char *backup)
{
    if (!skr_machine_path_ok(path)) return 0;
    size_t n = strlen(path);
    if (n + sizeof ".exo.tmp" > EXO_MP_PATH_CAP) return 0;
    memcpy(stage, path, n);
    memcpy(stage+n, ".exo.tmp", sizeof ".exo.tmp");
    memcpy(backup, path, n);
    memcpy(backup+n, ".exo.bak", sizeof ".exo.bak");
    return 1;
}
static inline int exo_mp_valid(const struct exo_mp_snapshot *s)
{
    struct exo_machine_profile_draft d;
    return s && s->size <= EXO_MP_LIMIT &&
        exo_machine_profile_parse(s->bytes,s->size,&d)==EXO_MACHINE_DRAFT;
}
static inline int exo_mp_equal(const struct exo_mp_snapshot *a,
                               const struct exo_mp_snapshot *b)
{
    return a->size <= EXO_MP_LIMIT && a->size == b->size &&
        !memcmp(a->bytes,b->bytes,a->size);
}
/* Complete read, including a one-byte overflow probe. */
static inline enum exo_mp_result exo_mp_read(const char *path,
                                            struct exo_mp_snapshot *out)
{
    FIL f;
    char bytes[EXO_MP_LIMIT+1];
    UINT n=0;
    if(f_open(&f,path,FA_READ)!=FR_OK)return EXO_MP_IO;
    FRESULT r=f_read(&f,bytes,sizeof bytes,&n),close=f_close(&f);
    if(r!=FR_OK||close!=FR_OK)return EXO_MP_IO;
    struct exo_machine_profile_draft d;
    if(n>EXO_MP_LIMIT||exo_machine_profile_parse(bytes,n,&d)!=EXO_MACHINE_DRAFT)
        return EXO_MP_INVALID;
    out->size=n;
    memcpy(out->bytes,bytes,n);
    return EXO_MP_OK;
}
/* Requires exclusive mounted filesystem from comparison through readback.
 * A missing primary is deliberately not repaired here: the existing
 * launcher has no recovery reader. Recovery is a separate qualification. */
static inline enum exo_mp_result exo_mp_save_owned(const char *path,
    const struct exo_mp_snapshot *baseline,const struct exo_mp_snapshot *draft)
{
    char stage[EXO_MP_PATH_CAP],backup[EXO_MP_PATH_CAP];
    if(!exo_mp_paths(path,stage,backup)||!exo_mp_valid(baseline)||!exo_mp_valid(draft))
        return EXO_MP_INVALID;
    struct exo_mp_snapshot current;
    enum exo_mp_result r=exo_mp_read(path,&current);
    if(r!=EXO_MP_OK)return r;
    if(!exo_mp_equal(&current,baseline))return EXO_MP_CONFLICT;
    if(exo_mp_equal(&current,draft))return EXO_MP_OK;
    /* Do not overwrite an unexpected non-profile backup. */
    FRESULT stat=f_stat(backup,NULL);
    if(stat==FR_OK){
        if(exo_mp_read(backup,&current)!=EXO_MP_OK)return EXO_MP_CONFLICT;
    }else if(!exo_config_missing(stat))return EXO_MP_IO;
    /* A leftover stage is reserved for investigation, not silently deleted. */
    stat=f_stat(stage,NULL);
    if(stat==FR_OK)return EXO_MP_CONFLICT;
    if(!exo_config_missing(stat))return EXO_MP_IO;
    FIL f;UINT n=0;
    if(f_open(&f,stage,FA_WRITE|FA_CREATE_NEW)!=FR_OK)return EXO_MP_IO;
    FRESULT write=f_write(&f,draft->bytes,(UINT)draft->size,&n);
    FRESULT sync=f_sync(&f),close=f_close(&f);
    if(write!=FR_OK||n!=draft->size||sync!=FR_OK||close!=FR_OK)
        return EXO_MP_UNCERTAIN;
    if(exo_mp_read(stage,&current)!=EXO_MP_OK||!exo_mp_equal(&current,draft))
        return EXO_MP_UNCERTAIN;
    if(exo_config_commit(path,stage,backup))return EXO_MP_UNCERTAIN;
    if(exo_mp_read(path,&current)!=EXO_MP_OK||!exo_mp_equal(&current,draft))
        return EXO_MP_UNCERTAIN;
    if(exo_mp_read(backup,&current)!=EXO_MP_OK||!exo_mp_equal(&current,baseline))
        return EXO_MP_UNCERTAIN;
    return EXO_MP_OK;
}
/* Caller retains the baseline on every error and must revalidate after
 * uncertainty. Release failure always dominates the transaction result. */
static inline enum exo_mp_result exo_mp_save(const char *path,
    const struct exo_mp_snapshot *baseline,const struct exo_mp_snapshot *draft,
    const struct exo_mp_storage *storage)
{
    char stage[EXO_MP_PATH_CAP],backup[EXO_MP_PATH_CAP];
    if(!storage||!storage->claim||!storage->release||
       !exo_mp_paths(path,stage,backup)||!exo_mp_valid(baseline)||!exo_mp_valid(draft))
        return EXO_MP_INVALID;
    int claim=storage->claim(storage->ctx);
    if(claim!=1)return claim<0?EXO_MP_UNCERTAIN:EXO_MP_BUSY;
    enum exo_mp_result r=exo_mp_save_owned(path,baseline,draft);
    if(storage->release(storage->ctx)!=1)return EXO_MP_UNCERTAIN;
    return r;
}
#endif
