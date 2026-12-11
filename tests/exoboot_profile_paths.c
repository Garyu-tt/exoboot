#include <assert.h>
#include <string.h>
#include "../exoboot/core/profile_paths.h"
int main(void){
    uint8_t p[160]={0};
    assert(!exo_nyx_profile_matches(EXO_PROFILE_SAFE,p,sizeof p));
    assert(exo_nyx_profile_matches(EXO_PROFILE_NATIVE,p,sizeof p));
    p[159]=EXO_NYX_SAFE_TAG;
    assert(exo_nyx_profile_matches(EXO_PROFILE_SAFE,p,sizeof p));
    assert(!exo_nyx_profile_matches(EXO_PROFILE_NATIVE,p,sizeof p));
    p[159]=EXO_NYX_NATIVE_TAG;
    assert(!exo_nyx_profile_matches(EXO_PROFILE_SAFE,p,sizeof p));
    assert(exo_nyx_profile_matches(EXO_PROFILE_NATIVE,p,sizeof p));
    p[159]=42;
    assert(!exo_nyx_profile_matches(EXO_PROFILE_NATIVE,p,sizeof p));
    assert(!exo_nyx_profile_matches(EXO_PROFILE_SAFE,p,sizeof p));
    assert(!exo_nyx_profile_matches(EXO_PROFILE_NATIVE,p,159));
    char path[sizeof EXO_NYX_BACKUP];
    assert(exo_nyx_backup_path(path,sizeof path,0)&&!strcmp(path,EXO_NYX_BACKUP));
    assert(exo_nyx_backup_path(path,sizeof path,99)&&strstr(path,"prev-99.bin"));
    assert(!exo_nyx_backup_path(path,sizeof path,100));
    assert(!exo_nyx_backup_path(path,sizeof path-1,1));
    return 0;
}
