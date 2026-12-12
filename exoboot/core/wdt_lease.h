/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WDT_LEASE_H
#define EXO_WDT_LEASE_H
#include <stdint.h>
enum wd_owner { WD_OWNER_NONE, WD_OWNER_USB, WD_OWNER_BOOT };
struct wd_lease { uint32_t epoch; enum wd_owner owner; unsigned quarantined; };
/* Cooperative ownership within a single runtime. Neither a hardware lock
 * nor evidence of reset recovery. Epoch must not wrap; no forced release. */
static inline uint32_t wd_acquire(struct wd_lease *l,enum wd_owner owner){
    if(!l||l->quarantined||l->owner!=WD_OWNER_NONE||l->epoch==UINT32_MAX||
       (owner!=WD_OWNER_USB&&owner!=WD_OWNER_BOOT))return 0;
    l->owner=owner;return ++l->epoch;
}
static inline int wd_held(const struct wd_lease *l,enum wd_owner owner,uint32_t token){
    return l&&!l->quarantined&&token&&l->epoch==token&&l->owner==owner&&
        (owner==WD_OWNER_USB||owner==WD_OWNER_BOOT);
}
static inline int wd_release(struct wd_lease *l,enum wd_owner owner,uint32_t token){
    if(!wd_held(l,owner,token))return 0;
    l->owner=WD_OWNER_NONE;return 1;
}
static inline int wd_quarantine(struct wd_lease *l,enum wd_owner owner,uint32_t token){
    if(!wd_held(l,owner,token))return 0;
    l->quarantined=1;return 1;
}
#endif
