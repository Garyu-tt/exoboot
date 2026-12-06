/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/raw_create.h"
static unsigned opens,closes,writes,syncs,exists,short_io,fail_sync,fail_close;
static unsigned char disk[2048];
FRESULT f_open(FIL *f,const TCHAR *p,BYTE mode)
{
    assert(!strcmp(p,"exoboot/disks/test.img")&&mode==(FA_WRITE|FA_CREATE_NEW));
    opens++;if(exists)return FR_EXIST;
    exists=1;memset(f,0,sizeof *f);return FR_OK;
}
FRESULT f_write(FIL *f,const void *p,UINT n,UINT *done)
{
    writes++;assert(f->obj.objsize+n<=sizeof disk);
    *done=short_io?n-1:n;
    memcpy(disk+f->obj.objsize,p,*done);f->obj.objsize+=*done;
    return FR_OK;
}
FRESULT f_sync(FIL *f){(void)f;syncs++;return fail_sync?FR_DISK_ERR:FR_OK;}
FRESULT f_close(FIL *f){(void)f;closes++;return fail_close?FR_DISK_ERR:FR_OK;}
static int progress(void *p,uint64_t n,uint64_t total)
{assert(n<=total);return n>=*(uint64_t *)p;}
int main(void)
{
    unsigned char buf[768];memset(disk,0xa5,sizeof disk);
    const char *path="exoboot/disks/test.img";
    assert(exo_raw_create(path,2048,0,buf,sizeof buf,0,0)==EXO_CREATE_INVALID&&!opens);
    assert(exo_raw_create("exoboot/disks/../test.img",2048,1,buf,sizeof buf,0,0)==EXO_CREATE_INVALID&&!opens);
    assert(exo_raw_create(path,513,1,buf,sizeof buf,0,0)==EXO_CREATE_INVALID&&!opens);
    assert(exo_raw_create(path,EXO_RAW_CREATE_MAX+512,1,buf,sizeof buf,0,0)==EXO_CREATE_INVALID&&!opens);
    uint64_t stop=0;
    assert(exo_raw_create(path,2048,1,buf,sizeof buf,progress,&stop)==EXO_CREATE_CANCELLED&&!opens);
    assert(!exo_raw_create(path,2048,1,buf,sizeof buf,0,0));
    assert(opens==1&&writes==4&&syncs==1&&closes==1);
    for(unsigned i=0;i<sizeof disk;i++)assert(!disk[i]);
    assert(exo_raw_create(path,2048,1,buf,sizeof buf,0,0)==EXO_CREATE_OPEN&&writes==4&&closes==1);
    exists=0;short_io=1;
    assert(exo_raw_create(path,2048,1,buf,sizeof buf,0,0)==EXO_CREATE_PARTIAL&&closes==2);
    exists=0;short_io=0;stop=512;
    assert(exo_raw_create(path,2048,1,buf,sizeof buf,progress,&stop)==EXO_CREATE_CANCELLED&&closes==3);
    exists=0;fail_sync=1;
    assert(exo_raw_create(path,2048,1,buf,sizeof buf,0,0)==EXO_CREATE_PARTIAL&&closes==4);
    exists=0;fail_sync=0;fail_close=1;
    assert(exo_raw_create(path,2048,1,buf,sizeof buf,0,0)==EXO_CREATE_PARTIAL&&closes==5);
    puts("RAW create-new lifecycle PASS");return 0;
}
