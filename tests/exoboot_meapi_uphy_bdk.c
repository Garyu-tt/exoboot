#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_bdk.h"
int main(void){
    for(unsigned chip=0;chip<4;chip++)
        for(unsigned f=0;f<256;f++)
            for(unsigned p=0;p<128;p++){
                struct pr_snapshot s={chip,f};
                assert(ub_bdk_admit(&s,p)==(chip==2&&f==63&&p==63));
            }
    assert(!ub_bdk_admit(0,63));
    puts("BDK admission: 131072 combinations PASS");
    return 0;
}
