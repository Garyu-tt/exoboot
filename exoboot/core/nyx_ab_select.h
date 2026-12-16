/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_SELECT_H
#define EXO_NYX_AB_SELECT_H
#include "nyx_ab.h"
/* Images are opaque verified handles owned by the caller. No image is
 * returned for trial execution until its attempt is durably acknowledged. */
struct ab_boot_ops {
    int (*load)(struct ab_state [2]);
    void *(*read)(unsigned,const uint8_t *);
    void (*release)(void *);
    int (*commit)(unsigned,const struct ab_state *,const struct ab_state *);
};
enum ab_boot_policy { AB_BOOT_LEGACY, AB_BOOT_ONCE, AB_BOOT_CONFIRMED_ONLY };
static inline void *ab_boot_select_policy(const struct ab_boot_ops *ops,
    struct ab_state *handoff,unsigned *boot_slot,enum ab_boot_policy policy){
    if(!handoff||!boot_slot)return NULL;
    memset(handoff,0,sizeof *handoff);*boot_slot=AB_NONE;
    if(!ops||!ops->load||!ops->read||!ops->release||!ops->commit)return NULL;
    struct ab_state r[2],next;
    int i=ops->load(r);
    if(i<0||i>1||!ab_valid(&r[i]))return NULL;
    struct ab_state *s=&r[i];
    void *good=ops->read(s->good,s->digest[s->good]);
    if(!good)return NULL;
    *boot_slot=s->good;
    if(policy!=AB_BOOT_LEGACY&&policy!=AB_BOOT_ONCE)return good;
    if(s->trial!=AB_NONE){
        if(policy==AB_BOOT_ONCE?ab_attempt_once(&next,s):ab_attempt(&next,s)){
            void *p=ops->read(s->trial,s->digest[s->trial]);
            if(p){
                if(ops->commit(i,s,&next)==1){
                    ops->release(good);*handoff=next;*boot_slot=s->trial;return p;
                }
                ops->release(p);
                /* Uncertain commit: never issue a second mutation. */
                return good;
            }
        }
        if(ab_rollback(&next,s))ops->commit(i,s,&next);
    }
    return good;
}
static inline void *ab_boot_select(const struct ab_boot_ops *ops,
    struct ab_state *handoff,unsigned *boot_slot){
    return ab_boot_select_policy(ops,handoff,boot_slot,AB_BOOT_LEGACY);
}
#endif
