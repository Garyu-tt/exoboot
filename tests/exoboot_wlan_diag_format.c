/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "../exoboot/core/wlan_diag_format.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned i=0;i<=256;i++)for(size_t size=0;size<=48;size++){
        char a[64],b[64];memset(a,0x5a,sizeof a);memset(b,0x5a,sizeof b);
        int x=snprintf(a,size,"MLO link[%u]: %s",i,"test");
        assert(wdf_snprintf(b,size,"MLO link[%u]: %s",i,"test")==x);
        assert(!memcmp(a,b,sizeof a));cases++;
    }
    char b[64],a[64];assert(wdf_snprintf(b,sizeof b,"%u %% %s",UINT_MAX,"")==snprintf(a,sizeof a,"%u %% %s",UINT_MAX,""));
    assert(!strcmp(a,b));cases++;
    assert(wdf_snprintf(b,sizeof b,"%d",1)==-1&&!b[0]);cases++;
    assert(wdf_snprintf(b,sizeof b,"abc%")==-1&&!b[0]);cases++;
    assert(wdf_snprintf(NULL,0,"%u",1u)==1);cases++;
    printf("WLAN diagnostic format: %u PASS\n",cases);
}
