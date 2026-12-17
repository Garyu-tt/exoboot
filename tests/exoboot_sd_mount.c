/* SPDX-License-Identifier: GPL-2.0-only */
/* Production sd.c, diskio.c and FatFs; all controller I/O is synthetic. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TEST_LD16_INPUTS
#include <openssl/evp.h>
#endif
#include <bdk.h>
#include <gfx_utils.h>
#include <libs/fatfs/diskio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_sd_save.h"
#include "../bootloader/skrillex_linux_direct16_sd.h"
#define SECTORS 131072u
static u8 disk[SECTORS*512u];
static unsigned present=1,starts,ends,reads,writes,syncs,fail_sync;
static unsigned stuck_clock,fail_end,usb_busy,ums,chain,emmc_busy;
struct exo_usb_session exo_usb_gadget_session;
int clock_sdmmc_is_active(u32 id){assert(id==SDMMC_1);return stuck_clock;}
bool nyx_payload_chainloader_is_inactive(void){return !chain;}
bool usb_device_gadget_ums_is_active(void){return !!ums;}
bool usb_device_dma_is_quiesced(void){return !usb_busy;}
bool emmc_is_quiesced(void){return !emmc_busy;}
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
int nx_emmc_bis_read(u32 a,u32 n,void *p){(void)a;(void)n;(void)p;return 1;}
int nx_emmc_bis_write(u32 a,u32 n,void *p){(void)a;(void)n;(void)p;return 1;}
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
    assert(!ram_disk_init(NULL,RAMDISK_SECTOR_SZ));
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY && ram_disk_is_active());
    assert(!ram_disk_deinit());
    unsigned *blocker[]={&usb_busy,&ums,&chain,&emmc_busy};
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
    uint32_t token=exo_usb_phy_reserve(&exo_usb_gadget_session,1);
    assert(token && exo_usb_phy_held(&exo_usb_gadget_session,token));
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY && sd_guard_active());
    assert(exo_usb_phy_quarantine(&exo_usb_gadget_session,token));
    assert(exo_ld16_finish_sd(&stage)==EXO_LD16_SD_BUSY && sd_guard_active());
    assert(!exo_usb_phy_release(&exo_usb_gadget_session,token,1));
    /* Reset the mock between owners. Production quarantine persists. */
    exo_usb_gadget_session=(struct exo_usb_session){0};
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

#ifdef TEST_LD16_INPUTS
#ifdef EXO_LD16_RETAIN
static int no_space,corrupt_copy,fail_recheck;
static unsigned rechecks;
static void *heap_ld16_alloc(u32 bytes)
{
    assert(bytes==15129343 && sd_ld16_readonly_active() && !sd_fs.open_handles);
    return no_space?NULL:malloc(bytes);
}
#endif
#include "../bootloader/skrillex_linux_direct16_inputs.h"
#include "../bdk/usb/meapi_linux_direct16_sd.h"
#include "../bdk/usb/meapi_linux_direct16_window.h"

static struct ld16_window window;
#ifdef EXO_LD16_HOLD
#include "../bdk/usb/meapi_linux_direct16_hold.h"
static struct ld16_hold hold;
static unsigned hold_calls,hold_busy,hold_short;
static u32 hold_us=UINT32_MAX-17000u;
#ifdef EXO_LD16_FENCE
#include "../bdk/usb/meapi_linux_direct16_fence.h"
static struct ld16_fence fence;
static unsigned fence_calls,se_fault,fence_lost;
static int mock_se_idle(void)
{
    assert(ld16_se_submissions_blocked() && rechecks==2);
    return !(se_fault && fence_calls==4);
}
static int mock_client_sample(struct ld16_fence_sample *s)
{
    const unsigned t=ld16_copy.ticket;
    ++fence_calls;
    assert(ld16_drivers_pinned(t) && ld16_se_submissions_blocked());
    assert(!ld16_drivers_unpin(t) && !ram_disk_guard_end(t) && !sd_ld16_readonly_end());
    assert(!ld16_with_fence(t,ld16_fence_probe,s));
    assert(!exo_usb_acquire(&exo_usb_gadget_session,EXO_USB_PASSIVE));
    assert(sd_mount()!=0 && sd_is_quiesced());
    assert(ld16_copy.allocation && !ld16_copy.released && ld16_copy.checked);
    *s=(struct ld16_fence_sample){fence_calls==2?13:5,fence_calls==4?3:2,fence_calls==5?7:0};
    return !(fence_lost && fence_calls==3);
}
#ifdef EXO_LD16_HANDOFF
static int mock_vic_sample(void)
{
    assert(fence_calls==2 && ld16_drivers_pinned(ld16_copy.ticket));
    assert(ld16_se_submissions_blocked() && ld16_drivers_blocked());
    return 1;
}
#endif
int ld16_after_recheck(unsigned ticket,const struct ld16_hold_ops *ops)
{
    struct ld16_fence_context ctx={&fence,ops,mock_se_idle,mock_client_sample
#ifdef EXO_LD16_HANDOFF
        ,mock_vic_sample
#endif
    };
    assert(!ld16_with_fence(ticket+1,ld16_fence_probe,&ctx));
    assert(!ld16_with_fence(ticket,NULL,&ctx));
    assert(!ld16_se_submissions_blocked());
    hold_us=UINT32_MAX-2048u;
    return ld16_with_fence(ticket,ld16_fence_probe,&ctx);
}
#endif
static u32 ticks_hold(void){return hold_us;}
static void delay_hold(u32 us){hold_us+=us-(hold_short&&hold_calls==7);}
static int idle_hold(void){
    return sd_ld16_readonly_active() && sd_is_quiesced() &&
        exo_ld16_sd_exclusive_window() && !(hold_busy&&hold_calls==17);
}
static int sample_hold(u32 ticket,struct ld16_window_point *sample)
{
#ifdef EXO_LD16_BANKS
    if (ld16_se_submissions_blocked()) {
        assert(ld16_drivers_pinned(ticket) && ticket==window.ticket && hold_calls==64);
        *sample=window.point[1];
        return 1;
    }
#endif
    ++hold_calls;
#ifdef EXO_LD16_RETAIN
    if (!no_space) {
        assert(ld16_copy.ticket==ticket && ld16_copy.allocation && !ld16_copy.checked);
        assert(ld16_copy.copied[0]==15128968 && ld16_copy.copied[1]==209);
        if (corrupt_copy && hold_calls==64)
            ld16_copy.data[corrupt_copy-1][ld16_copy.copied[corrupt_copy-1]-1]^=1;
    }
#endif
    const unsigned activity=starts+ends+reads+writes+syncs;
    struct sd_fat_ticket other={0};
    assert(ld16_drivers_pinned(ticket)&&!ld16_drivers_pin(ticket));
    assert(!ld16_drivers_unpin(ticket+1)&&!ld16_drivers_pinned(ticket+1));
    assert(!ram_disk_guard_end(ticket)&&!sd_ld16_readonly_end());
    assert(sd_mount()!=0&&sd_init_retry(true)!=0&&sd_initialize(true)!=0);
    assert(!sd_fat_begin(&other)&&!other.generation);
    assert(ram_disk_init(NULL,RAMDISK_SECTOR_SZ)!=0&&!ram_disk_guard_begin());
    for(unsigned n=EXO_USB_UMS;n<=EXO_USB_PASSIVE;n++){
        assert(!exo_usb_acquire(&exo_usb_gadget_session,n));
        assert(!exo_usb_request(&exo_usb_gadget_session,n,NULL,NULL));
    }
    assert(!exo_usb_phy_reserve(&exo_usb_gadget_session,1));
    assert(activity==starts+ends+reads+writes+syncs);
    *sample=window.point[1];
    sample->se_pending=hold_calls==2;
    sample->local_enabled=hold_calls==5;
    sample->pages=hold_calls==7?17:0;
    return 1;
}
int ld16_measure_hold(u32 ticket)
{
    const struct ld16_hold_ops ops={ticks_hold,delay_hold,idle_hold,sample_hold};
    assert(!ld16_drivers_pin(ticket+1)&&!ld16_drivers_blocked());
    return ld16_hold_run(&hold,&window,ticket,&ops);
}
#endif
#ifdef EXO_LD16_BANKS
enum { EXPECT_OVERLAP=0, EXPECT_SMMU=0 };
#else
enum { EXPECT_OVERLAP=128, EXPECT_SMMU=1 };
#endif
void ld16_observe_window(unsigned phase, u32 ticket)
{
    assert(phase==window.samples&&sd_ld16_readonly_active());
    assert(ram_disk_guard_held(ticket)&&!ram_disk_guard_begin());
    assert(!sd_fs.open_handles&&!f_volume_occupied("0:"));
    assert(!!sd_is_quiesced()==phase);
    struct exo_ld16_mc_snapshot mc={.present=EXO_LD16_MC_COMPLETE,
        .chip=GP_HIDREV_MAJOR_T210B01,.emem_cfg=4096};
    /* The final GEN5 block overlaps by 128 KiB. SEC starts at the end. */
    mc.region[EXO_LD16_MC_SEC]=(struct exo_ld16_mc_range){0x60000000,1,2};
    mc.region[EXO_LD16_MC_GEN5]=(struct exo_ld16_mc_range){EXPECT_OVERLAP?0x5ffe0000:0x60200000,1,1};
    struct ld16_window_point point={.busy=phase?0:2,.flags=7,.heap_span=1024,
        .pages=phase?0:12288,.local_enabled=phase*EXPECT_SMMU,.se_pending=1-phase,.held=1};
    ld16_window_record(&window,phase,ticket,point,&mc,&mc);
    assert(window.samples==phase+1&&window.point[phase].overlaps==EXPECT_OVERLAP);
}

static void check_window(const struct ld16_sd_probe *p)
{
    u8 wire[80]={0};
    assert(!ld16_window_reply(&window,p,3,wire,sizeof wire));
    assert(!ld16_window_reply(&window,p,2,wire,sizeof wire-1));
    assert(ld16_window_reply(&window,p,2,wire,sizeof wire)==80);
    const u32 fields[]={3,70,1,4096, 2,7,1024,12288,0,1,1,EXPECT_OVERLAP,
        0,7,1024,0,EXPECT_SMMU,0,1,EXPECT_OVERLAP};
    for(unsigned i=0;i<20;++i)assert(exo_cmd_get(wire+4*i)==fields[i]);
    struct ld16_window copy=window;
    struct exo_ld16_mc_snapshot mc=window.mc;
    copy.samples=1;
    ld16_window_record(&copy,1,window.ticket+1,window.point[1],&mc,&mc);
    assert(!ld16_window_reply(&copy,p,2,wire,sizeof wire));
    copy=window;copy.samples=1;mc.region[EXO_LD16_MC_GEN5].size_units=0;
    ld16_window_record(&copy,1,window.ticket,window.point[1],&mc,&mc);
    assert(!ld16_window_reply(&copy,p,2,wire,sizeof wire));
    copy=window;copy.samples=0;
    ld16_window_record(&copy,0,window.ticket,window.point[0],&mc,&window.mc);
    assert(!ld16_window_reply(&copy,p,2,wire,sizeof wire));
    copy=window;copy.point[1].held=0;
    assert(!ld16_window_reply(&copy,p,2,wire,sizeof wire));
    copy=window;copy.point[0].pages++;
    assert(!ld16_window_reply(&copy,p,2,wire,sizeof wire));
    copy=window;copy.point[1].overlaps^=128;
    assert(!ld16_window_reply(&copy,p,2,wire,sizeof wire));
    for(unsigned i=0;i<20;++i)assert(exo_cmd_get(wire+4*i)==fields[i]);
    puts("LD16 window: two guarded samples, conflict mask, torn/stale rejection PASS");
}

static void check_input_wire(struct exo_ld16_input_result results[2])
{
    struct ld16_sd_probe p={.sequence=70};
    u8 wire[128];
    assert(!ld16_sd_reserve(&p,1,70,1));
    assert(ld16_sd_reserve(&p,2,70,1));
    p.result=LD16_SD_RETIRED;
    p.flags_before=p.flags_after=7;
    p.busy_before=2;
    p.sd_before=0x1c1;
    p.sd_after=0x100;
    check_window(&p);
#ifdef EXO_LD16_HOLD
    assert(!ld16_drivers_blocked());
    if(results[1].code==LD16_INPUT_VERIFIED&&!hold_short){
        assert(hold_calls==64&&hold.last_us<hold.first_us);
        assert(!ld16_hold_reply(&hold,&window,&p,1,wire,sizeof wire));
        assert(!ld16_hold_reply(&hold,&window,&p,2,wire,47));
        assert(ld16_hold_reply(&hold,&window,&p,2,wire,sizeof wire)==48);
        const u32 expected[]={7,70,1,64,hold.first_us,hold.first_us+63000u,7,0,EXPECT_OVERLAP,1,1,17};
        for(unsigned k=0;k<12;++k) assert(exo_cmd_get(wire+4*k)==expected[k]);
        struct ld16_hold bad=hold;
        bad.ticket++;
        assert(!ld16_hold_reply(&bad,&window,&p,2,wire,sizeof wire));
        assert(exo_usb_acquire(&exo_usb_gadget_session,EXO_USB_PASSIVE));
        assert(exo_usb_stopping(&exo_usb_gadget_session,EXO_USB_PASSIVE));
        assert(exo_usb_release(&exo_usb_gadget_session,EXO_USB_PASSIVE));
        puts("LD16 driver hold: 64 exclusion probes, timer wrap, aggregates, stale ticket PASS");
#ifdef EXO_LD16_RETAIN
        const unsigned good=!no_space&&!corrupt_copy;
        assert(ld16_copy.checked==good && ld16_copy.released==!no_space);
        assert(!ld16_copy.ops && !ld16_copy.data[0] && !ld16_copy.data[1] && !ld16_copy.allocation);
        assert(rechecks==(no_space?0:corrupt_copy==1?1:2));
        struct ld16_retention r=ld16_copy;
#define RECEIPT(s,n) ld16_retained_reply(&r,&hold,&window,&p,results,s,wire,n)
        assert(!RECEIPT(3,92) && !RECEIPT(2,91));
        assert(RECEIPT(2,92)==(good?92:0));
        if (good) {
            const u32 header[]={8,70,1,64,63000,15128968,209};
            for(unsigned i=0;i<7;++i)assert(exo_cmd_get(wire+4*i)==header[i]);
            for(unsigned i=0;i<2;++i)assert(!memcmp(wire+28+32*i,results[i].sha256,32));
            r.released=0;assert(!RECEIPT(2,92));r=ld16_copy;
            ++r.ticket;assert(!RECEIPT(2,92));r=ld16_copy;
            --r.copied[0];assert(!RECEIPT(2,92));r=ld16_copy;
            r.digest[1][0]^=1;assert(!RECEIPT(2,92));
            puts("LD16 retained both inputs through SD retirement and 64 samples, SHA after hold PASS");
        }
#undef RECEIPT
#ifdef EXO_LD16_FENCE
        assert(!ld16_se_submissions_blocked());
        assert(fence_calls==(!good?0:fence_lost?3:8));
#ifdef EXO_LD16_BANKS
        assert(!ld16_banks_busy());
        if(good && !fence_lost) {
            assert(fence.banks_held==255 && fence.duplicate_refused==255 && fence.stable==255);
            puts("LD16 cooperative bank pin, duplicate refusal and retirement PASS");
        }
#endif
#define FENCE(s,n) ld16_fence_reply(&fence,&hold,&window,&p,results,s,wire,n)
        assert(!FENCE(3,48) && !FENCE(2,47));
        assert(FENCE(2,48)==(good&&!fence_lost?48:0));
        if (good&&!fence_lost) {
            const u32 receipt[]={9,70,1,8,7000,13,5,3,2,7,0,8};
#ifdef EXO_LD16_HANDOFF
            assert(fence.guarded==255 && fence.readable==2 && fence.idle==2);
            puts("LD16 VIC guarded on all samples, only clocked sample read PASS");
#endif
            for(unsigned i=0;i<12;++i)assert(exo_cmd_get(wire+4*i)==receipt[i]);
            ++fence.ticket; assert(!FENCE(2,48)); --fence.ticket;
            fence.all.rails=8; assert(!FENCE(2,48));
            puts("LD16 post-SHA submission fence: 8 samples, early release veto, stale evidence PASS");
        }
#undef FENCE
#endif
#endif
    } else {
        assert(hold_calls==(hold_short?7u:0u));
        assert(!ld16_hold_reply(&hold,&window,&p,2,wire,sizeof wire));
    }
#endif
    assert(!ld16_sd_input_report(&p,1,results,wire,sizeof wire));
    assert(!ld16_sd_input_report(&p,2,results,wire,sizeof wire-1));
    assert(ld16_sd_input_report(&p,2,results,wire,sizeof wire)==128);
    assert(exo_cmd_get(wire)==2&&exo_cmd_get(wire+4)==70);
    for(unsigned i=0;i<2;++i){
        u8 *item=wire+48+i*40;
        assert(exo_cmd_get(item)==results[i].code);
        assert(exo_cmd_get(item+4)==results[i].size);
        assert(!memcmp(item+8,results[i].sha256,32));
    }
    results[0].sha256[31]^=1;
    assert(!ld16_sd_input_report(&p,2,results,wire,sizeof wire));
    results[0].sha256[31]^=1;
    p.result=LD16_SD_REFUSED;
    assert(!ld16_sd_input_report(&p,2,results,wire,sizeof wire));
    struct exo_ld16_input_result empty[2]={0};
    assert(ld16_sd_input_report(&p,2,empty,wire,sizeof wire)==128);
}

/* Only fixture construction writes, and only to the RAM-backed FatFs.
 * Hash the host input separately from the streaming provider below. */
static void input_fixture(const char *host,const char *path,size_t size,
    const char *mode,u8 expected[32])
{
    FILE *source=fopen(host,"rb");
    u8 *bytes=malloc(size);
    assert(source&&bytes);
    assert(fread(bytes,1,size,source)==size&&fgetc(source)==EOF&&!ferror(source));
    assert(!fclose(source));
    if(!strcmp(mode,"hash"))bytes[size-1]^=1;
    if(!strcmp(mode,"size"))--size;
    unsigned len=0;
    assert(EVP_Digest(bytes,size,expected,&len,EVP_sha256(),NULL)==1&&len==32);
    if(strcmp(mode,"missing")){
        FIL file;
        UINT written=0;
        assert(f_open(&file,path,FA_WRITE|FA_CREATE_NEW)==FR_OK);
        assert(f_write(&file,bytes,size,&written)==FR_OK&&written==size);
        assert(f_close(&file)==FR_OK);
    }
    free(bytes);
}

struct input_provider {
    EVP_MD_CTX *ctx;
    struct exo_ld16_sd_stage *stage;
    const char *mode;
    const void *buffer;
    unsigned bytes,calls,failed,completed,oneshot;
    u32 replacement;
};

static int input_piece(struct input_provider *p,const void *src,uint32_t n,const char *op)
{
    assert(!p->failed&&src&&n&&n<=65536&&sd_fat_current(&p->stage->ticket));
    assert(ram_disk_guard_held(p->stage->ram_ticket));
    assert(ram_disk_init(NULL,RAMDISK_SECTOR_SZ)!=0&&!ram_disk_is_active());
    if(!p->calls++){
        p->buffer=src;
        const BYTE sector[512]={0};
        assert(disk_write(0,sector,0,1)==RES_WRPRT);
        if(!strcmp(p->mode,"stale"))++p->stage->ticket.generation;
        if(!strcmp(p->mode,"dirty"))sd_fs.wflag=1;
        if(!strcmp(p->mode,"fsinfo"))sd_fs.fsi_flag|=1;
        if(!strcmp(p->mode,"ram-replaced")){
            assert(ram_disk_guard_end(p->stage->ram_ticket));
            p->replacement=ram_disk_guard_begin();
            assert(p->replacement&&p->replacement!=p->stage->ram_ticket);
        }
    }
    assert(src==p->buffer&&!((uintptr_t)src&63)&&sd_ld16_readonly_active());
    if(!strcmp(p->mode,op)){p->failed=1;return 1;}
    p->bytes+=n;
    assert(EVP_DigestUpdate(p->ctx,src,n)==1);
    return 0;
}

static int input_start(void *ctx,void *hash,const void *src,uint32_t n)
{
    struct input_provider *p=ctx;
    assert(hash&&!p->calls&&n==65536&&EVP_DigestInit_ex(p->ctx,EVP_sha256(),NULL)==1);
    return input_piece(p,src,n,"start");
}
static int input_update(void *ctx,void *hash,const void *src,uint32_t n)
{
    struct input_provider *p=ctx;
    assert(hash&&p->bytes&&!p->completed&&n==65536);
    return input_piece(p,src,n,"update");
}
static int input_end(void *ctx,void *hash,uint64_t total,const void *src,uint32_t n)
{
    struct input_provider *p=ctx;
    unsigned len=0;
    assert(!p->completed&&total==15128968&&p->bytes+n==total);
    if(input_piece(p,src,n,"end"))return 1;
    assert(EVP_DigestFinal_ex(p->ctx,hash,&len)==1&&len==32);
    p->completed=1;
    return 0;
}
static int input_oneshot(void *ctx,void *hash,const void *src,uint32_t n)
{
    struct input_provider *p=ctx;
    unsigned len=0;
#ifdef EXO_LD16_RETAIN
    if (p->oneshot) {
        assert(rechecks<2 && ld16_drivers_pinned(p->stage->ram_ticket) && idle_hold());
        assert(!sd_fs.open_handles && !f_volume_occupied("0:") && hold_calls==64);
        assert(src==ld16_copy.data[rechecks] && n==ld16_inputs[rechecks].size &&
            !((uintptr_t)src&63u));
        ++rechecks;
        if (fail_recheck) return 1;
        assert(EVP_Digest(src,n,hash,&len,EVP_sha256(),NULL)==1 && len==32);
        return 0;
    }
#endif
    assert(p->completed&&!p->oneshot&&n==209);
    assert(EVP_DigestInit_ex(p->ctx,EVP_sha256(),NULL)==1);
    if(input_piece(p,src,n,"oneshot"))return 1;
    assert(EVP_DigestFinal_ex(p->ctx,hash,&len)==1&&len==32);
    p->oneshot=1;
    return 0;
}

static void test_ld16_inputs(const char *mode,const char *kernel,const char *initramfs)
{
    u8 expected[2][32];
    assert(sd_mount()==0&&f_mkdir("0:/skrillex")==FR_OK);
    input_fixture(kernel,EXO_LD16_KERNEL_PATH,15128968,"verified",expected[0]);
    input_fixture(initramfs,EXO_LD16_INITRAMFS_PATH,209,mode,expected[1]);
    assert(sd_unmount_checked()==0);
    const unsigned written=writes,retired=ends;
    struct exo_ld16_sd_stage stage={0};
    struct input_provider p={.ctx=EVP_MD_CTX_new(),.mode=mode,.stage=&stage};
    assert(p.ctx);
    const struct exo_sha256_stream_ops ops={input_oneshot,input_start,input_update,input_end,&p};
    struct exo_ld16_input_result out[2]={0};
    const u32 foreign=ram_disk_guard_begin();
    unsigned activity=reads+writes+starts+ends+syncs;
    assert(foreign&&!exo_ld16_verify_inputs(&stage,&ops,out));
    assert(!stage.ram_ticket&&!stage.quarantined&&!sd_ld16_readonly_active());
    assert(!p.calls&&activity==reads+writes+starts+ends+syncs&&ram_disk_guard_end(foreign));
    /* A pre-existing reader keeps its fence. Undo just our own acquisition. */
    assert(sd_ld16_readonly_begin());
    assert(!exo_ld16_verify_inputs(&stage,&ops,out)&&!stage.ram_ticket&&!stage.quarantined);
    assert(sd_ld16_readonly_active()&&!p.calls&&activity==reads+writes+starts+ends+syncs);
    assert(exo_ld16_stop_unmounted_sd()&&sd_ld16_readonly_end());
    assert(sd_mount()==0&&sd_unmount_checked()==0);
    unsigned code=!strcmp(mode,"verified")?1:!strcmp(mode,"missing")?2:
        !strcmp(mode,"size")?3:!strcmp(mode,"hash")?4:0;
#ifdef EXO_LD16_HOLD
    hold_busy=!strcmp(mode,"hold-busy");
    hold_short=!strcmp(mode,"hold-short");
    if(hold_short)code=1;
#ifdef EXO_LD16_RETAIN
    corrupt_copy=!strcmp(mode,"retain-kernel")?1:!strcmp(mode,"retain-initrd")?2:0;
    no_space=!strcmp(mode,"retain-full");
    fail_recheck=!strcmp(mode,"retain-provider");
    if(corrupt_copy||no_space)code=1;
#ifdef EXO_LD16_FENCE
    se_fault=!strcmp(mode,"fence-busy");
    fence_lost=!strcmp(mode,"fence-lost");
    if(fence_lost)code=1;
#endif
#endif
#endif
    fail_sync=!strcmp(mode,"sync");
    fail_end=!strcmp(mode,"retire");
    int ok=exo_ld16_verify_inputs(&stage,&ops,out);
    if(writes!=written||ok!=(code!=0)||!p.calls)
        fprintf(stderr,"%s ok=%d calls=%u writes=%u quarantine=%u guard=%u handles=%u wflag=%u fsi=%u\n",
            mode,ok,p.calls,writes-written,stage.quarantined,sd_guard_active(),sd_fs.open_handles,
            sd_fs.wflag,sd_fs.fsi_flag);
    assert(writes==written&&ok==(code!=0)&&p.calls);
    if(ok){
        assert(!stage.ticket.generation&&!stage.quarantined&&ends==retired+2);
        assert(!stage.ram_ticket&&!ram_disk_init(NULL,RAMDISK_SECTOR_SZ));
        assert(!ram_disk_deinit());
        assert(!f_volume_occupied("0:")&&sd_is_quiesced()&&!sd_ld16_readonly_active());
        assert(out[0].code==1&&out[0].size==15128968&&!memcmp(out[0].sha256,expected[0],32));
        assert(out[1].code==code&&out[1].size==(code==2?0u:code==3?208u:209u));
        assert(p.completed&&p.oneshot==(code==1||code==4));
        if(p.oneshot)assert(!memcmp(out[1].sha256,expected[1],32));
        check_input_wire(out);
    }else{
        const struct exo_ld16_input_result empty[2]={0};
        assert(stage.quarantined&&sd_ld16_readonly_active()&&!memcmp(out,empty,sizeof out));
#ifdef EXO_LD16_HOLD
#ifdef EXO_LD16_FENCE
        if(se_fault) {
            assert(window.samples==2 && hold_calls==64 && !hold.samples && fence_calls==4);
            assert(ld16_se_submissions_blocked() && ld16_drivers_pinned(stage.ram_ticket));
            assert(!ld16_drivers_unpin(stage.ram_ticket));
            assert(ld16_copy.checked && ld16_copy.allocation && !ld16_copy.released);
        } else
#endif
        if(hold_busy
#ifdef EXO_LD16_RETAIN
           || fail_recheck
#endif
        ){
            assert(window.samples==2&&hold_calls==(hold_busy?17u:64u)&&!hold.samples);
#ifdef EXO_LD16_RETAIN
            assert(ld16_copy.allocation && !ld16_copy.released && !ld16_copy.checked);
#endif
            assert(ld16_drivers_pinned(stage.ram_ticket));
            assert(!sd_ld16_readonly_end()&&!ram_disk_guard_end(stage.ram_ticket));
        }else
#endif
        assert(window.samples==1);
        assert(!ram_disk_guard_begin()&&stage.ram_ticket);
        if(p.replacement)assert(p.calls==1&&ram_disk_guard_held(p.replacement));
        else assert(ram_disk_guard_held(stage.ram_ticket));
        if(!strcmp(mode,"start")||!strcmp(mode,"update")||
           !strcmp(mode,"end")||!strcmp(mode,"oneshot"))assert(p.failed);
        unsigned before=reads+writes+starts+ends+syncs+p.calls;
        fail_sync=fail_end=0;
        assert(!exo_ld16_verify_inputs(&stage,&ops,out));
        assert(before==reads+writes+starts+ends+syncs+p.calls&&!memcmp(out,empty,sizeof out));
    }
    EVP_MD_CTX_free(p.ctx);
    printf("LD16 input scan on RAM FatFs, %s, %u provider calls, zero SD writes PASS\n",mode,p.calls);
}
#endif

int main(int argc,char **argv)
{
    unsigned cases=0;
    assert(sd_mount()!=0&&!f_volume_registered(&sd_fs,"0:")&&!sd_get_card_mounted());cases++;
    u8 work[4096];
#ifdef TEST_LD16_INPUTS
    if(argc==4){
        /* FAT32 enables real FSInfo updates when preparing the fixture. */
        assert(f_mkfs("0:",FM_FAT32|FM_SFD,512,work,sizeof work)==FR_OK);
        test_ld16_inputs(argv[1],argv[2],argv[3]);return 0;
    }
#endif
    assert(f_mkfs("0:",FM_FAT|FM_SFD,0,work,sizeof work)==FR_OK);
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
