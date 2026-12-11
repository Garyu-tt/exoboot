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
    struct im_settings d={.hostname="exoboot",.port=443};
    unsigned cases=0;
    for(unsigned f=IM_HOSTNAME;f<=IM_PORT;f++)for(unsigned c=0;c<256;c++){
        struct im_edit e={.field=f};int allowed=im_char(f,(char)c);
        assert(im_append(&e,(char)c)==allowed);
        assert(e.length==(unsigned)allowed);im_backspace(&e);assert(!e.length&&!e.text[0]);cases++;
    }
    assert(set(&d,IM_HOSTNAME,"ExoBoot-2")&&!strcmp(d.hostname,"exoboot-2"));
    assert(!set(&d,IM_HOSTNAME,"-abc")&&!set(&d,IM_HOSTNAME,"abc-")&&!set(&d,IM_HOSTNAME,"a.b"));
    assert(!strcmp(d.hostname,"exoboot-2"));
    assert(set(&d,IM_USERNAME,"Admin_1")&&!strcmp(d.username,"Admin_1"));
    assert(!set(&d,IM_USERNAME,".abc")&&!set(&d,IM_USERNAME,"a b"));
    for(unsigned port=0;port<=99999;port++){
        char buf[6];snprintf(buf,sizeof buf,"%u",port);
        unsigned old=d.port;assert(set(&d,IM_PORT,buf)==(port>0&&port<=65535));
        assert(d.port==(port>0&&port<=65535?port:old));cases++;
    }
    struct im_edit e={.field=IM_HOSTNAME};
    for(unsigned i=0;i<63;i++)assert(im_append(&e,'x'));
    assert(!im_append(&e,'x')&&im_commit(&d,&e)&&strlen(d.hostname)==63);
    e=(struct im_edit){.field=IM_USERNAME};
    for(unsigned i=0;i<32;i++)assert(im_append(&e,'x'));
    assert(!im_append(&e,'x')&&im_commit(&d,&e)&&strlen(d.username)==32);
    printf("IPMI public draft: %u enumerated cases PASS\n",cases);
}
