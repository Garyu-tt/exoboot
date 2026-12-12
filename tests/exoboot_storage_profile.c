#include <assert.h>
#include <string.h>
#include "../exoboot/core/storage_profile.h"
int main(void){
    assert(exo_profile_write_allowed(EXO_PROFILE_SAFE,1));
    assert(!exo_profile_write_allowed(EXO_PROFILE_SAFE,0));
    assert(exo_profile_write_allowed(EXO_PROFILE_NATIVE,1));
    assert(exo_profile_write_allowed(EXO_PROFILE_NATIVE,0));
    assert(!exo_profile_write_allowed(0,1));
    assert(exo_profile_hos_allowed(EXO_PROFILE_SAFE,1,0));
    assert(!exo_profile_hos_allowed(EXO_PROFILE_SAFE,0,0));
    assert(!exo_profile_hos_allowed(EXO_PROFILE_SAFE,0,1));
    assert(!exo_profile_hos_allowed(EXO_PROFILE_SAFE,1,1));
    assert(exo_profile_hos_allowed(EXO_PROFILE_NATIVE,0,1));
    assert(exo_profile_hos_allowed(EXO_PROFILE_NATIVE,1,0));
    assert(!exo_profile_hos_allowed(0,1,0));
    assert(!strcmp(exo_profile_name(),EXO_STORAGE_PROFILE==EXO_PROFILE_SAFE?"safe":"native"));
    return 0;
}
