/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_PROFILE_PATHS_H
#define EXO_PROFILE_PATHS_H
#include "storage_profile.h"
#include <stddef.h>
#include <stdint.h>
#define EXO_NYX_PROFILE_OFFSET 0x9fu
#define EXO_NYX_SAFE_TAG 0x53u
#define EXO_NYX_NATIVE_TAG 0x4eu
#if EXO_STORAGE_PROFILE == EXO_PROFILE_SAFE
#define EXO_NYX_TAG EXO_NYX_SAFE_TAG
#define EXO_AB_A "bootloader/sys/exoboot-safe-nyx-a.bin"
#define EXO_AB_B "bootloader/sys/exoboot-safe-nyx-b.bin"
#define EXO_AB_META0 "exoboot/safe-nyx-ab.0"
#define EXO_AB_META1 "exoboot/safe-nyx-ab.1"
#define EXO_NYX_PATH "bootloader/sys/exoboot-safe-nyx.bin"
#define EXO_NYX_STAGE "exoboot/safe-usb-nyx.bin"
#define EXO_NYX_PART "exoboot/safe-usb-nyx.part"
#define EXO_NYX_BACKUP "exoboot/fallback/safe-usb-nyx-prev-00.bin"
#define EXO_BOOT_MANIFEST "exoboot/safe-nyx-boot.sha256"
#define EXO_BOOT_JOURNAL0 "exoboot/safe-nyx-boot.0"
#define EXO_BOOT_JOURNAL1 "exoboot/safe-nyx-boot.1"
#else
#define EXO_NYX_TAG EXO_NYX_NATIVE_TAG
#define EXO_AB_A "bootloader/sys/exoboot-nyx-a.bin"
#define EXO_AB_B "bootloader/sys/exoboot-nyx-b.bin"
#define EXO_AB_META0 "exoboot/nyx-ab.0"
#define EXO_AB_META1 "exoboot/nyx-ab.1"
#define EXO_NYX_PATH "bootloader/sys/exoboot-nyx.bin"
#define EXO_NYX_STAGE "exoboot/usb-nyx.bin"
#define EXO_NYX_PART "exoboot/usb-nyx.part"
#define EXO_NYX_BACKUP "exoboot/fallback/usb-nyx-prev-00.bin"
#define EXO_BOOT_MANIFEST "exoboot/nyx-boot.sha256"
#define EXO_BOOT_JOURNAL0 "exoboot/nyx-boot.0"
#define EXO_BOOT_JOURNAL1 "exoboot/nyx-boot.1"
#endif
/* Legacy untagged Nyx is accepted only by Native. Tags classify builds;
 * they are not signatures or protection against modified binaries. */
static inline int exo_nyx_profile_matches(unsigned profile,const uint8_t *p,size_t n){
    if(!p||n<=EXO_NYX_PROFILE_OFFSET)return 0;
    unsigned tag=p[EXO_NYX_PROFILE_OFFSET];
    return (profile==EXO_PROFILE_SAFE&&tag==EXO_NYX_SAFE_TAG)||
           (profile==EXO_PROFILE_NATIVE&&(tag==EXO_NYX_NATIVE_TAG||tag==0));
}
static inline int exo_nyx_backup_path(char *p,size_t n,unsigned slot){
    if(!p||n<sizeof EXO_NYX_BACKUP||slot>99)return 0;
    const char *base=EXO_NYX_BACKUP;
    for(size_t i=0;i<sizeof EXO_NYX_BACKUP;i++)p[i]=base[i];
    p[sizeof EXO_NYX_BACKUP-7]='0'+slot/10;
    p[sizeof EXO_NYX_BACKUP-6]='0'+slot%10;
    return 1;
}
#endif
