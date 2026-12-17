/* SPDX-License-Identifier: GPL-2.0-only */
/* Production sd.c, diskio.c and FatFs; all controller I/O is synthetic. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <bdk.h>
#include <gfx_utils.h>
#include <libs/fatfs/diskio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_sd_save.h"
#include "../bootloader/skrillex_linux_direct16_sd.h"
#define SECTORS 131072u
static u8 disk[SECTORS*512u];
static unsigned present=1,starts,ends,reads,writes,syncs,fail_sync;
static unsigned stuck_clock,fail_end,usb_busy,ums,chain,ram_active,emmc_busy;
struct exo_usb_session exo_usb_gadget_session;
int clock_sdmmc_is_active(u32 id){assert(id==SDMMC_1);return stuck_clock;}
bool nyx_payload_chainloader_is_inactive(void){return !chain;}
bool usb_device_gadget_ums_is_active(void){return !!ums;}
bool usb_device_dma_is_quiesced(void){return !usb_busy;}
bool ram_disk_is_active(void){return !!ram_active;}
bool emmc_is_quiesced(void){return !emmc_busy;}
int ram_disk_deinit(void){assert(0);return 1;}
int emmc_end_checked(void){assert(0);return 1;}
struct mock_console gfx_con;
sdmmc_storage_t emmc_storage;
bool sdmmc_get_sd_inserted(void){return present;}
int sdmmc_storage_init_sd(sdmmc_storage_t *s,sdmmc_t *c,u32 w,u32 t)
{
    (void)c;(void)w;(void)t;starts++;
    if(!present)return 1;
    s->initialized=1;s->sec_cnt=SECTORS;s->raw_cid[0]=1;return 0;
}
int sdmmc_storage_end(sdmmc_storage_t *s)
{assert(s==&sd_storage);ends++;if(fail_end)return 1;s->initialized=0;return 0;}
int sdmmc_storage_read(sdmmc_storage_t *s,u32 a,u32 n,void *p)
{
    if(!present||!s->initialized||a>=SECTORS||n>SECTORS-a)return 1;
    reads++;memcpy(p,disk+(size_t)a*512,(size_t)n*512);return 0;
}
int sdmmc_storage_write(sdmmc_storage_t *s,u32 a,u32 n,void *p)
{
    if(!present||!s->initialized||a>=SECTORS||n>SECTORS-a)return 1;
    writes++;memcpy(disk+(size_t)a*512,p,(size_t)n*512);return 0;
}
int sdmmc_storage_fat_read(u32 a,u32 n,void *p)
{return sdmmc_storage_read(&sd_storage,a,n,p);}
int sdmmc_storage_fat_write(u32 a,u32 n,void *p)
{return sdmmc_storage_write(&sd_storage,a,n,p);}
int sdmmc_storage_sd_ready(sdmmc_storage_t *s)
{syncs++;return fail_sync||!present||!s->initialized;}
int ram_disk_read(u32 a,u32 n,void *p){(void)a;(void)n;(void)p;return 1;}
int ram_disk_write(u32 a,u32 n,const void *p){(void)a;(void)n;(void)p;return 1;}
int nx_emmc_bis_read(u32 a,u32 n,void *p){return ram_disk_read(a,n,p);}
int nx_emmc_bis_write(u32 a,u32 n,void *p){return ram_disk_read(a,n,p);}
void gfx_printf(const char *s,...){(void)s;}
void *ff_memalloc(UINT n){return malloc(n);}
void ff_memfree(void *p){free(p);}
DWORD get_fattime(void){return (46u<<25)|(1u<<21)|(1u<<16);}
static void wlan_transaction(unsigned mode)
{
    assert(sd_mount()==0);
    assert(f_mkdir("0:/exoboot")==FR_OK);
    assert(sd_unmount_checked()==0);
    struct wp_list empty={0},data={0},actual={0};
    data.count=1;
    data.item[0].id[0]=1;
    data.item[0].ref[0]=2;
    data.item[0].ssid[0]='x';
    data.item[0].len=1;
    data.item[0].security=WP_WPA2;
    data.item[0].priority=10;
    data.item[0].automatic=1;
    struct wd_draft draft={0};
    struct wd_sd_context ctx={0};
    enum wp_source source=WP_ABSENT;
    assert(wd_begin(&draft,&empty));
    draft.list=data;
    assert(sd_mount()==0);
    unsigned before=reads+writes+syncs;
    assert(wd_sd_save(&ctx,&draft,&source)==WD_BUSY);
    assert(reads+writes+syncs==before&&source==WP_ABSENT&&wp_equal(&draft.original,&empty));
    assert(sd_unmount_checked()==0);
    assert(wd_sd_save(&ctx,&draft,&source)==WD_SAVED&&source==WP_PRIMARY);
    assert(!ctx.ticket.generation&&!ctx.fault&&!f_volume_occupied("0:"));
    assert(sd_mount()==0&&wp_read(&actual)==WP_OK&&wp_equal(&actual,&data));
    assert(sd_unmount_checked()==0);
    assert(wd_step(&draft,WD_PLUS));
    assert(wd_sd_save(&ctx,&draft,&source)==WD_SAVED);
    assert(sd_mount()==0&&wp_read_path(WP_BACKUP,&actual)==WP_OK&&wp_equal(&actual,&data));
    assert(sd_unmount_checked()==0);
    if(mode==1){
        /* A stale baseline must not overwrite committed data. */
        struct wd_draft stale={0};assert(wd_begin(&stale,&data));
        assert(wd_step(&stale,WD_MINUS));
        assert(wd_sd_save(&ctx,&stale,&source)==WD_CONFLICT);
        assert(wp_equal(&stale.original,&data)&&!ctx.fault&&!f_volume_occupied("0:"));
    }else if(mode==2){
        /* No-op save: first sync is the final retirement barrier. */
        struct wp_list baseline=draft.original;
        fail_sync=1;
        assert(wd_sd_save(&ctx,&draft,&source)==WD_UNCERTAIN);
        assert(ctx.fault&&ctx.ticket.generation&&sd_guard_active());
        assert(wp_equal(&draft.original,&baseline)&&source==WP_PRIMARY);
        fail_sync=0;before=reads+writes+syncs;
        assert(wd_sd_save(&ctx,&draft,&source)==WD_UNCERTAIN);
        assert(reads+writes+syncs==before);
    }else if(mode==3){
        /* An invalid draft must never acquire a session. */
        draft.list.item[0].priority=101;
        before=reads+writes+syncs;
        assert(wd_sd_save(&ctx,&draft,&source)==WD_BAD_DRAFT);
        assert(reads+writes+syncs==before&&!f_volume_occupied("0:"));
    }
    printf("Nyx WLAN SD transaction mode %u PASS\n",mode);
}
/* Exercise the actual Nyx FatFs and SD retirement code with a RAM-backed
 * controller. This is not proof of physical SD retirement. */
static void ld16_retire(unsigned mode)
{
    struct exo_ld16_sd_stage stage={0};
    assert(sd_mount()==0);
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY && sd_get_card_mounted());
    sd_unmount();
    assert(!sd_get_card_mounted() && sd_get_card_initialized() && !sd_is_quiesced());
    assert(sd_fat_begin(&stage.ticket)==1);
    unsigned before=ends, barrier=syncs, written=writes;
    unsigned *blocker[]={&usb_busy,&ums,&chain,&ram_active,&emmc_busy};
    for(unsigned i=0;i<sizeof blocker/sizeof *blocker;++i){
        *blocker[i]=1;
        assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY);
        *blocker[i]=0;
    }
    exo_usb_gadget_session.owner=EXO_USB_PASSIVE;
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY);
    exo_usb_gadget_session.owner=EXO_USB_NONE;
    exo_usb_gadget_session.phase=EXO_USB_STOPPING;
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY);
    exo_usb_gadget_session.phase=EXO_USB_IDLE;
    assert(ends==before && syncs==barrier && writes==written);
    DIR dir;
    assert(f_opendir(&dir,"0:/")==FR_OK);
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY && sd_guard_active());
    assert(f_closedir(&dir)==FR_OK);
    FIL file;
    assert(f_open(&file,"0:/stage",FA_CREATE_NEW|FA_WRITE)==FR_OK);
    barrier=syncs;
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY && sd_guard_active());
    assert(syncs==barrier && ends==before && !stage.quarantined);
    assert(f_close(&file)==FR_OK);
    written=writes;
    barrier=syncs;
    if(mode==5)fail_sync=1;
    if(mode==6)fail_end=1;
    if(mode==7)stuck_clock=1;
    if(mode==8)++stage.ticket.generation;
    if(mode==4){
        assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_RETIRED);
        assert(!stage.ticket.generation && !stage.quarantined && sd_is_quiesced());
        assert(syncs>barrier && ends==before+1 && !f_volume_occupied("0:"));
        assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY);
    }else{
        assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_UNCERTAIN && stage.quarantined);
        assert(ends==before+(mode==6||mode==7));
        assert((stage.ticket.generation!=0)==(mode==5||mode==8));
        assert(sd_guard_active()==(mode==5||mode==8));
        unsigned attempts=ends+syncs+reads+writes;
        fail_sync=fail_end=stuck_clock=0;
        assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_UNCERTAIN);
        assert(ends+syncs+reads+writes==attempts);
    }
    assert(writes==written);
    printf("LD16 guarded SD retirement mode %u PASS\n",mode);
}

int main(int argc,char **argv)
{
    unsigned cases=0;
    assert(sd_mount()!=0&&!f_volume_registered(&sd_fs,"0:")&&!sd_get_card_mounted());cases++;
    u8 work[4096];assert(f_mkfs("0:",FM_FAT|FM_SFD,0,work,sizeof work)==FR_OK);
    if(argc==2){unsigned mode=(unsigned)atoi(argv[1]);assert(mode>=1&&mode<=8);
        if(mode>=4){ld16_retire(mode);return 0;}
        wlan_transaction(mode);return 0;}
    assert(sd_mount()==0&&f_volume_ready(&sd_fs,"0:"));cases++;
    unsigned r=reads,w=writes,y=syncs,s=starts,e=ends;
    assert(sd_mount()==0&&reads==r&&writes==w&&syncs==y&&starts==s&&ends==e);cases++;
    assert(sd_init_retry(false)==0);
    r=reads;w=writes;y=syncs;s=starts;e=ends;
    assert(sd_mount()!=0&&f_volume_registered(&sd_fs,"0:")&&!f_volume_ready(&sd_fs,"0:"));
    assert(reads==r&&writes==w&&syncs==y&&starts==s&&ends==e);cases++;
    sd_unmount();assert(!f_volume_registered(&sd_fs,"0:")&&!sd_get_card_mounted());
    assert(sd_mount()==0&&f_volume_ready(&sd_fs,"0:"));cases++;
    assert(f_guard_volume(&sd_fs)==FR_OK);
    assert(sd_guard_active());
    r=reads;w=writes;y=syncs;
    assert(f_guard_volume(&sd_fs)==FR_LOCKED);
    assert(reads==r&&writes==w&&syncs==y);cases++;
    s=starts;e=ends;
    assert(sd_init_retry(false)!=0&&sd_init_retry(true)!=0&&sd_initialize(true)!=0);
    assert(starts==s&&ends==e&&f_volume_ready(&sd_fs,"0:"));cases++;
    e=ends;
    sd_end();assert(ends==e&&sd_get_card_initialized()&&sd_get_card_mounted());
    assert(f_volume_ready(&sd_fs,"0:")&&sd_fs.guarded_mount);cases++;
    FIL file;assert(f_open(&file,"0:/test",FA_WRITE|FA_CREATE_ALWAYS)==FR_OK);
    assert(sd_unmount_checked()!=0&&f_volume_registered(&sd_fs,"0:"));cases++;
    assert(f_close(&file)==FR_OK);
    fail_sync=1;
    assert(sd_unmount_checked()!=0&&sd_fs.guarded_mount&&f_volume_registered(&sd_fs,"0:"));cases++;
    fail_sync=0;
    assert(sd_unmount_checked()==0&&!f_volume_registered(&sd_fs,"0:")&&!sd_get_card_mounted());
    assert(!sd_guard_active());cases++;
    assert(sd_mount()==0);
    present=0;assert(sd_mount()!=0&&sd_get_card_removed());
    present=1;assert(sd_init_retry(false)==0&&sd_mount()!=0);cases++;
    sd_end();assert(!sd_get_card_initialized()&&!f_volume_registered(&sd_fs,"0:"));
    assert(sd_mount()==0);cases++;
    assert(f_unmount("0:")==FR_OK); /* Legacy direct unmount, stale SD flag. */
    assert(sd_mount()==0&&f_volume_ready(&sd_fs,"0:"));cases++;
    sd_end();assert(!sd_get_card_mounted()&&!sd_get_card_initialized());
    struct sd_fat_ticket t={0},other={.generation=99};
    assert(sd_mount()==0);
    assert(!sd_fat_begin(&other)&&other.generation==99);
    sd_unmount();cases++;
    assert(sd_fat_begin(&t)==1&&sd_fat_current(&t)&&sd_guard_active());
    assert(!sd_fat_begin(&other)&&other.generation==99&&sd_mount()!=0);
    assert(sd_unmount_checked()!=0&&!sd_fat_end(&other));
    sd_end();assert(sd_fat_current(&t));cases++;
    assert(f_open(&file,"0:/test",FA_READ)==FR_OK);
    assert(!sd_fat_end(&t)&&sd_fat_current(&t));
    assert(f_close(&file)==FR_OK&&sd_fat_end(&t)&&!sd_fat_current(&t));cases++;
    assert(sd_fat_begin(&other)==1&&other.generation>t.generation);
    assert(!sd_fat_end(&t)&&sd_fat_current(&other)&&sd_fat_end(&other));cases++;
    assert(sd_fat_begin(&t)==1);
    fail_sync=1;assert(!sd_fat_end(&t)&&!sd_fat_current(&t)&&sd_guard_active());
    fail_sync=0;e=ends;
    assert(sd_fat_begin(&other)==-1&&!sd_fat_end(&t)&&sd_unmount_checked()!=0);
    sd_end();assert(ends==e&&f_volume_registered(&sd_fs,"0:"));cases++;
    printf("Nyx SD mount lifecycle: %u cases PASS\n",cases);
}
