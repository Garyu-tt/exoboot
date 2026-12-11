/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_RECOVERY_H
#define EXO_NYX_RECOVERY_H
#include <stddef.h>
#include <stdint.h>
#include "profile_paths.h"
#define EXO_NYX_BACKUP_COUNT 100
#define EXO_NYX_ACTIVE (-1)
#define EXO_NYX_NONE (-2)
#define EXO_NYX_MIN_SIZE 0xa0u
#define EXO_NYX_MAX_SIZE (16u*1024u*1024u)
/* Legacy images have no trusted digest. This is a structural check only. */
static inline int exo_nyx_valid(const uint8_t *p,size_t n){
    return p&&n>=EXO_NYX_MIN_SIZE&&n<=EXO_NYX_MAX_SIZE&&
        p[0x98]=='G'&&p[0x99]=='C'&&p[0x9a]=='T'&&p[0x9b]=='C'&&
        p[0x9c]>='0'&&p[0x9c]<='9'&&
        p[0x9d]>='0'&&p[0x9d]<='9'&&
        p[0x9e]>='0'&&p[0x9e]<='9'&&exo_nyx_profile_matches(EXO_STORAGE_PROFILE,p,n);
}
/* Loader callback returns an owned, fully read and checked buffer or NULL.
 * Search fixed Exoboot paths only; never promote a staged candidate here.
 * Highest slot first (not a timestamp ordering if slots have been reused).
 * No FAT writes or rename operations are performed. */
typedef void *(*exo_nyx_load_fn)(void *,int);
static inline void *exo_nyx_select(void *ctx,exo_nyx_load_fn load,int *slot){
    *slot=EXO_NYX_NONE;
    void *p=load(ctx,EXO_NYX_ACTIVE);
    if(p){*slot=EXO_NYX_ACTIVE;return p;}
    for(int i=EXO_NYX_BACKUP_COUNT-1;i>=0;i--){
        p=load(ctx,i);
        if(p){*slot=i;return p;}
    }
    return NULL;
}
#endif
