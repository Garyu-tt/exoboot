/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_PROFILES_STORE_H
#define EXO_WLAN_PROFILES_STORE_H
#include "wlan_profiles.h"
#include <storage/config_commit.h>
#define WP_PATH "exoboot/wlan-profiles.cfg"
enum wp_io { WP_OK,WP_MISSING,WP_INVALID,WP_ERROR };
/* Explicit read only, caller already owns filesystem. No fallback,
 * creation, credential lookup, or network activation. */
static inline enum wp_io wp_read(struct wp_list *out)
{
    if(!out)return WP_INVALID;
    FIL fp;UINT n=0;uint8_t b[WP_LIMIT+1];
    FRESULT r=f_open(&fp,WP_PATH,FA_READ);
    if(exo_config_missing(r))return WP_MISSING;
    if(r!=FR_OK)return WP_ERROR;
    r=f_read(&fp,b,sizeof b,&n);
    FRESULT close=f_close(&fp);
    if(r!=FR_OK||close!=FR_OK)return WP_ERROR;
    return wp_decode(out,b,n)?WP_OK:WP_INVALID;
}
#endif
