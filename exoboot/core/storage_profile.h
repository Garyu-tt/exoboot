/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_STORAGE_PROFILE_H
#define EXO_STORAGE_PROFILE_H
#define EXO_PROFILE_SAFE 1
#define EXO_PROFILE_NATIVE 2
/* Common development branch retains the existing native behavior. */
#define EXO_STORAGE_PROFILE EXO_PROFILE_NATIVE
#if EXO_STORAGE_PROFILE != EXO_PROFILE_SAFE && EXO_STORAGE_PROFILE != EXO_PROFILE_NATIVE
#error Invalid Exoboot storage profile
#endif
/* Only the SD controller may receive block writes in the safe profile.
 * Reads from physical eMMC remain available for backup and diagnostics. */
static inline int exo_profile_write_allowed(unsigned profile,int is_sd){
    return profile==EXO_PROFILE_NATIVE||(profile==EXO_PROFILE_SAFE&&is_sd);
}
static inline int exo_profile_hos_allowed(unsigned profile,int emulated,int stock){
    return profile==EXO_PROFILE_NATIVE||(profile==EXO_PROFILE_SAFE&&emulated&&!stock);
}
static inline const char *exo_profile_name(void){
    return EXO_STORAGE_PROFILE==EXO_PROFILE_SAFE?"safe":"native";
}
#endif
