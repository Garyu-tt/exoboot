/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_PROFILES_STORE_H
#define EXO_WLAN_PROFILES_STORE_H
#include "wlan_profiles.h"
#include <storage/config_commit.h>
#define WP_PATH "0:/exoboot/wlan-profiles.cfg"
#define WP_STAGE "0:/exoboot/wlan-profiles.tmp"
#define WP_BACKUP "0:/exoboot/wlan-profiles.bak"
enum wp_io { WP_OK,WP_MISSING,WP_INVALID,WP_ERROR,WP_CONFLICT };
enum wp_source { WP_ABSENT,WP_PRIMARY,WP_RECOVERED };
/* Explicit read only, caller already owns filesystem. No fallback,
 * creation, credential lookup, or network activation. */
static inline enum wp_io wp_read_path(const char *path,struct wp_list *out)
{
    if(!out)return WP_INVALID;
    FIL fp;UINT n=0;uint8_t b[WP_LIMIT+1];
    FRESULT r=f_open(&fp,path,FA_READ);
    if(exo_config_missing(r))return WP_MISSING;
    if(r!=FR_OK)return WP_ERROR;
    r=f_read(&fp,b,sizeof b,&n);
    FRESULT close=f_close(&fp);
    if(r!=FR_OK||close!=FR_OK)return WP_ERROR;
    return wp_decode(out,b,n)?WP_OK:WP_INVALID;
}
static inline enum wp_io wp_read(struct wp_list *out)
{return wp_read_path(WP_PATH,out);}
/* Read committed public metadata, never staging. Return source only on
 * successful parse or confirmed absence. Caller serializes filesystem I/O. */
static inline enum wp_io wp_committed(struct wp_list *out,enum wp_source *source)
{
    if(!out||!source)return WP_INVALID;
    enum wp_io r=wp_read_path(WP_PATH,out);
    if(r==WP_OK){*source=WP_PRIMARY;return r;}
    if(r!=WP_MISSING)return r;
    r=wp_read_path(WP_BACKUP,out);
    if(r==WP_OK)*source=WP_RECOVERED;
    else if(r==WP_MISSING)*source=WP_ABSENT;
    return r;
}
static inline int wp_equal(const struct wp_list *a,const struct wp_list *b)
{
    uint8_t x[WP_LIMIT],y[WP_LIMIT];
    size_t nx=wp_encode(a,x,sizeof x),ny=wp_encode(b,y,sizeof y);
    return nx&&nx==ny&&!memcmp(x,y,nx);
}
/* Optimistic comparison of original snapshot and source. This is NOT
 * authenticated storage or protection against malicious rollback.
 * Caller must own mounted filesystem exclusively from comparison to
 * commit; no simultaneous host mass-storage writes. */
static inline enum wp_io wp_save(const struct wp_list *draft,
    const struct wp_list *baseline,enum wp_source expected)
{
    uint8_t b[WP_LIMIT];
    size_t size=wp_encode(draft,b,sizeof b);
    if(!size||!baseline||(expected!=WP_ABSENT&&expected!=WP_PRIMARY&&expected!=WP_RECOVERED)||
       (expected==WP_ABSENT&&baseline->count))return WP_INVALID;
    struct wp_list current={0};enum wp_source source=WP_ABSENT;
    enum wp_io r=wp_committed(&current,&source);
    if(r!=WP_OK&&r!=WP_MISSING)return r;
    if(source!=expected||!wp_equal(&current,baseline))return WP_CONFLICT;
    if(r==WP_OK&&wp_equal(&current,draft))return WP_OK;
    if(exo_config_recover(WP_PATH,WP_BACKUP))return WP_ERROR;
    FIL fp;UINT n=0;
    if(f_open(&fp,WP_STAGE,FA_WRITE|FA_CREATE_ALWAYS)!=FR_OK)return WP_ERROR;
    FRESULT write=f_write(&fp,b,(UINT)size,&n);
    FRESULT sync=f_sync(&fp),close=f_close(&fp);
    if(write!=FR_OK||n!=size||sync!=FR_OK||close!=FR_OK)return WP_ERROR;
    if(wp_read_path(WP_STAGE,&current)!=WP_OK||!wp_equal(&current,draft))return WP_ERROR;
    return exo_config_commit(WP_PATH,WP_STAGE,WP_BACKUP)?WP_ERROR:WP_OK;
}
#endif
