/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/storage/fatfs_raw.h"
/* Actual repository FatFs declarations; mock only the four I/O functions.
 * The mock deliberately injects short I/O, seek mismatch and disk failures. */
static unsigned char disk[4096];
static int seek_fail,seek_short,io_fail,short_io,sync_fail,writes,reads,syncs;
FRESULT f_lseek(FIL *f,FSIZE_t off)
{ if(seek_fail)return FR_DISK_ERR; f->fptr=seek_short?0:off;return FR_OK; }
FRESULT f_read(FIL *f,void *buf,UINT n,UINT *done)
{ reads++; if(io_fail)return FR_DISK_ERR; assert(f->fptr<=sizeof disk && n<=sizeof disk-f->fptr);
  *done=short_io?n-1:n;memcpy(buf,disk+f->fptr,*done);f->fptr+=*done;return FR_OK; }
FRESULT f_write(FIL *f,const void *buf,UINT n,UINT *done)
{ writes++;if(io_fail)return FR_DISK_ERR;assert(f->fptr<=sizeof disk && n<=sizeof disk-f->fptr);
  *done=short_io?n-1:n;memcpy(disk+f->fptr,buf,*done);f->fptr+=*done;return FR_OK; }
FRESULT f_sync(FIL *f){(void)f;syncs++;return sync_fail?FR_DISK_ERR:FR_OK;}
int main(void)
{
    FIL f={0};f.obj.objsize=sizeof disk;f.flag=FA_READ|FA_WRITE;
    struct exo_fatfs_raw raw={0};struct exo_block b={0};
    unsigned char buf[512];memset(buf,0xa5,sizeof buf);
    assert(exo_raw_attach(&raw,&b,&f,512,0)==0);
    assert(exo_block_write(&b,0,1,buf,sizeof buf)==EXO_BLK_READONLY && !writes);
    assert(exo_raw_attach(&raw,&b,&f,2048,1)==EXO_BLK_READONLY && b.sector_size==512);
    assert(exo_raw_attach(&raw,&b,&f,512,1)==0);
    assert(exo_block_write(&b,7,1,buf,sizeof buf)==0 && writes==1);
    memset(buf,0,sizeof buf);assert(exo_block_read(&b,7,1,buf,sizeof buf)==0);
    for(size_t i=0;i<sizeof buf;i++)assert(buf[i]==0xa5);
    assert(exo_block_write(&b,8,1,buf,sizeof buf)==EXO_BLK_RANGE && writes==1);
    assert(exo_block_flush(&b)==0 && syncs==1);
    short_io=1;assert(exo_block_read(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);
    assert(exo_block_write(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);short_io=0;
    seek_fail=1;assert(exo_block_read(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);seek_fail=0;
    seek_short=1;assert(exo_block_read(&b,1,1,buf,sizeof buf)==EXO_BLK_IO);seek_short=0;
    io_fail=1;assert(exo_block_read(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);io_fail=0;
    sync_fail=1;assert(exo_block_flush(&b)==EXO_BLK_IO);
    f.obj.objsize--;assert(exo_block_read(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);
    assert(exo_raw_attach(&raw,&b,&f,512,1)==EXO_BLK_INVALID);
    f.obj.objsize=sizeof disk;f.flag=FA_READ;
    assert(exo_raw_attach(&raw,&b,&f,512,1)==EXO_BLK_READONLY);
    assert(exo_raw_attach(&raw,&b,&f,2048,0)==0 && b.sectors==2 && b.readonly);
    f.flag=0;assert(exo_raw_attach(&raw,&b,&f,512,0)==EXO_BLK_INVALID);
    puts("FatFs RAW adapter PASS");return 0;
}
