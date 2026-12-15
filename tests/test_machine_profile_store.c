/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Old mock FatFs header does not expose this flag. */
#define FA_CREATE_NEW 4u
#include "../nyx/nyx_gui/frontend/registry/machine_profile_store.h"
#define PATH "skrillex/machines/test.ini"
#define M "[exoboot-machine-draft-v1]\narch=x86_64\nvcpus=1\n"
static struct exo_mp_snapshot old={sizeof(M "ram_mib=512\n")-1,M "ram_mib=512\n"};
static struct exo_mp_snapshot next={sizeof(M "ram_mib=640\n")-1,M "ram_mib=640\n"};
static struct exo_mp_snapshot disk[3];
static int exists[3],ops,fail,held,claim_result,release_result;
static int index_of(const char *p)
{
    if(!strcmp(p,PATH))return 0;
    if(!strcmp(p,PATH ".exo.tmp"))return 1;
    assert(!strcmp(p,PATH ".exo.bak"));return 2;
}
static int fault(void){assert(held);return ++ops==fail;}
FRESULT f_stat(const TCHAR *p,FILINFO *info)
{(void)info;if(fault())return FR_DISK_ERR;return exists[index_of(p)]?FR_OK:FR_NO_FILE;}
FRESULT f_open(FIL *f,const TCHAR *p,unsigned mode)
{
    if(fault())return FR_DISK_ERR;
    int i=index_of(p);
    if(mode&FA_CREATE_NEW){if(exists[i])return FR_EXIST;exists[i]=1;disk[i].size=0;}
    if(!exists[i])return FR_NO_FILE;
    f->slot=i;f->mode=mode;return FR_OK;
}
FRESULT f_read(FIL *f,void *p,UINT size,UINT *n)
{
    if(fault())return FR_DISK_ERR;
    assert(f->mode==FA_READ);*n=disk[f->slot].size<size?disk[f->slot].size:size;
    memcpy(p,disk[f->slot].bytes,*n);return FR_OK;
}
FRESULT f_write(FIL *f,const void *p,UINT size,UINT *n)
{
    if(fault())return FR_DISK_ERR;
    assert(f->mode&FA_WRITE);assert(size<=EXO_MP_LIMIT);
    memcpy(disk[f->slot].bytes,p,size);disk[f->slot].size=*n=size;return FR_OK;
}
FRESULT f_sync(FIL *f){(void)f;return fault()?FR_DISK_ERR:FR_OK;}
FRESULT f_close(FIL *f){(void)f;return fault()?FR_DISK_ERR:FR_OK;}
FRESULT f_unlink(const TCHAR *p)
{
    if(fault())return FR_DISK_ERR;
    int i=index_of(p);if(!exists[i])return FR_NO_FILE;exists[i]=0;return FR_OK;
}
FRESULT f_rename(const TCHAR *a,const TCHAR *b)
{
    if(fault())return FR_DISK_ERR;
    int i=index_of(a),j=index_of(b);
    if(!exists[i])return FR_NO_FILE;
    if(exists[j])return FR_EXIST;
    disk[j]=disk[i];exists[j]=1;exists[i]=0;return FR_OK;
}
static int claim(void *ctx){(void)ctx;assert(!held);if(claim_result==1)held=1;return claim_result;}
static int release(void *ctx){(void)ctx;assert(held);held=0;return release_result;}
static const struct exo_mp_storage storage={NULL,claim,release};
static void reset(void)
{
    memset(disk,0,sizeof disk);memset(exists,0,sizeof exists);
    disk[0]=old;exists[0]=1;ops=fail=held=0;claim_result=release_result=1;
}
int main(void)
{
    reset();assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_OK);
    assert(exists[0]&&exists[2]&&!exists[1]);
    assert(exo_mp_equal(&disk[0],&next)&&exo_mp_equal(&disk[2],&old));
    int total=ops;
    for(int i=1;i<=total;++i){
        reset();fail=i;
        assert(exo_mp_save(PATH,&old,&next,&storage)!=EXO_MP_OK);
        assert(!held);
        assert((exists[0]&&exo_mp_equal(&disk[0],&old))||
               (exists[2]&&exo_mp_equal(&disk[2],&old)));
    }
    reset();disk[0]=next;
    assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_CONFLICT);
    reset();claim_result=0;
    assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_BUSY&&ops==0);
    reset();claim_result=-1;
    assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_UNCERTAIN&&ops==0);
    reset();release_result=0;
    assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_UNCERTAIN);
    reset();exists[1]=1;
    assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_CONFLICT);
    reset();exists[0]=0;exists[2]=1;disk[2]=old;
    assert(exo_mp_save(PATH,&old,&next,&storage)==EXO_MP_IO);
    assert(exists[2]&&!exists[0]);
    reset();assert(exo_mp_save(PATH,&old,&old,&storage)==EXO_MP_OK&&!exists[2]);
    reset();assert(exo_mp_save("invalid.ini",&old,&next,&storage)==EXO_MP_INVALID&&ops==0);
    printf("Machine profile store: PASS; %d injected I/O faults\n",total);
    return 0;
}
