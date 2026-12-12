/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_SD_H
#define EXO_NYX_AB_SD_H
#include "nyx_ab.h"
#include "nyx_boot_sd.h"
static inline const char *ab_image(unsigned slot){return slot?EXO_AB_B:EXO_AB_A;}
static inline const char *ab_meta(unsigned slot){return slot?EXO_AB_META1:EXO_AB_META0;}
/* -1 absent (legacy), -2 invalid, otherwise newest complete record. */
static inline int ab_load(struct ab_state r[2]){
    memset(r,0,2*sizeof *r);
    int a=nb_read(ab_meta(0),&r[0],sizeof *r),b=nb_read(ab_meta(1),&r[1],sizeof *r);
    if(a!=1)memset(&r[0],0,sizeof *r);
    if(b!=1)memset(&r[1],0,sizeof *r);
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
    return fr==FR_OK&&cl==FR_OK&&put==sizeof *s&&nb_read(ab_meta(slot),&check,sizeof check)==1&&
        ab_valid(&check)&&!memcmp(s,&check,sizeof check);
}
#endif
