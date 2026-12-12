/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_UPDATE_H
#define EXO_MEAPI_UPDATE_H
#include <stdint.h>
enum ma_act_result {
    ACT_OK=0, ACT_SD_ERROR=1, ACT_NO_CANDIDATE=2, ACT_IMAGE_INVALID=3,
    ACT_NO_MEMORY=4, ACT_READ_FAILED=5, ACT_HASH_FAILED=6,
    ACT_HASH_MISMATCH=7, ACT_NO_ACTIVE=8, ACT_BACKUP_PATH=9,
    ACT_BACKUP_FAILED=10, ACT_PROMOTE_FAILED=11, ACT_VERIFY_FAILED=12,
    ACT_ROLLBACK_FAILED=13, ACT_BUSY=14, ACT_VERIFY_OLD_FAILED=15, ACT_BOOT_TRACKED=16
};
struct ma_act_report { uint32_t code, detail; };
/* The adapter maps FAT status to absent, occupied or unreadable.
 * Directory existence must be verified independently. */
enum ma_backup_state { MA_BACKUP_ABSENT, MA_BACKUP_OCCUPIED, MA_BACKUP_UNREADABLE };
typedef enum ma_backup_state (*ma_backup_fn)(void *,unsigned);
static inline int ma_find_backup(void *ctx,ma_backup_fn stat,unsigned *slot){
    if(!stat||!slot)return 0;
    for(unsigned i=0;i<100;i++){
        enum ma_backup_state state=stat(ctx,i);
        if(state==MA_BACKUP_ABSENT){*slot=i;return 1;}
        if(state!=MA_BACKUP_OCCUPIED)return 0;
    }
    return 0;
}
/* Paths and I/O are owned by the firmware adapter; no arbitrary host paths.
 * All checks precede rename. A failure never unlinks the recovery copy.
 * No claim of FAT power-loss atomicity. */
typedef unsigned (*ma_rename_fn)(void *,const char *,const char *);
typedef struct ma_act_report (*ma_check_fn)(void *,const char *);
static inline struct ma_act_report ma_result(unsigned code,unsigned detail){
    struct ma_act_report r={code,detail};return r;
}
static inline struct ma_act_report ma_promote(void *ctx,ma_rename_fn move,
        ma_check_fn verify_new,ma_check_fn verify_old,const char *active,
        const char *candidate,const char *backup){
    unsigned rc=move(ctx,active,backup);
    if(rc)return ma_result(ACT_BACKUP_FAILED,rc);
    rc=move(ctx,candidate,active);
    if(rc){
        unsigned restore=move(ctx,backup,active);
        if(restore)return ma_result(ACT_ROLLBACK_FAILED,restore);
        struct ma_act_report old=verify_old(ctx,active);
        if(old.code)return ma_result(ACT_VERIFY_OLD_FAILED,old.detail);
        return ma_result(ACT_PROMOTE_FAILED,rc);
    }
    struct ma_act_report v=verify_new(ctx,active);
    if(v.code){
        rc=move(ctx,active,candidate);
        if(rc)return ma_result(ACT_ROLLBACK_FAILED,rc);
        rc=move(ctx,backup,active);
        if(rc)return ma_result(ACT_ROLLBACK_FAILED,rc);
        struct ma_act_report old=verify_old(ctx,active);
        if(old.code)return ma_result(ACT_VERIFY_OLD_FAILED,old.detail);
        return ma_result(ACT_VERIFY_FAILED,(v.code<<16)|(v.detail&0xffffu));
    }
    return ma_result(ACT_OK,0);
}
#endif
