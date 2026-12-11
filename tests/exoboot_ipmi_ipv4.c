/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/ipmi_settings.h"
static int set(struct im_settings *d,enum im_field f,const char *text){
    struct im_edit e={.field=f};
    for(;*text;text++)if(!im_append(&e,*text))return 0;
    return im_commit(d,&e);
}
int main(void){
    unsigned cases=0;
    uint32_t v=0;
    for(unsigned a=0;a<256;a++)for(unsigned b=0;b<256;b++){
        char buf[16];int n=snprintf(buf,sizeof buf,"192.0.%u.%u",a,b);
        assert(im_ipv4(buf,(unsigned)n,&v)&&v==(0xc0000000u|(a<<8)|b));cases++;
    }
    for(unsigned prefix=0;prefix<=32;prefix++){
        uint32_t mask=prefix?UINT32_MAX<<(32-prefix):0;
        assert(im_mask_valid(mask)==(prefix>=1&&prefix<=30));cases++;
    }
    const char *bad[]={"","1.2.3","1.2.3.4.5","256.1.2.3","01.2.3.4","1..2.3",
        "1.2.3.","-1.2.3.4","1.2.3.4 ","1.2.3.04","1234.1.1.1"};
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++){
        v=123;assert(!im_ipv4(bad[i],(unsigned)strlen(bad[i]),&v)&&v==123);cases++;
    }
    struct im_settings d={0};assert(im_ipv4_ready(&d));
    d.static_ipv4=1;assert(!im_ipv4_ready(&d));
    assert(set(&d,IM_ADDRESS,"192.0.2.20")&&set(&d,IM_MASK,"255.255.255.0"));
    assert(im_ipv4_ready(&d));
    assert(set(&d,IM_GATEWAY,"192.0.2.1")&&set(&d,IM_DNS,"203.0.113.53")&&im_ipv4_ready(&d));
    assert(set(&d,IM_GATEWAY,"192.0.3.1")&&!im_ipv4_ready(&d));
    assert(set(&d,IM_GATEWAY,"192.0.2.20")&&!im_ipv4_ready(&d));
    assert(set(&d,IM_GATEWAY,"192.0.2.255")&&!im_ipv4_ready(&d));
    assert(set(&d,IM_GATEWAY,"0.0.0.0")&&im_ipv4_ready(&d));
    assert(set(&d,IM_ADDRESS,"192.0.2.0")&&!im_ipv4_ready(&d));
    assert(set(&d,IM_ADDRESS,"192.0.2.255")&&!im_ipv4_ready(&d));
    assert(!set(&d,IM_ADDRESS,"127.0.0.1")&&!set(&d,IM_ADDRESS,"224.0.0.1"));
    assert(!set(&d,IM_MASK,"255.0.255.0")&&d.mask==0xffffff00u);
    assert(!set(&d,IM_DNS,"255.255.255.255")&&d.dns==0xcb007135u);
    assert(set(&d,IM_DNS,"0.0.0.0"));
    d.static_ipv4=0;assert(im_ipv4_ready(&d));d.static_ipv4=2;assert(!im_ipv4_ready(&d));
    printf("IPMI IPv4: %u enumerated cases PASS\n",cases);
}
