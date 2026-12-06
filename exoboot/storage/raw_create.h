/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_RAW_CREATE_H
#define EXO_RAW_CREATE_H
#include <stdint.h>
#include <libs/fatfs/ff.h>
#include "image_path.h"
#include <string.h>
#define EXO_RAW_CREATE_MAX UINT64_C(4294966784)
#define EXO_RAW_CHUNK 65536u
enum exo_create_result { EXO_CREATE_OK=0,EXO_CREATE_INVALID=-1,
    EXO_CREATE_OPEN=-2,EXO_CREATE_PARTIAL=-3,EXO_CREATE_CANCELLED=-4 };
typedef int (*exo_create_progress)(void *,uint64_t,uint64_t);
/* Create a NEW zero-filled RAW/IMG in the isolated disk directory.
 * Caller owns mounted filesystem, aligned scratch and explicit user consent.
 * Progress callback must not modify scratch or filesystem state.
 * No implicit directory creation, overwrite, unlink, or physical media access.
 * An error/cancel after open may leave a partial file; caller must identify
 * and explicitly remove it. A successful result requires sync AND close.
 * The FAT32-compatible ceiling is deliberate, including on exFAT. */
static inline int exo_raw_create(const char *path,uint64_t bytes,int consent,
    void *scratch,size_t capacity,exo_create_progress progress,void *ctx)
{
    if(!consent||exo_image_path(path)!=EXO_IMAGE_RAW||!scratch||
       capacity<512||!bytes||bytes%512||bytes>EXO_RAW_CREATE_MAX||
       (uint64_t)(FSIZE_t)bytes!=bytes)return EXO_CREATE_INVALID;
    size_t chunk=capacity>EXO_RAW_CHUNK?EXO_RAW_CHUNK:capacity;
    chunk-=chunk%512;
    if(progress&&progress(ctx,0,bytes))return EXO_CREATE_CANCELLED;
    FIL f;
    if(f_open(&f,path,FA_WRITE|FA_CREATE_NEW)!=FR_OK)return EXO_CREATE_OPEN;
    memset(scratch,0,chunk);
    uint64_t written=0;
    int rc=EXO_CREATE_OK;
    while(written<bytes){
        UINT n=(UINT)(bytes-written<chunk?bytes-written:chunk),done=0;
        if(f_write(&f,scratch,n,&done)!=FR_OK||done!=n){
            rc=EXO_CREATE_PARTIAL;break;
        }
        written+=n;
        if(progress&&progress(ctx,written,bytes)){rc=EXO_CREATE_CANCELLED;break;}
    }
    if(rc==EXO_CREATE_OK&&((uint64_t)f_size(&f)!=bytes||f_sync(&f)!=FR_OK))
        rc=EXO_CREATE_PARTIAL;
    if(f_close(&f)!=FR_OK)rc=EXO_CREATE_PARTIAL;
    return rc;
}
#endif
