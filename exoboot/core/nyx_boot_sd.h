/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_BOOT_SD_H
#define EXO_NYX_BOOT_SD_H
#include "nyx_boot_state.h"
#include "profile_paths.h"
#include <libs/fatfs/ff.h>
#define NB_MANIFEST EXO_BOOT_MANIFEST
static inline const char *nb_path(int slot){
    return slot?EXO_BOOT_JOURNAL1:EXO_BOOT_JOURNAL0;
}
/* 0 missing, 1 complete, -1 unreadable or malformed. */
static inline int nb_read(const char *path,void *buf,unsigned len){
    FIL f;UINT got=0;FRESULT fr=f_open(&f,path,FA_READ);
    if(fr==FR_NO_FILE||fr==FR_NO_PATH)return 0;
    if(fr!=FR_OK)return -1;
    fr=f_size(&f)==len?f_read(&f,buf,len,&got):FR_INVALID_PARAMETER;
    FRESULT cl=f_close(&f);
    return fr==FR_OK&&cl==FR_OK&&got==len?1:-1;
}
/* -1 initial empty, -2 unusable journal, 0/1 newest intact slot. */
static inline int nb_load(struct nb_state records[2]){
    memset(records,0,2*sizeof *records);
    int a=nb_read(nb_path(0),&records[0],sizeof *records);
    int b=nb_read(nb_path(1),&records[1],sizeof *records);
    if(a!=1)memset(&records[0],0,sizeof *records);
    if(b!=1)memset(&records[1],0,sizeof *records);
    int i=nb_latest(&records[0],&records[1]);
    if(i==-1&&(a||b))return -2;
    return i;
}
static inline int nb_store(int slot,const struct nb_state *s){
    FIL f;UINT put=0;FRESULT fr=f_open(&f,nb_path(slot),FA_WRITE|FA_CREATE_ALWAYS);
    if(fr!=FR_OK)return 0;
    fr=f_write(&f,s,sizeof *s,&put);
    if(fr==FR_OK&&put==sizeof *s)fr=f_sync(&f);
    FRESULT cl=f_close(&f);
    struct nb_state check;
    return fr==FR_OK&&cl==FR_OK&&put==sizeof *s&&
           nb_read(nb_path(slot),&check,sizeof check)==1&&
           nb_valid(&check)&&!memcmp(&check,s,sizeof check);
}
#endif
