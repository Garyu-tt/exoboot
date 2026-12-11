/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_STORE_H
#define EXO_IPMI_STORE_H
#include "ipmi_record.h"
#include <storage/config_commit.h>
#define IM_PATH "exoboot/ipmi.cfg"
#define IM_STAGE "exoboot/ipmi.tmp"
#define IM_BACKUP "exoboot/ipmi.bak"
enum im_io { IM_IO_OK, IM_IO_MISSING, IM_IO_INVALID, IM_IO_ERROR };
/* Caller owns mounted, exclusively accessed filesystem. No activation. */
static inline enum im_io im_read_file(const char *path,struct im_settings *out)
{
    FIL fp;UINT n=0;uint8_t b[IM_RECORD_SIZE+1];
    FRESULT r=f_open(&fp,path,FA_READ);
    if(exo_config_missing(r))return IM_IO_MISSING;
    if(r!=FR_OK)return IM_IO_ERROR;
    r=f_read(&fp,b,sizeof b,&n);
    FRESULT close=f_close(&fp);
    if(r!=FR_OK||close!=FR_OK)return IM_IO_ERROR;
    return im_decode(out,b,n)?IM_IO_OK:IM_IO_INVALID;
}
static inline enum im_io im_load(struct im_settings *out,int backup)
{
    enum im_io r=im_read_file(backup?IM_BACKUP:IM_PATH,out);
    if(!backup&&r==IM_IO_MISSING)r=im_read_file(IM_BACKUP,out);
    return r;
}
enum im_boot_source { IM_BOOT_NOT_READ, IM_BOOT_PRIMARY, IM_BOOT_BACKUP,
    IM_BOOT_DEFAULT_MISSING, IM_BOOT_DEFAULT_INVALID, IM_BOOT_DEFAULT_IO };
/* Startup is read-only. Fail closed to local defaults on any invalid or
 * unreadable committed record. Backup is eligible only if primary absent.
 * No staging read, recovery rename, service enable or account creation. */
static inline enum im_boot_source im_boot_load(struct im_settings *out,int mounted)
{
    if(!out)return IM_BOOT_DEFAULT_IO;
    struct im_settings d={.hostname="exoboot",.port=443};
    enum im_boot_source source=IM_BOOT_DEFAULT_IO;
    if(mounted){
        enum im_io r=im_read_file(IM_PATH,&d);
        source=IM_BOOT_PRIMARY;
        if(r==IM_IO_MISSING){
            r=im_read_file(IM_BACKUP,&d);
            source=IM_BOOT_BACKUP;
        }
        if(r!=IM_IO_OK){
            source=r==IM_IO_MISSING?IM_BOOT_DEFAULT_MISSING:
                r==IM_IO_INVALID?IM_BOOT_DEFAULT_INVALID:IM_BOOT_DEFAULT_IO;
        }
    }
    *out=d;return source;
}
static inline enum im_io im_save(const struct im_settings *d)
{
    uint8_t b[IM_RECORD_SIZE];struct im_settings old;
    if(!im_encode(d,b))return IM_IO_INVALID;
    /* Never replace a corrupt canonical record or ambiguous I/O state. */
    enum im_io r=im_read_file(IM_PATH,&old);
    if(r==IM_IO_MISSING)r=im_read_file(IM_BACKUP,&old);
    if(r!=IM_IO_OK&&r!=IM_IO_MISSING)return r;
    if(exo_config_recover(IM_PATH,IM_BACKUP))return IM_IO_ERROR;
    FIL fp;UINT n=0;
    if(f_open(&fp,IM_STAGE,FA_WRITE|FA_CREATE_ALWAYS)!=FR_OK)return IM_IO_ERROR;
    FRESULT write=f_write(&fp,b,sizeof b,&n);
    FRESULT sync=f_sync(&fp),close=f_close(&fp);
    if(write!=FR_OK||n!=sizeof b||sync!=FR_OK||close!=FR_OK)return IM_IO_ERROR;
    if(im_read_file(IM_STAGE,&old)!=IM_IO_OK)return IM_IO_ERROR;
    uint8_t check[IM_RECORD_SIZE];
    if(!im_encode(&old,check)||memcmp(b,check,sizeof b))return IM_IO_ERROR;
    return exo_config_commit(IM_PATH,IM_STAGE,IM_BACKUP)?IM_IO_ERROR:IM_IO_OK;
}
#endif
