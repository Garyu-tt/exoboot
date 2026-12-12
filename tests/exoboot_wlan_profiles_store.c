/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_profiles_store.h"
static uint8_t file[WP_LIMIT+2];
static unsigned length,calls,fail,closed,missing;
FRESULT f_open(FIL *fp,const TCHAR *path,unsigned mode)
{
    assert(!strcmp(path,WP_PATH)&&mode==FA_READ);calls++;
    if(fail==1)return FR_DISK_ERR;
    if(missing)return missing==1?FR_NO_FILE:FR_NO_PATH;
    *fp=(FIL){0,mode};return FR_OK;
}
FRESULT f_read(FIL *fp,void *out,UINT cap,UINT *n)
{
    assert(fp->mode==FA_READ);calls++;
    if(fail==2)return FR_DISK_ERR;
    *n=length<cap?length:cap;memcpy(out,file,*n);return FR_OK;
}
FRESULT f_close(FIL *fp)
{
    assert(fp->mode==FA_READ);calls++;closed++;
    return fail==3?FR_DISK_ERR:FR_OK;
}
static struct wp_list sample(unsigned count)
{
    struct wp_list d={0};d.count=count;
    for(unsigned i=0;i<count;i++){
        struct wp_profile *p=&d.item[i];
        p->id[0]=(uint8_t)(i+1);p->ref[0]=1;
        p->ssid[0]='x';p->len=1;p->security=WP_WPA2;p->priority=50;
    }
    return d;
}
int main(void)
{
    unsigned cases=0;
    struct wp_list d=sample(WP_MAX),out,old=sample(1);
    uint8_t b[WP_LIMIT],sentinel[WP_LIMIT];memset(sentinel,0xa5,sizeof sentinel);
    for(unsigned count=0;count<=WP_MAX;count++){
        d=sample(count);length=(unsigned)wp_encode(&d,file,sizeof file);
        assert(length==WP_HEADER+count*WP_RECORD);
        calls=closed=0;out=old;
        assert(wp_read(&out)==WP_OK&&calls==3&&closed==1&&out.count==count);
        assert(wp_encode(&out,b,sizeof b)==length&&!memcmp(file,b,length));
        for(unsigned cap=0;cap<length;cap++){
            memcpy(b,sentinel,sizeof b);assert(!wp_encode(&d,b,cap));
            assert(!memcmp(b,sentinel,sizeof b));cases++;
        }
        cases++;
    }
    for(unsigned n=0;n<length;n++){
        unsigned saved=length;length=n;out=old;calls=closed=0;
        assert(wp_read(&out)==WP_INVALID&&calls==3&&closed==1);
        assert(!memcmp(&out,&old,sizeof out));length=saved;cases++;
    }
    for(unsigned extra=1;extra<=2;extra++){
        length=WP_LIMIT+extra;out=old;
        assert(wp_read(&out)==WP_INVALID&&!memcmp(&out,&old,sizeof out));cases++;
    }
    length=WP_LIMIT;
    for(unsigned f=1;f<=3;f++){
        fail=f;calls=closed=0;out=old;
        assert(wp_read(&out)==WP_ERROR&&!memcmp(&out,&old,sizeof out));
        assert(closed==(f!=1));cases++;
    }
    fail=0;
    for(missing=1;missing<=2;missing++){
        calls=closed=0;out=old;assert(wp_read(&out)==WP_MISSING&&calls==1&&!closed);
        assert(!memcmp(&out,&old,sizeof out));cases++;
    }
    missing=0;calls=0;assert(wp_read(NULL)==WP_INVALID&&!calls);cases++;
    for(unsigned i=0;i<WP_MAX;i++)for(unsigned p=0;p<=101;p++)for(unsigned a=0;a<3;a++){
        d=sample(WP_MAX);out=d;uint8_t id[16]={0};id[0]=i+1;
        int valid=p<=100&&a<=1;
        assert(wp_policy(&d,id,p,a)==valid);
        if(valid){out.item[i].priority=p;out.item[i].automatic=a;}
        assert(!memcmp(&d,&out,sizeof d));cases++;
    }
    for(unsigned i=0;i<WP_MAX;i++){
        d=sample(WP_MAX);uint8_t id[16]={0};id[0]=i+1;
        assert(wp_remove(&d,id)&&d.count==WP_MAX-1&&wp_find(&d,id)<0);
        for(unsigned j=0;j<d.count;j++)assert(d.item[j].id[0]==j+1+(j>=i));
        assert(!wp_nonzero((const uint8_t *)&d.item[d.count],sizeof d.item[0]));
        assert(!wp_remove(&d,id));cases++;
    }
    d=sample(2);d.item[1].id[0]=1;memcpy(b,sentinel,sizeof b);
    assert(!wp_encode(&d,b,sizeof b)&&!memcmp(b,sentinel,sizeof b));cases++;
    printf("WLAN public metadata I/O and draft: %u cases PASS\n",cases);
}
