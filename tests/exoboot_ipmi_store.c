/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/ipmi_store.h"
struct entry { unsigned n; uint8_t data[129]; };
static struct entry files[3];
static unsigned calls,fail,rollback,short_write;
static int slot(const char *p)
{if(!strcmp(p,IM_PATH))return 0;if(!strcmp(p,IM_STAGE))return 1;assert(!strcmp(p,IM_BACKUP));return 2;}
static int fault(void){return ++calls==fail;}
FRESULT f_stat(const TCHAR *p,FILINFO *i){(void)i;return fault()?FR_DISK_ERR:files[slot(p)].n?FR_OK:FR_NO_FILE;}
FRESULT f_unlink(const TCHAR *p){if(fault())return FR_DISK_ERR;int i=slot(p);if(!files[i].n)return FR_NO_FILE;files[i].n=0;return FR_OK;}
FRESULT f_rename(const TCHAR *p,const TCHAR *q){
    int a=slot(p),b=slot(q);
    if(fault()||(rollback&&a==2&&b==0))return FR_DISK_ERR;
    if(!files[a].n)return FR_NO_FILE;
    if(files[b].n)return FR_EXIST;
    files[b]=files[a];files[a].n=0;return FR_OK;
}
FRESULT f_open(FIL *f,const TCHAR *p,unsigned mode){
    if(fault())return FR_DISK_ERR;
    int i=slot(p);
    if(mode==FA_READ&&!files[i].n)return FR_NO_FILE;
    if(mode&FA_CREATE_ALWAYS)files[i].n=0;
    *f=(FIL){i,mode};return FR_OK;
}
FRESULT f_read(FIL *f,void *b,UINT n,UINT *out){
    if(fault())return FR_DISK_ERR;
    *out=files[f->slot].n<n?files[f->slot].n:n;memcpy(b,files[f->slot].data,*out);return FR_OK;
}
FRESULT f_write(FIL *f,const void *b,UINT n,UINT *out){
    if(fault())return FR_DISK_ERR;
    if(short_write)n--;
    assert(n<=129);memcpy(files[f->slot].data,b,n);files[f->slot].n=n;*out=n;return FR_OK;
}
FRESULT f_sync(FIL *f){(void)f;return fault()?FR_DISK_ERR:FR_OK;}
FRESULT f_close(FIL *f){(void)f;return fault()?FR_DISK_ERR:FR_OK;}
static struct im_settings a={.hostname="exoboot",.port=443},b={.hostname="lab",.username="operator",.port=8443,.mdns=1,.static_ipv4=1,.address=0xc0000214,.mask=0xffffff00,.gateway=0xc0000201,.dns=0xcb007135};
static void seed(unsigned i,const struct im_settings *d){assert(im_encode(d,files[i].data));files[i].n=128;}
static void reset(void){memset(files,0,sizeof files);calls=fail=rollback=short_write=0;seed(0,&a);}
int main(void){
    unsigned cases=0;uint8_t record[128];struct im_settings out;
    assert(im_encode(&b,record)&&im_decode(&out,record,128));
    assert(!strcmp(out.hostname,"lab")&&out.port==8443&&out.address==b.address);
    for(unsigned bit=0;bit<1024;bit++){
        record[bit/8]^=(uint8_t)(1u<<(bit%8));out=a;
        assert(!im_decode(&out,record,128)&&out.port==443);record[bit/8]^=(uint8_t)(1u<<(bit%8));cases++;
    }
    for(unsigned n=0;n<128;n++){assert(!im_decode(&out,record,n));cases++;}
    reset();assert(im_save(&b)==IM_IO_OK);unsigned operations=calls;
    assert(im_load(&out,0)==IM_IO_OK&&out.port==8443);
    assert(im_load(&out,1)==IM_IO_OK&&out.port==443);
    for(unsigned i=1;i<=operations;i++){
        reset();fail=i;enum im_io r=im_save(&b);fail=0;
        assert(r!=IM_IO_OK);assert(im_load(&out,0)==IM_IO_OK&&out.port==443);cases++;
    }
    reset();short_write=1;assert(im_save(&b)==IM_IO_ERROR);assert(im_load(&out,0)==IM_IO_OK&&out.port==443);cases++;
    reset();files[2]=files[0];files[0].n=0;seed(1,&b);
    assert(im_load(&out,0)==IM_IO_OK&&out.port==443);
    assert(im_save(&b)==IM_IO_OK&&im_load(&out,0)==IM_IO_OK&&out.port==8443);cases++;
    reset();seed(2,&a);files[0].data[5]^=1;out=a;
    assert(im_load(&out,0)==IM_IO_INVALID&&out.port==443);
    assert(im_save(&b)==IM_IO_INVALID&&files[2].n==128);cases++;
    reset();files[0].n=0;seed(1,&b);
    assert(im_load(&out,0)==IM_IO_MISSING&&im_save(&b)==IM_IO_OK);cases++;
    reset();fail=operations;rollback=1;assert(im_save(&b)==IM_IO_ERROR);fail=rollback=0;
    assert(!files[0].n&&im_load(&out,0)==IM_IO_OK&&out.port==443);cases++;
    /* Startup never mutates FAT entries, never reads staging and never
     * promotes a backup. Errors discard stale RAM and use safe defaults. */
    struct entry snapshot[3];
    for(unsigned primary=0;primary<3;primary++)for(unsigned backup=0;backup<3;backup++){
        reset();files[0].n=0;seed(1,&b);
        if(primary){seed(0,&b);if(primary==2)files[0].data[4]^=1;}
        if(backup){seed(2,&a);if(backup==2)files[2].data[4]^=1;}
        memcpy(snapshot,files,sizeof files);out=b;
        enum im_boot_source expected=primary==1?IM_BOOT_PRIMARY:primary==2?IM_BOOT_DEFAULT_INVALID:
            backup==1?IM_BOOT_BACKUP:backup==2?IM_BOOT_DEFAULT_INVALID:IM_BOOT_DEFAULT_MISSING;
        assert(im_boot_load(&out,1)==expected);
        assert(out.port==(expected==IM_BOOT_PRIMARY?8443:443));
        assert(!memcmp(snapshot,files,sizeof files));cases++;
    }
    for(unsigned backup=0;backup<=1;backup++){
        for(unsigned i=1;i<=(backup?4u:3u);i++){
            reset();seed(0,&b);if(backup){files[2]=files[0];files[0].n=0;}
            memcpy(snapshot,files,sizeof files);out=b;fail=i;
            assert(im_boot_load(&out,1)==IM_BOOT_DEFAULT_IO&&out.port==443);
            assert(!memcmp(snapshot,files,sizeof files));cases++;
        }
    }
    reset();out=b;assert(im_boot_load(&out,0)==IM_BOOT_DEFAULT_IO&&out.port==443&&!calls);cases++;
    printf("IPMI record/storage: %u enumerated cases PASS (%u save operations)\n",cases,operations);
}
