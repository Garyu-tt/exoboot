/* SPDX-License-Identifier: GPL-2.0-only */
/* Real repository FatFs on an isolated synthetic RAM disk only. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <libs/fatfs/ff.h>
#include <libs/fatfs/diskio.h>
#include "../bdk/storage/fs_session.h"
#include "../bdk/storage/sd_owner.h"
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_save.h"
#include "../exoboot/storage/owned_block.h"
_Static_assert(sizeof(DWORD)==4 && sizeof(LONG)==4,"FatFs on-disk types");
#define SECTORS 32768u
static uint8_t disk[SECTORS*512u];
static FATFS volume;
static struct sdo_medium bound;
#define sd_medium (bound.owner)
static struct sd_identity_state identity;
static unsigned loss_kind;
static int snapshot(void *ctx,struct sd_identity *out)
{(void)ctx;return sdi_snapshot(&identity,out);}
static void lose(unsigned kind)
{
    if(loss_kind==kind){loss_kind=0;sdi_invalidate(&identity);}
}
static struct fs_session session;
static struct ob_context block_context;
static struct exo_block block;
static unsigned mounted,formatting,fail_flush,reads,writes,syncs;
static uint64_t fail_offset=UINT64_MAX;
static unsigned absent;
void gfx_printf(const char *s,...){(void)s;}
void *ff_memalloc(UINT n){return malloc(n);}
void ff_memfree(void *p){free(p);}
DWORD get_fattime(void){return (46u<<25)|(1u<<21)|(1u<<16);}
static enum ob_completion read_bytes(void *ctx,uint64_t off,void *out,size_t n)
{
    (void)ctx;assert(sd_medium.inflight&&off+n<=sizeof disk);
    memcpy(out,disk+off,n);reads++;lose(1);return OB_OK;
}
static enum ob_completion write_bytes(void *ctx,uint64_t off,const void *in,size_t n)
{
    (void)ctx;assert(sd_medium.inflight&&off+n<=sizeof disk);
    if(off==fail_offset)return OB_ERROR;
    memcpy(disk+off,in,n);writes++;lose(2);return OB_OK;
}
static enum ob_completion sync_bytes(void *ctx)
{(void)ctx;assert(sd_medium.inflight);syncs++;lose(3);return fail_flush?OB_ERROR:OB_OK;}
static const struct ob_ops block_ops={read_bytes,write_bytes,sync_bytes};
DSTATUS disk_status(BYTE p)
{return p!=0||absent||!so_verify(&sd_medium)||sd_medium.state!=SO_HELD?STA_NOINIT:0;}
DSTATUS disk_initialize(BYTE p){return disk_status(p);}
static unsigned registrations,retirements;
void disk_mount_event(BYTE p,int registered)
{
    if(p!=DRIVE_SD)return;
    if(registered)registrations++;else retirements++;
}

DRESULT disk_read(BYTE p,BYTE *b,DWORD lba,UINT n)
{
    if(p||n>SECTORS)return RES_PARERR;
    return exo_block_read(&block,lba,n,b,(size_t)n*512)?RES_ERROR:RES_OK;
}
DRESULT disk_write(BYTE p,const BYTE *b,DWORD lba,UINT n)
{
    if(p||n>SECTORS)return RES_PARERR;
    return exo_block_write(&block,lba,n,b,(size_t)n*512)?RES_ERROR:RES_OK;
}
DRESULT disk_ioctl(BYTE p,BYTE cmd,void *b)
{
    if(disk_status(p))return RES_NOTRDY;
    if(cmd==CTRL_SYNC)return exo_block_flush(&block)?RES_ERROR:RES_OK;
    if(!b)return RES_PARERR;
    if(cmd==GET_SECTOR_COUNT){*(DWORD *)b=SECTORS;return RES_OK;}
    if(cmd==GET_BLOCK_SIZE){*(DWORD *)b=1;return RES_OK;}
    if(cmd==GET_SECTOR_SIZE){*(WORD *)b=512;return RES_OK;}
    return RES_PARERR;
}
static unsigned evidence(void *ctx)
{(void)ctx;return mounted?0:SO_READY;}
static int mount_fs(void *ctx)
{
    (void)ctx;
    if(ob_attach(&block_context,&block,&sd_medium,&session.ticket,&block_ops,NULL,SECTORS,512,1))return 0;
    if(formatting){
        uint8_t work[4096];
        if(f_mkfs("0:",FM_FAT|FM_SFD,0,work,sizeof work)!=FR_OK)return 0;
    }
    if(f_mount(&volume,"0:",1)!=FR_OK)return 0;
    mounted=1;
    if(f_guard_volume(&volume)!=FR_OK)return 0;
    /* Do not depend on current directory/drive. After initial fixture
     * format, deliberately use a different directory and drive. */
    if(formatting)return f_chdrive("0:")==FR_OK&&f_chdir("/")==FR_OK;
    return f_chdir("0:/exoboot")==FR_OK&&f_chdrive("1:")==FR_OK;
}
static int flush_fs(void *ctx)
{(void)ctx;return f_sync_volume(&volume)==FR_OK;}
static int unmount_fs(void *ctx)
{
    (void)ctx;
    if(f_unmount_guarded(&volume)!=FR_OK)return 0;
    mounted=0;return 1;
}
static const struct fs_ops fs_backend={evidence,mount_fs,flush_fs,unmount_fs};
static struct wp_list sample(unsigned priority,unsigned count)
{
    struct wp_list d={0};d.count=count;
    for(unsigned i=0;i<count;i++){
        struct wp_profile *p=&d.item[i];
        p->id[0]=(uint8_t)(i+1);p->ref[0]=2;p->ssid[0]='x';p->len=1;
        p->security=WP_WPA2;p->priority=priority;
    }
    return d;
}
int main(int argc,char **argv)
{
    const uint8_t cid[16]={1,2,3};
    assert(sdi_init(&identity,cid,SECTORS)&&sdo_bind(&bound,snapshot,NULL));
    session=(struct fs_session){.medium=&sd_medium,.ops=&fs_backend};
    formatting=1;assert(fs_open(&session)==1);formatting=0;
    assert(f_mkdir("exoboot")==FR_OK);assert(fs_close(&session)==1);
    unsigned cases=0;
    assert(fs_open(&session)==1);
    /* A heap path has exactly one terminating NUL; ASan caught the old
     * LFN decoder reading beyond it. Test repeated separators as well. */
    const char *paths[]={"0:/exoboot","0://exoboot","0:/./exoboot"};
    for(unsigned i=0;i<sizeof paths/sizeof paths[0];i++){
        size_t n=strlen(paths[i])+1;
        char *path=malloc(n);assert(path);memcpy(path,paths[i],n);
        FILINFO info;assert(f_stat(path,&info)==FR_OK&&(info.fattrib&AM_DIR));
        free(path);cases++;
    }
    assert(fs_close(&session));
    struct wd_storage storage={&session,fs_open,fs_close};
    struct wd_draft d={0};
    struct wp_list empty={0};assert(wd_begin(&d,&empty));
    enum wp_source source=WP_ABSENT;
    d.list=sample(20,WP_MAX);
    assert(wd_save(&d,&source,&storage)==WD_SAVED&&source==WP_PRIMARY);
    assert(!mounted&&sd_medium.state==SO_IDLE);cases++;
    for(unsigned i=0;i<16;i++){
        struct wp_list prior=d.original;
        assert(wd_step(&d,WD_PLUS));
        assert(wd_save(&d,&source,&storage)==WD_SAVED);
        assert(fs_open(&session)==1);
        struct wp_list actual={0};enum wp_source found=WP_ABSENT;
        assert(wp_committed(&actual,&found)==WP_OK&&found==WP_PRIMARY&&wp_equal(&actual,&d.list));
        assert(wp_read_path(WP_BACKUP,&actual)==WP_OK&&wp_equal(&actual,&prior));
        assert(fs_close(&session));cases++;
    }
    struct so_ticket usb={0};assert(so_claim(&sd_medium,SO_USB,SO_READ,SO_READY,&usb));
    unsigned old_writes=writes;
    assert(wd_save(&d,&source,&storage)==WD_BUSY&&writes==old_writes);
    assert(so_drain(&sd_medium,&usb)&&so_release(&sd_medium,&usb,SO_READY));cases++;
    struct wp_list old=d.original;assert(wd_step(&d,WD_PLUS));
    assert(fs_open(&session)==1);
    struct wp_list other=sample(99,1);
    assert(wp_save(&other,&old,WP_PRIMARY)==WP_OK&&fs_close(&session));
    old_writes=writes;
    assert(wd_save(&d,&source,&storage)==WD_CONFLICT&&writes==old_writes);
    assert(wp_equal(&d.original,&old));cases++;
    assert(fs_open(&session)==1);
    assert(f_unlink(WP_PATH)==FR_OK&&fs_close(&session));
    assert(fs_open(&session)==1);
    struct wp_list recovered={0};assert(wp_committed(&recovered,&source)==WP_OK&&source==WP_RECOVERED);
    assert(wp_equal(&recovered,&old)&&fs_close(&session));cases++;
    wd_close(&d);assert(wd_begin(&d,&recovered)&&wd_step(&d,WD_PLUS));
    assert(wd_save(&d,&source,&storage)==WD_SAVED&&source==WP_PRIMARY);cases++;
    /* All real FIL/DIR handles, including root, block volume sync. */
    assert(fs_open(&session)==1);
    FIL one,two;DIR root,sub;
    assert(f_open(&one,WP_PATH,FA_READ)==FR_OK);
    assert(f_open(&two,WP_BACKUP,FA_READ)==FR_OK);
    assert(f_opendir(&root,"0:/")==FR_OK&&f_opendir(&sub,"0:/exoboot")==FR_OK);
    assert(volume.open_handles==4);
    unsigned before_sync=syncs;
    assert(f_sync_volume(&volume)==FR_LOCKED&&syncs==before_sync);cases++;
    assert(f_close(&one)==FR_OK&&volume.open_handles==3);
    assert(f_close(&one)!=FR_OK&&volume.open_handles==3);cases++;
    assert(f_closedir(&root)==FR_OK&&volume.open_handles==2);
    assert(f_closedir(&sub)==FR_OK&&volume.open_handles==1);
    assert(f_sync_volume(&volume)==FR_LOCKED);
    assert(f_close(&two)==FR_OK&&!volume.open_handles);
    assert(f_sync_volume(&volume)==FR_OK);cases++;
    assert(f_open(&one,"0:/missing",FA_READ)!=FR_OK&&!volume.open_handles);
    assert(f_opendir(&sub,"0:/missing")!=FR_OK&&!volume.open_handles);cases++;
    assert(f_open(&one,"0:/exoboot/close-test",FA_WRITE|FA_CREATE_ALWAYS)==FR_OK);
    UINT n=0;assert(f_write(&one,"x",1,&n)==FR_OK&&n==1);
    fail_flush=1;
    assert(f_close(&one)!=FR_OK&&volume.open_handles==1);
    assert(f_sync_volume(&volume)==FR_LOCKED);cases++;
    fail_flush=0;
    /* Retire failed-close handle via normal file sync/close, not forced unmount. */
    assert(f_close(&one)==FR_OK&&!volume.open_handles);
    assert(fs_close(&session));cases++;
    assert(fs_open(&session)==1);
    FATFS replacement={0};
    assert(f_volume_registered(&volume,"0:")&&f_volume_ready(&volume,"0:"));
    assert(!f_volume_ready(&replacement,"0:")&&!f_volume_registered(&volume,"1:"));
    assert(!f_volume_ready(NULL,"0:")&&!f_volume_ready(&volume,NULL));cases++;
    assert(f_open(&one,WP_PATH,FA_READ)==FR_OK);
    unsigned io_before=reads+writes+syncs;
    assert(f_unmount("0:")==FR_LOCKED);
    assert(f_mount(&replacement,"0:",1)==FR_LOCKED);
    assert(f_mount(&volume,"1:",0)==FR_LOCKED);
    assert(f_unmount_guarded(&volume)==FR_LOCKED);
    uint8_t unused_work[4096];
    assert(f_mkfs("0:",FM_FAT|FM_SFD,0,unused_work,sizeof unused_work)==FR_LOCKED);

    assert(reads+writes+syncs==io_before&&volume.open_handles==1);cases++;
    assert(f_close(&one)==FR_OK);
    absent=1;FILINFO info;
    assert(f_volume_registered(&volume,"0:")&&!f_volume_ready(&volume,"0:"));cases++;
    assert(f_stat(WP_PATH,&info)==FR_NOT_READY&&volume.guarded_mount);
    assert(f_unmount_guarded(&volume)==FR_NOT_READY);cases++;
    absent=0;
    fail_flush=1;
    assert(f_unmount_guarded(&volume)==FR_DISK_ERR&&volume.guarded_mount);
    assert(f_mount(&replacement,"0:",1)==FR_LOCKED);cases++;
    fail_flush=0;
    unsigned old_retirements=retirements;
    assert(fs_close(&session)&&!volume.guarded_mount);
    assert(!f_volume_registered(&volume,"0:")&&!f_volume_ready(&volume,"0:"));cases++;
    assert(retirements==old_retirements+1&&registrations==retirements);cases++;
    assert(f_unmount_guarded(&volume)==FR_INVALID_OBJECT);cases++;
    /* Test volume sync against actual mounted FatFs. Use disposable
     * tail sectors for synthetic mirror/FSInfo states, not live FAT. */
    assert(fs_open(&session)==1);
    FATFS saved=volume,foreign=volume;
    assert(f_sync_volume(&foreign)==FR_INVALID_OBJECT);cases++;
    volume.fatbase=SECTORS-4;volume.fsize=1;volume.n_fats=2;
    volume.winsect=volume.fatbase;volume.wflag=1;
    memset(volume.win,0x51,sizeof volume.win);
    fail_offset=(uint64_t)(SECTORS-3)*512;
    assert(f_sync_volume(&volume)==FR_DISK_ERR&&volume.wflag==1);
    fail_offset=UINT64_MAX;
    assert(f_sync_volume(&volume)==FR_OK&&!volume.wflag);
    assert(!memcmp(disk+(SECTORS-4)*512u,disk+(SECTORS-3)*512u,512));cases++;
    volume=saved;
    volume.fs_type=FS_FAT32;volume.volbase=SECTORS-2;volume.fsi_flag=1;
    fail_offset=(uint64_t)(SECTORS-1)*512;
    assert(f_sync_volume(&volume)==FR_DISK_ERR&&volume.fsi_flag==1);
    fail_offset=UINT64_MAX;
    assert(f_sync_volume(&volume)==FR_OK&&!volume.fsi_flag);cases++;
    volume=saved;
    assert(fs_close(&session));
    assert(f_sync_volume(&volume)==FR_INVALID_OBJECT);cases++;
    if(argc==2){
        unsigned mode=(unsigned)atoi(argv[1]);assert(mode>=1&&mode<=4);
        struct wp_list baseline=d.original;enum wp_source prior=source;
        assert(wd_step(&d,WD_PLUS));
        unsigned start=reads+writes+syncs;
        if(mode==4)sdi_invalidate(&identity);else loss_kind=mode;
        assert(wd_save(&d,&source,&storage)==WD_UNCERTAIN);
        assert(wp_equal(&d.original,&baseline)&&source==prior);
        assert(sd_medium.state==SO_FAULT&&!loss_kind);
        unsigned end=reads+writes+syncs;
        if(mode==4)assert(end==start);
        else assert(end>start&&sd_medium.inflight);
        assert(!so_claim(&sd_medium,SO_USB,1,SO_READY,&usb));
        assert(wd_save(&d,&source,&storage)==WD_UNCERTAIN);
        assert(reads+writes+syncs==end);
        printf("Real FatFs identity loss mode %u PASS\n",mode);
        return 0;
    }
    fail_flush=1;
    assert(wd_save(&d,&source,&storage)==WD_UNCERTAIN&&sd_medium.state==SO_FAULT);
    assert(!so_claim(&sd_medium,SO_USB,SO_READ,SO_READY,&usb));cases++;
    printf("Real FatFs WLAN lifecycle: %u cases PASS (%u reads, %u writes, %u syncs)\n",cases,reads,writes,syncs);
}
