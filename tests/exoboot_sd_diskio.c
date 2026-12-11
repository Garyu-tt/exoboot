/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <bdk.h>
#include <libs/fatfs/diskio.h>
sdmmc_storage_t sd_storage={1024},emmc_storage;
static struct sd_identity_state state;
static unsigned calls,change,fail;
static const uint8_t cid[16]={1};
int sd_identity_snapshot(struct sd_identity *id){return sdi_snapshot(&state,id);}
int sd_identity_matches(const struct sd_identity *id){return sdi_matches(&state,id);}
static int io(void)
{
    calls++;
    if(change)assert(sdi_init(&state,cid,1024));
    return fail;
}
int sdmmc_storage_read(sdmmc_storage_t *s,u32 a,u32 n,void *p)
{(void)s;(void)a;(void)n;(void)p;return io();}
int sdmmc_storage_write(sdmmc_storage_t *s,u32 a,u32 n,void *p)
{return sdmmc_storage_read(s,a,n,p);}
int sdmmc_storage_fat_read(u32 a,u32 n,void *p)
{return sdmmc_storage_read(&sd_storage,a,n,p);}
int sdmmc_storage_fat_write(u32 a,u32 n,void *p)
{return sdmmc_storage_write(&sd_storage,a,n,p);}
int sdmmc_storage_sd_ready(sdmmc_storage_t *s){(void)s;return io();}
int ram_disk_read(u32 a,u32 n,void *p){(void)a;(void)n;(void)p;return io();}
int ram_disk_write(u32 a,u32 n,void *p){return ram_disk_read(a,n,p);}
int nx_emmc_bis_read(u32 a,u32 n,void *p){return ram_disk_read(a,n,p);}
int nx_emmc_bis_write(u32 a,u32 n,void *p){return ram_disk_read(a,n,p);}
int main(void)
{
    unsigned cases=0;
    BYTE b[512]={0};
    assert(disk_status(DRIVE_SD)==STA_NOINIT&&disk_initialize(DRIVE_SD)==STA_NOINIT);
    assert(disk_status(DRIVE_RAM)==0);
    assert(disk_read(DRIVE_SD,b,0,1)==RES_NOTRDY&&!calls);cases++;
    assert(sdi_init(&state,cid,1024));
    assert(!disk_status(DRIVE_SD)&&!disk_initialize(DRIVE_SD));
    for(unsigned w=0;w<2;w++)
    for(unsigned a=1020;a<1028;a++)
    for(unsigned n=0;n<10;n++){
        unsigned before=calls;
        DRESULT r=w?disk_write(DRIVE_SD,b,a,n):disk_read(DRIVE_SD,b,a,n);
        int ok=n&&a<1024&&n<=1024-a;
        assert(r==(ok?RES_OK:RES_PARERR)&&calls==before+(unsigned)ok);cases++;
    }
    unsigned before=calls;
    assert(disk_read(DRIVE_SD,NULL,0,1)==RES_PARERR);
    assert(disk_write(DRIVE_SD,b,0,0)==RES_PARERR);
    assert(disk_read(DRIVE_SD,b,0xffffffffu,1)==RES_PARERR&&calls==before);cases++;
    for(unsigned op=0;op<3;op++)for(change=0;change<2;change++)for(fail=0;fail<2;fail++){
        DRESULT r=op==0?disk_read(DRIVE_SD,b,0,1):
            op==1?disk_write(DRIVE_SD,b,0,1):disk_ioctl(DRIVE_SD,CTRL_SYNC,NULL);
        assert(r==(change?RES_NOTRDY:fail?RES_ERROR:RES_OK));cases++;
    }
    change=fail=0;DWORD size=0,reserved=100;
    assert(disk_set_info(DRIVE_SD,SET_SECTOR_COUNT,&reserved)==RES_OK);
    assert(disk_ioctl(DRIVE_SD,GET_SECTOR_COUNT,&size)==RES_OK&&size==924);cases++;
    reserved=1025;
    assert(disk_set_info(DRIVE_SD,SET_SECTOR_COUNT,&reserved)==RES_OK);
    assert(disk_ioctl(DRIVE_SD,GET_SECTOR_COUNT,&size)==RES_PARERR&&size==924);cases++;
    WORD sector_size=0;
    assert(disk_ioctl(DRIVE_SD,GET_SECTOR_SIZE,&sector_size)==RES_OK&&sector_size==512);
    assert(disk_ioctl(DRIVE_SD,GET_SECTOR_COUNT,NULL)==RES_PARERR);
    assert(disk_ioctl(DRIVE_SD,GET_BLOCK_SIZE,NULL)==RES_PARERR);
    assert(disk_ioctl(DRIVE_SD,GET_SECTOR_SIZE,NULL)==RES_PARERR);
    assert(disk_ioctl(DRIVE_SD,255,NULL)==RES_PARERR);
    assert(disk_set_info(DRIVE_SD,SET_SECTOR_COUNT,NULL)==RES_PARERR);cases++;
    sdi_invalidate(&state);before=calls;
    assert(disk_ioctl(DRIVE_SD,CTRL_SYNC,NULL)==RES_NOTRDY);
    assert(disk_write(DRIVE_SD,b,0,1)==RES_NOTRDY&&calls==before);cases++;
    for(unsigned op=0;op<3;op++){
        assert(sdi_init(&state,cid,1024));
        disk_mount_event(DRIVE_SD,1);
        assert(!disk_initialize(DRIVE_SD));
        change=1;
        DRESULT r=op==0?disk_read(DRIVE_SD,b,0,1):
            op==1?disk_write(DRIVE_SD,b,0,1):disk_ioctl(DRIVE_SD,CTRL_SYNC,NULL);
        assert(r==RES_NOTRDY);
        change=0;before=calls;
        assert(disk_status(DRIVE_SD)==STA_NOINIT);
        assert(disk_initialize(DRIVE_SD)==STA_NOINIT);
        assert(disk_read(DRIVE_SD,b,0,1)==RES_NOTRDY);
        assert(disk_write(DRIVE_SD,b,0,1)==RES_NOTRDY);
        assert(disk_ioctl(DRIVE_SD,CTRL_SYNC,NULL)==RES_NOTRDY);
        assert(calls==before);
        disk_mount_event(DRIVE_RAM,1);
        assert(disk_status(DRIVE_SD)==STA_NOINIT);
        disk_mount_event(DRIVE_SD,0);
        assert(!disk_status(DRIVE_SD));cases++;
    }
    disk_mount_event(DRIVE_SD,1);
    assert(!disk_initialize(DRIVE_SD));
    sdi_invalidate(&state);
    assert(disk_status(DRIVE_SD)==STA_NOINIT);
    assert(sdi_init(&state,cid,1024));
    assert(disk_initialize(DRIVE_SD)==STA_NOINIT);
    disk_mount_event(DRIVE_SD,1);
    assert(!disk_initialize(DRIVE_SD));cases++;
    printf("Nyx SD diskio: %u cases PASS\n",cases);
}
