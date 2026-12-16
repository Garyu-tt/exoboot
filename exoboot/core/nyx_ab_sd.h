/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_SD_H
#define EXO_NYX_AB_SD_H
#include "nyx_ab.h"
#include "nyx_boot_sd.h"
static inline const char *ab_image(unsigned slot){return slot?EXO_AB_B:EXO_AB_A;}
static inline const char *ab_meta(unsigned slot){return slot?EXO_AB_META1:EXO_AB_META0;}
/* Missing/torn data can be distinguished from a transport error.
 * An unreadable newer record is not evidence that an older record is current. */
enum ab_read_result { AB_READ_MISSING, AB_READ_COMPLETE, AB_READ_TORN, AB_READ_IO };
static inline enum ab_read_result ab_read(unsigned slot,struct ab_state *out){
    FIL f;UINT got=0;FRESULT fr=f_open(&f,ab_meta(slot),FA_READ);
    if(fr==FR_NO_FILE||fr==FR_NO_PATH)return AB_READ_MISSING;
    if(fr!=FR_OK)return AB_READ_IO;
    int exact=f_size(&f)==sizeof *out;
    if(exact)fr=f_read(&f,out,sizeof *out,&got);
    FRESULT cl=f_close(&f);
    if(fr!=FR_OK||cl!=FR_OK)return AB_READ_IO;
    if(!exact)return AB_READ_TORN;
    if(got!=sizeof *out)return AB_READ_IO;
    return ab_valid(out)?AB_READ_COMPLETE:AB_READ_TORN;
}
/* -1 absent (legacy), -2 invalid or ambiguous, -3 I/O uncertain. */
static inline int ab_load(struct ab_state r[2]){
    memset(r,0,2*sizeof *r);
    enum ab_read_result a=ab_read(0,&r[0]),b=ab_read(1,&r[1]);
    if(a!=AB_READ_COMPLETE)memset(&r[0],0,sizeof *r);
    if(b!=AB_READ_COMPLETE)memset(&r[1],0,sizeof *r);
    if(a==AB_READ_IO||b==AB_READ_IO)return -3;
    int i=ab_latest(&r[0],&r[1]);
    return i==-1&&(a||b)?-2:i;
}
static inline int ab_store(unsigned slot,const struct ab_state *s){
    if(slot>1||!ab_valid(s))return 0;
    FIL f;UINT put=0;
    FRESULT fr=f_open(&f,ab_meta(slot),FA_WRITE|FA_CREATE_ALWAYS);
    if(fr!=FR_OK)return 0;
    fr=f_write(&f,s,sizeof *s,&put);
    if(fr==FR_OK&&put==sizeof *s)fr=f_sync(&f);
    FRESULT cl=f_close(&f);struct ab_state check;
    return fr==FR_OK&&cl==FR_OK&&put==sizeof *s&&ab_read(slot,&check)==AB_READ_COMPLETE&&
        !memcmp(s,&check,sizeof check);
}
/* Compare-and-commit under the existing serialized SD owner. The newest
 * record must still match the caller's observation. This is not a lock. */
static inline int ab_commit(unsigned index,const struct ab_state *before,
    const struct ab_state *next){
    struct ab_state r[2],v;
    if(index>1||!ab_valid(before)||!ab_valid(next)||before->seq==UINT32_MAX||
       next->seq!=before->seq+1)return 0;
    int legal=(ab_arm(&v,before,next->digest[1-before->good])&&!memcmp(&v,next,sizeof v))||
       (ab_attempt(&v,before)&&!memcmp(&v,next,sizeof v))||
       (ab_rollback(&v,before)&&!memcmp(&v,next,sizeof v))||
       (ab_confirm(&v,before,before)&&!memcmp(&v,next,sizeof v));
    if(!legal||ab_load(r)!=(int)index||memcmp(&r[index],before,sizeof *before))return 0;
    return ab_store(1-index,next);
}
/* Isolate the desktop-only transition. Keep the production journal
 * validator and its accepted transitions unchanged. Both trial markers
 * remain set only for an attempt. All other operations use ab_commit. */
static inline int ab_commit_once(unsigned index,const struct ab_state *before,
    const struct ab_state *next){
    if(index>1||!before||!next)return 0;
    if(before->trial==AB_NONE||next->trial==AB_NONE)
        return ab_commit(index,before,next);
    struct ab_state expected,r[2];
    if(!ab_attempt_once(&expected,before)||memcmp(&expected,next,sizeof expected)||
       ab_load(r)!=(int)index||memcmp(&r[index],before,sizeof *before))return 0;
    return ab_store(1-index,next);
}
#endif
