/* SPDX-License-Identifier: GPL-2.0-only */
#include <bdk.h>
#include <stdlib.h>
#include <libs/fatfs/ff.h>
#include "../../exoboot/remote/usb_command.h"
#include "../../exoboot/remote/usb_rx.h"
#include "../../exoboot/remote/usb_passive.h"
#include "../../exoboot/remote/meapi_link.h"
#include "../../exoboot/remote/meapi_admin.h"
#include "../../exoboot/remote/meapi_update.h"
#include "../../exoboot/core/nyx_boot_sd.h"
#include "../../exoboot/core/nyx_ab_sd.h"
extern volatile nyx_storage_t *nyx_str;
static unsigned ab_stage_mounted(u8 *,u32,const u8 *,const struct ab_state *);
#include "../../exoboot/remote/meapi_pad.h"
#include "../../exoboot/remote/meapi_screen_pack.h"
#include "../../exoboot/remote/meapi_delta.h"
#include "../../exoboot/remote/meapi_watchdog.h"
#ifdef EXO_LD16_SD_TRIAL
#if !defined(EXO_LD16_INVENTORY) || !defined(EXO_AB_TRIAL_HOLD)
#error "SD test requires a non-confirming inventory trial"
#endif
#include "meapi_linux_direct16_sd.h"
#include "../../bootloader/skrillex_linux_direct16_sd.h"
#endif
#ifdef EXO_LD16_INVENTORY
#if !defined(EXO_AB_TRIAL_HOLD) || defined(EXO_R228_PROFILE7_LAB) || defined(EXO_R228_PROFILE14_LAB)
#error "LD16 inventory requires its own non-confirming diagnostic build"
#endif
#include "meapi_linux_direct16_release.h"
extern bool nyx_payload_chainloader_is_inactive(void);
static struct exo_ld16_release ld16_release;
static uint32_t ld16_release_flags(void)
{
    return exo_ld16_release_flags(&exo_usb_gadget_session, nyx_payload_chainloader_is_inactive());
}
/* Observe the same BDK predicates used by Profile13. Never retire an
 * active driver here. The current MEAPI session itself owns USB DMA. */
static uint32_t ld16_busy_mask(void)
{
    const struct skr_r228_profile13_platform_ownership_ops ops =
        skr_r228_profile13_platform_current_ops();
    return exo_ld16_busy_flags(&ops);
}
static int ld16_sample_mc(uint32_t offset, uint32_t *out)
{
    *out = MC(offset);
    return 1;
}
#endif
#ifdef EXO_R228_PROFILE7_LAB
#include "../../exoboot/remote/r228_profile7.h"
#endif
#ifdef EXO_R228_PROFILE14_LAB
#include "meapi_linux_direct14_assets.h"
#include "../../exoboot/remote/linux_direct14_assets.h"
#include "../../exoboot/remote/linux_direct14_lab.h"
#endif
#include <libs/compr/lz4.h>
#include <usb/usbd.h>
#include <usb/usb_session.h>
#include <soc/meapi_wdt_evidence.h>
static int wdt_observe_read(void *ctx,enum wd_observation_reg reg,uint32_t *out)
{
    (void)ctx;
    if(reg==WD_OBS_PTV)*out=TMR(TIMER_TMR9_TMR_PTV);
    else if(reg==WD_OBS_CONFIG)*out=TMR(TIMER_WDT4_CONFIG);
    else return 0;
    return 1;
}
#define EXO_STAGE_MAX (2u*1024u*1024u)
#define EXO_STAGE_CHUNK 4096u
static u8 rx[USB_EP_BUFFER_ALIGN] __attribute__((aligned(USB_EP_BUFFER_ALIGN)));
static u8 tx[USB_EP_BUFFER_ALIGN] __attribute__((aligned(USB_EP_BUFFER_ALIGN)));
static u8 data[EXO_STAGE_CHUNK] __attribute__((aligned(USB_EP_BUFFER_ALIGN)));
/* Poll the same outstanding OUT transaction until it completes. A timeout
 * never queues a second TRB. Local cancellation and disconnect tear down. */
/* Split submit from polling. The caller owns the buffer until completion or
 * controller teardown. The existing synchronous wrapper remains compatible.
 * A poll can still process controller EP0 events; it is not an IRQ handler. */
static int exo_read_begin(usb_ops_t *ops,struct exo_rx *state,u8 *buf,u32 len){
    if(!exo_rx_begin(state,len))return USB_ERROR_XFER_ERROR;
    memset(buf,0,len);
    int res=ops->usb_device_ep1_out_read(buf,len,NULL,USB_XFER_START);
    if(res)exo_rx_poll(state,0,1,0);
    return res;
}
static int exo_read_step(usb_ops_t *ops,struct exo_rx *state){
    if(state->phase!=EXO_RX_PENDING)return USB_ERROR_XFER_ERROR;
    if(btn_read_vol()==(BTN_VOL_UP|BTN_VOL_DOWN)||ops->usb_device_get_suspended()){
        exo_rx_poll(state,0,1,0);
        return USB_ERROR_USER_ABORT;
    }
    int res=ops->usbd_handle_ep0_ctrl_setup(NULL);
    if(res){
        exo_rx_poll(state,0,1,0);
        return res;
    }
    u32 got=0;
    res=ops->usb_device_ep1_out_reading_finish(&got,50000);
    exo_rx_poll(state,res==USB_ERROR_TIMEOUT,
                res!=USB_RES_OK&&res!=USB_ERROR_TIMEOUT,got);
    return res?res:(state->phase==EXO_RX_COMPLETE?USB_RES_OK:USB_ERROR_XFER_ERROR);
}
static int exo_read(usb_ops_t *ops,u8 *buf,u32 len,void (*maintenance)(bool)){
    struct exo_rx state={0};
    u32 last=get_tmr_ms();
    int res=exo_read_begin(ops,&state,buf,len);
    if(res)return res;
    do{
        res=exo_read_step(ops,&state);
        if((u32)(get_tmr_ms()-last)>=5000){
            if(maintenance)maintenance(false);
            last=get_tmr_ms();
        }
    }while(state.phase==EXO_RX_PENDING);
    return res;
}

/* Publish only a new candidate after SHA256 of received bytes and readback.
 * Never replace the running Nyx, runtime, payload, or a previous candidate. */
static unsigned exo_stage(u8 *buf,u32 len,u32 slot,const u8 *sha){
    static const char *const part[]={NULL,EXO_NYX_PART,"exoboot/usb-skrillex.part"};
    static const char *const dst[]={NULL,EXO_NYX_STAGE,"exoboot/usb-skrillex.bin"};
    u8 actual[32] __attribute__((aligned(16)));
    if(slot<1||slot>2||!buf||!len||len>EXO_STAGE_MAX)return EXO_BAD_ARGUMENT;
    if(slot==1&&!ma_image_valid(buf,len))return EXO_BAD_ARGUMENT;
    if(se_sha_hash_256_oneshot(actual,buf,len)||memcmp(actual,sha,32))return EXO_HASH;
    bool mount_here=!sd_get_card_mounted();
    if(mount_here&&sd_mount())return EXO_IO;
    unsigned status=EXO_IO;
    FIL f; UINT n=0; FRESULT fr;
    if(slot==1){
        struct ab_state r[2];int i=ab_load(r);
        if(i!=-1){
            status=i<0?EXO_BUSY:ab_stage_mounted(buf,len,sha,&r[i]);
            goto done;
        }
    }
    if(f_stat(dst[slot],NULL)!=FR_NO_FILE)goto done;
    fr=f_open(&f,part[slot],FA_WRITE|FA_CREATE_NEW);
    if(fr!=FR_OK)goto done;
    fr=f_write(&f,buf,len,&n);
    if(fr==FR_OK&&n==len)fr=f_sync(&f);else fr=FR_DISK_ERR;
    FRESULT close_fr=f_close(&f);
    if(fr!=FR_OK||close_fr!=FR_OK)goto done;
    fr=f_open(&f,part[slot],FA_READ|FA_OPEN_EXISTING);
    if(fr!=FR_OK)goto done;
    n=0;
    if(f_size(&f)!=len)fr=FR_DISK_ERR;
    else fr=f_read(&f,buf,len,&n);
    close_fr=f_close(&f);
    if(fr!=FR_OK||close_fr!=FR_OK||n!=len)goto done;
    if(se_sha_hash_256_oneshot(actual,buf,len)||memcmp(actual,sha,32)){status=EXO_HASH;goto done;}
    if(f_rename(part[slot],dst[slot])!=FR_OK)goto done;
    status=EXO_OK;
done:
    if(mount_here)sd_unmount();
    return status;
}
int exo_usb_command_session(u16 vid,u16 pid,u32 *action,void (*maintenance)(bool),int (*probe)(u32 *),void (*notify)(const char *)) {
    usb_ops_t ops={0};
    u32 mailbox[87]={0}; bool snapshot_valid=false;
    u32 seq=1,pending=0,slot=0,size=0,received=0;
    void *allocation=NULL;u8 *staged=NULL;
    int result=USB_ERROR_INIT;
    bool edci=hw_get_chip_id()==GP_HIDREV_MAJOR_T210;
    if(!action||!vid||!pid||vid==0xffff||pid==0xffff)return result;
    *action=0;
    if(edci)usb_device_get_ops(&ops);else xusb_device_get_ops(&ops);
    if(!ops.usb_device_init||!ops.usbd_end||!ops.usbd_is_quiesced||!ops.usb_device_ep1_out_read||
       !ops.usb_device_ep1_out_reading_finish||!ops.usb_device_ep1_in_write||
       !ops.usbd_handle_ep0_ctrl_setup||!ops.usb_device_get_suspended)return result;
    if(!meapi_usb_request(EXO_USB_REMOTE))return USB_ERROR_INIT;
    result=ops.usb_device_init();
    if(result){
        (void)usb_ops_stop_teardown_release(&ops,&exo_usb_gadget_session,
            EXO_USB_REMOTE,false);
        return result;
    }
    result=edci?usb_device_enumerate_exr(vid,pid,true):xusb_device_enumerate_exr(vid,pid,true);
    if(result)goto done;
    if(!exo_usb_running(&exo_usb_gadget_session,EXO_USB_REMOTE)){result=USB_ERROR_INIT;goto done;}
    if(notify)notify("Connected - commands enabled. Both volume buttons cancel.");
    while(!pending){
        u32 sent=0;
        result=exo_read(&ops,rx,EXO_CMD_SIZE,maintenance);
        if(result)break;
        unsigned status=exo_cmd_check(rx,EXO_CMD_SIZE,seq);
        u32 op=exo_cmd_get(rx+12),arg=exo_cmd_get(rx+20),arg2=exo_cmd_get(rx+24);
        if(status==EXO_BAD_FRAME||status==EXO_BAD_SEQUENCE){result=USB_ERROR_XFER_ERROR;break;}
        u32 a=0,b=0;
        if(!status){
            switch(op){
            case EXO_PING:a=EXO_CMD_VERSION;b=0xfffu;break;
            case EXO_STATUS:a=hw_get_chip_id();b=sd_get_card_mounted()?1:0;break;
            case EXO_PROBE:
                if(staged){status=EXO_BUSY;break;}
                snapshot_valid=false;memset(mailbox,0,sizeof mailbox);
                if(!probe||probe(mailbox)){status=EXO_IO;break;}
                snapshot_valid=true;a=mailbox[0];b=87;break;
            case EXO_MAILBOX:
                if(!snapshot_valid||arg>=87){status=EXO_BAD_ARGUMENT;break;}
                a=mailbox[arg];b=arg+1<87?mailbox[arg+1]:0;break;
            case EXO_STAGE_BEGIN:
                if(staged){status=EXO_BUSY;break;}
                if(arg<1||arg>2||!arg2||arg2>EXO_STAGE_MAX){status=EXO_BAD_ARGUMENT;break;}
                allocation=malloc(arg2+USB_EP_BUFFER_ALIGN-1);
                if(!allocation){status=EXO_IO;break;}
                staged=(u8*)(((uintptr_t)allocation+USB_EP_BUFFER_ALIGN-1)&~(uintptr_t)(USB_EP_BUFFER_ALIGN-1));
                slot=arg;size=arg2;received=0;a=EXO_STAGE_CHUNK;b=size;break;
            case EXO_STAGE_DATA:
                if(!staged||arg!=received||!arg2||arg2>EXO_STAGE_CHUNK||arg2>size-received){
                    result=USB_ERROR_XFER_ERROR;goto done;
                }
                result=exo_read(&ops,data,arg2,maintenance);
                if(result)goto done;
                memcpy(staged+received,data,arg2);received+=arg2;a=received;b=size;break;
            case EXO_STAGE_FINISH:
                if(!staged||received!=size){result=USB_ERROR_XFER_ERROR;goto done;}
                result=exo_read(&ops,data,32,maintenance);
                if(result)goto done;
                status=exo_stage(staged,size,slot,data);
                if(!status){a=size;b=slot;}
                if(allocation)free(allocation);allocation=NULL;staged=NULL;size=received=slot=0;break;
            case EXO_STAGE_ABORT:
                if(allocation)free(allocation);allocation=NULL;staged=NULL;size=received=slot=0;break;
            default:
                if(staged)status=EXO_BUSY;
                break;
            }
        }
        exo_cmd_frame(tx,seq,op,status,a,b);
        result=ops.usb_device_ep1_in_write(tx,EXO_CMD_SIZE,&sent,USB_XFER_SYNCED_CMD);
        if(result||sent!=EXO_CMD_SIZE){if(!result)result=USB_ERROR_XFER_ERROR;break;}
        if(!status&&op>=EXO_EXIT&&op<=EXO_POWEROFF)pending=op;
        if(++seq==0){result=USB_ERROR_XFER_ERROR;break;}
    }
done:
    if(!usb_ops_stop_teardown_release(&ops,&exo_usb_gadget_session,
        EXO_USB_REMOTE,true))result=USB_ERROR_XFER_ERROR;
    if(allocation)free(allocation);
    if(!result)*action=pending;
    return result;
}

/* No UI references; scheduler may service this adapter between local tasks.
 * Only PING/STATUS/EXIT are accepted. Privileged commands stay in the
 * explicit local-consent path until authentication and arbitration exist. */
static struct exo_passive passive;
static struct meapi_link mux_link;
static u64 passive_rx_bytes, passive_tx_bytes, passive_bulk_errors;

void exo_usb_link_stats(exo_usb_link_stats_t *out)
{
    if (!out) return;
    out->rx_bytes = passive_rx_bytes;
    out->tx_bytes = passive_tx_bytes;
    out->bulk_errors = passive_bulk_errors;
    out->enumerated = exo_usb_gadget_session.owner == EXO_USB_PASSIVE &&
        exo_usb_gadget_session.phase == EXO_USB_RUNNING;
    out->mux_hello = out->enumerated && mux_link.phase == ML_RUN && mux_link.generation != 0;
}
static u8 *screen_pixels,*delta_base;
static u32 delta_id;
static u32 screen_started,mux_tx_started;
static const void *(*screen_source)(void);
static void screen_release(void)
{
    ms_clear(&mux_link.screen);
    if(screen_pixels)free(screen_pixels);
    screen_pixels=NULL;
}
static int screen_offer(const void *pixels,size_t size)
{
    if(mux_link.phase!=ML_RUN||!mux_link.generation||!pixels||size!=MS_SIZE)return 0;
    screen_release();
    screen_pixels=malloc(size);
    if(!screen_pixels)return 0;
    memcpy(screen_pixels,pixels,size);
    if(!ms_offer(&mux_link.screen,screen_pixels,size,mux_link.generation)){
        screen_release();return 0;
    }
    screen_started=get_tmr_ms();
    return 1;
}
void exo_usb_screen_set_source(const void *(*source)(void))
{
    screen_source=source;
}
static int screen_capture_request(void)
{
    if(!screen_source)return 0;
    const void *pixels=screen_source();
    return pixels&&screen_offer(pixels,MS_SIZE);
}
static int screen_capture_lz4(void)
{
    if(!screen_capture_request())return 0;
    u8 *packed=malloc(MS_SIZE);
    void *state=malloc(LZ4_sizeofState());
    size_t len=0;
    if(packed&&state)len=msp_pack(screen_pixels,packed,MS_SIZE,state,LZ4_compress_fast_extState);
    if(state)free(state);
    if(!len){if(packed)free(packed);return 1;}
    screen_release();
    screen_pixels=packed;
    if(!ms_offer_encoded(&mux_link.screen,packed,len,mux_link.generation)){
        screen_release();return 0;
    }
    screen_started=get_tmr_ms();
    return 1;
}
static void delta_reset(void)
{
    free(delta_base);delta_base=NULL;delta_id=0;
}
static uint32_t screen_capture_delta(uint32_t base_id,int compressed)
{
    if(delta_id==0xffffffffu||!screen_capture_request())return 0;
    u8 *packed=malloc(MS_SIZE+4);
    size_t len=0;
    void *state=packed?malloc(LZ4_sizeofState()):NULL;
    if(packed&&delta_base&&base_id&&base_id==delta_id){
        if(compressed&&state)
            len=md_pack2(delta_base,screen_pixels,packed,MS_SIZE,state,LZ4_compress_fast_extState);
        if(!len)len=md_pack(delta_base,screen_pixels,packed,MS_SIZE);
    }
    if(packed&&!len&&state){
        size_t n=msp_pack(screen_pixels,packed+4,MS_SIZE,state,LZ4_compress_fast_extState);
        if(n&&n+4<MS_SIZE){exo_cmd_put(packed,MD_KEY);len=n+4;}
    }
    free(state);
    if(!delta_base)delta_base=malloc(MS_SIZE);
    if(delta_base)memcpy(delta_base,screen_pixels,MS_SIZE);
    if(len){
        screen_release();screen_pixels=packed;
        if(!ms_offer_encoded(&mux_link.screen,packed,len,mux_link.generation)){
            screen_release();delta_reset();return 0;
        }
    }else free(packed);
    screen_started=get_tmr_ms();
    return ++delta_id;
}
/* Fixed-path, authenticated preboot management. Key provisioned once by owner. */
static u8 admin_key[32] __attribute__((aligned(64))),admin_nonce[32] __attribute__((aligned(64)));
static bool admin_enabled,admin_challenged;
static u32 admin_gen,admin_size,admin_received,admin_pending,admin_ready,admin_x,admin_y,admin_pressed_at;
static u8 *admin_image;
static bool admin_pointer;
static struct meapi_pad admin_pad;
static u32 admin_pointer_samples;
static size_t (*admin_interface)(u32,const u8 *,size_t,u8 *,size_t,int);
static void (*admin_interface_disconnected)(u32);
static u32 (*admin_route)(void);
static u32 (*admin_telemetry_snapshot)(u32,u32,u32,u8 *,u32);
static u32 (*admin_telemetry_history)(u32,u32,u32,u32,u8 *,u32);

void exo_usb_admin_set_telemetry(u32 (*snapshot)(u32,u32,u32,u8 *,u32),
    u32 (*history)(u32,u32,u32,u32,u8 *,u32))
{
    admin_telemetry_snapshot=snapshot;
    admin_telemetry_history=history;
}
static bool (*admin_power_allowed)(void);
static bool (*admin_pcie_evidence)(u32 words[8]);
static bool (*admin_pcie_supplies)(u32 words[8]);
static bool (*admin_uphy_clock)(u32 words[4]);
static bool (*admin_pcie_fps)(u32 words[8]);
static bool admin_assets_idle(void)
{
#ifdef EXO_R228_PROFILE14_LAB
    return exo_usb_linux_direct14_assets_idle();
#else
    return true;
#endif
}
#if defined(EXO_R228_PROFILE14_LAB) || defined(EXO_LD16_SD_TRIAL)
static bool admin_input_idle(void)
{
    return !admin_pointer && !mp_live(&admin_pad, get_tmr_ms());
}
#endif
#ifdef EXO_LD16_SD_TRIAL
#ifdef EXO_LD16_PLATFORM
#include "../../exoboot/core/linux_direct16_ipl_trace.h"
#include "../../exoboot/core/linux_direct16_power.h"
static uint32_t ld16_pre_nyx[4], ld16_pre_nyx_valid, ld16_entry_cpu;
static uint32_t ld16_entry_slow;
#endif
static struct ld16_sd_probe ld16_probe;
static bool (*ld16_sd_ui_allowed)(struct exo_ld16_ui_sample *);
void exo_usb_ld16_sd_bind(const struct ab_state *ab, u32 marker,
    bool (*eligible)(struct exo_ld16_ui_sample *))
{
    if(ld16_probe.sequence||hw_get_chip_id()!=GP_HIDREV_MAJOR_T210B01)return;
    ld16_probe.sequence=ld16_sd_trial_sequence(ab,marker);
#ifdef EXO_LD16_PLATFORM
    if (ld16_probe.sequence)
        ld16_pre_nyx_valid=exo_ld16_ipl_read(nyx_str->rsdv0,ab,marker,ld16_pre_nyx);
#endif
    ld16_sd_ui_allowed=eligible;
}
static uint32_t ld16_sd_card_state(void)
{
    return (sd_get_card_initialized()?1u:0u)|(sd_get_card_mounted()?2u:0u)|
        (f_volume_occupied("0:")?4u:0u)|(sd_guard_active()?8u:0u)|
        (sd_fs.open_handles?16u:0u)|((sd_fs.wflag||(sd_fs.fsi_flag&1))?32u:0u)|
        (sd_storage.initialized?64u:0u)|(clock_sdmmc_is_active(SDMMC_1)?128u:0u)|
        (sdmmc_get_sd_inserted()?256u:0u);
}
static int ld16_sd_gate(void)
{
    return ld16_sd_ui_allowed&&ld16_sd_ui_allowed(NULL)&&admin_power_allowed&&
        admin_power_allowed()&&admin_input_idle()&&!admin_image&&!admin_pending&&
        !admin_ready&&sd_ld16_controller_ready();
}
static int ld16_sd_after_release(void)
{
    return mux_link.phase==ML_OFF&&passive.phase==EXOP_OFF&&
        exo_ld16_sd_exclusive_window()&&ld16_sd_gate();
}
static int ld16_sd_ready(void){return sdmmc_storage_sd_ready(&sd_storage)==0;}
#ifdef EXO_LD16_SD_INPUTS
#include "meapi_asset_sha.h"
static struct exo_ld16_input_result ld16_results[2];
static struct exo_ld16_sd_stage ld16_stage;
#ifdef EXO_LD16_WINDOW
#include "meapi_linux_direct16_window.h"
static struct ld16_window ld16_window;
/* Observe the first-trial admission conditions without reserving the
 * probe, opening a volume, issuing CMD13 or changing the UI. The action
 * always re-evaluates its own gate regardless of a previous sample. */
static size_t ld16_admission_report(u8 *out,size_t cap)
{
    const u32 flags=(mux_link.phase==ML_RUN?1u:0u)|
        (exo_usb_gadget_session.owner==EXO_USB_PASSIVE?2u:0u)|
        (exo_usb_gadget_session.phase==EXO_USB_RUNNING?4u:0u)|
        (ld16_sd_ui_allowed?8u:0u)|
        (ld16_sd_ui_allowed&&ld16_sd_ui_allowed(NULL)?16u:0u)|
        (admin_power_allowed&&admin_power_allowed()?32u:0u)|
        (admin_input_idle()?64u:0u)|
        (!admin_image&&!admin_pending&&!admin_ready?128u:0u);
    const u32 fields[]={4,ld16_probe.sequence,ld16_release.current,flags,
        ld16_sd_card_state(),ld16_busy_mask(),!!sd_ld16_controller_ready(),
        !ld16_probe.session&&!ld16_probe.result};
    _Static_assert(sizeof fields==32,"LD16 admission schema");
    if(!out||cap<sizeof fields||!ld16_release.current||ld16_release.current==UINT32_MAX)
        return 0;
    for(unsigned i=0;i<8;++i)exo_cmd_put(out+i*4,fields[i]);
    return sizeof fields;
}

/* Authenticated first-trial observation. Compare SIO with the existing
 * HOME GPIO substitution. Never poll the controller from the USB handler. */
static size_t ld16_sio_report(u8 *out,size_t cap)
{
    struct jc_sio_observation s;
    if(!out||cap<32||!ld16_probe.sequence||!ld16_release.current||
       ld16_release.current==UINT32_MAX||!jc_sio_observe(&s))return 0;
    const u32 fields[]={6,ld16_probe.sequence,ld16_release.current,s.reports,
        s.age_ms,s.raw,s.effective,s.flags};
    _Static_assert(sizeof fields==32,"LD16 SIO schema");
    for(unsigned i=0;i<8;++i)exo_cmd_put(out+i*4,fields[i]);
    return sizeof fields;
}

static size_t ld16_ui_report(u8 *out,size_t cap)
{
    struct exo_ld16_ui_sample ui={0};
    if(!out||cap<24||!ld16_sd_ui_allowed||!ld16_release.current||
       ld16_release.current==UINT32_MAX)return 0;
    const bool eligible=ld16_sd_ui_allowed(&ui);
    if(eligible!=(ui.passed==255u))return 0;
    const u32 fields[]={5,ld16_probe.sequence,ld16_release.current,
        ui.passed,ui.activity,ui.age_ms};
    _Static_assert(sizeof fields==24,"LD16 UI schema");
    for(unsigned i=0;i<6;++i)exo_cmd_put(out+i*4,fields[i]);
    return sizeof fields;
}

static int ld16_sample_point(u32 ticket, struct ld16_window_point *out,
    struct exo_ld16_mc_snapshot *geometry)
{
    struct exo_ld16_mc_snapshot first={0}, last={0};
    struct ld16_window_point point={0};
    heap_monitor_t heap={0};
    u32 pages=0, enabled=0;
    const u32 chip=hw_get_chip_id();
    point.busy=ld16_busy_mask();
    point.flags=ld16_release_flags();
    if(!ram_disk_guard_held(ticket)||!sd_ld16_readonly_active()||
       chip!=GP_HIDREV_MAJOR_T210B01||
       !exo_ld16_sample_geometry(chip,ld16_sample_mc,&first)||
       !smmu_ld16_observe(&pages,&enabled))return 0;
    point.pages=pages;
    point.local_enabled=enabled;
    /* Same software heap monitor used for telemetry. Only the SE write
     * queue bit is sampled. No table walk or configuration change. */
    heap_monitor(&heap,false);
    point.heap_span=heap.total;
    point.se_pending=!!(AHB_GIZMO(AHB_ARBITRATION_AHB_MEM_WRQUE_MST_ID)&MEM_WRQUE_SE_MST_ID);
    if(!exo_ld16_sample_geometry(chip,ld16_sample_mc,&last)||
       point.busy!=ld16_busy_mask()||point.flags!=ld16_release_flags()||
       !sd_ld16_readonly_active()||memcmp(&first,&last,sizeof first))return 0;
    point.held=ram_disk_guard_held(ticket);
    *geometry=first;
    *out=point;
    return 1;
}
void ld16_observe_window(unsigned phase, u32 ticket)
{
    struct exo_ld16_mc_snapshot mc;
    struct ld16_window_point point;
    if(ld16_sample_point(ticket,&point,&mc))
        ld16_window_record(&ld16_window,phase,ticket,point,&mc,&mc);
}
#ifdef EXO_LD16_HOLD
#include "meapi_linux_direct16_hold.h"
static struct ld16_hold ld16_hold;
#ifdef EXO_LD16_FENCE
#include "meapi_linux_direct16_fence.h"
#include <soc/pmc.h>
#include <soc/clock.h>
static struct ld16_fence ld16_fence;

static int ld16_se_idle(void)
{
    /* Use the same completion/error predicates as _se_op_wait. Also
     * require the T210B01 memory interface and write queue to be idle
     * after the input-only SHA operation. No clear-on-write operations. */
    const u32 status=SE(SE_STATUS_REG), irq=SE(SE_INT_STATUS_REG);
    return !(status & (SE_STATUS_STATE_MASK|SE_STATUS_MEM_IF_BUSY)) &&
        (irq & (SE_INT_OP_DONE|SE_INT_ERR_STAT))==SE_INT_OP_DONE &&
        !SE(SE_ERR_STATUS_REG) &&
        !(AHB_GIZMO(AHB_ARBITRATION_AHB_MEM_WRQUE_MST_ID)&MEM_WRQUE_SE_MST_ID);
}

static u32 ld16_clients(u32 l,u32 h,u32 x,u32 v)
{
    return ((l>>CLK_L_DISP1)&1u) | (((l>>CLK_L_DISP2)&1u)<<1) |
        (((l>>CLK_L_HOST1X)&1u)<<2) | (((x>>CLK_X_VIC)&1u)<<3) |
        (((h>>CLK_H_AHBDMA)&1u)<<4) | (((h>>CLK_H_APBDMA)&1u)<<5) |
        (((v>>CLK_V_CPUG)&1u)<<6);
}
static u32 ld16_rails(u32 status)
{
    return ((status>>POWER_RAIL_CRAIL)&1u) | (((status>>POWER_RAIL_C0NC)&1u)<<1) |
        (((status>>POWER_RAIL_CE0)&1u)<<2);
}
static int ld16_client_sample(struct ld16_fence_sample *s)
{
    const u32 regs[]={CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_L),
        CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_H),CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_X),
        CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V),CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_L),
        CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_H),CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_X),
        CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_V),PMC(APBDEV_PMC_PWRGATE_STATUS)};
    for(unsigned i=0;i<sizeof regs/sizeof *regs;++i) if(regs[i]==UINT32_MAX)return 0;
    s->clocks=ld16_clients(regs[0],regs[1],regs[2],regs[3]);
    s->resets=ld16_clients(regs[4],regs[5],regs[6],regs[7]);
    s->rails=ld16_rails(regs[8]);
    return 1;
}
#ifdef EXO_LD16_ORIGIN
/* No timers, storage, SE operations, writes to hardware, or CPU control.
 * Keep the two initial snapshots private until the first held USB trial. */
static struct ld16_fence_sample ld16_initial[2];
static unsigned ld16_origin_count;
static int ld16_origin_read(struct ld16_fence_sample *s)
{
    struct ld16_fence_sample second;
    return ld16_client_sample(s) && ld16_client_sample(&second) &&
        s->clocks==second.clocks && s->resets==second.resets && s->rails==second.rails;
}
void ld16_origin_capture(unsigned phase)
{
#ifdef EXO_LD16_PLATFORM
    if (!phase) {
        const u32 cluster=FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL);
        const u32 first=ld16_cpu_read();
        ld16_entry_cpu=first==ld16_cpu_read()?first:UINT32_MAX;
        ld16_entry_slow=cluster!=UINT32_MAX &&
            cluster==FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL)?
            (cluster&CLUSTER_CTRL_ACTIVE_SLOW):UINT32_MAX;
    }
#endif
    if (phase>=2 || phase!=ld16_origin_count ||
        !ld16_origin_read(&ld16_initial[phase])) {
        ld16_origin_count=UINT32_MAX;
        return;
    }
    ++ld16_origin_count;
}
static size_t ld16_origin_reply(u8 *out,size_t cap)
{
    struct ld16_fence_sample live;
    if (!out || cap<48 || ld16_origin_count!=2 || !ld16_probe.sequence ||
        ld16_release.current!=1 || ld16_probe.session || ld16_probe.result ||
        !ld16_origin_read(&live)) return 0;
    const u32 fields[]={10,ld16_probe.sequence,ld16_release.current,
        ld16_initial[0].clocks,ld16_initial[0].resets,ld16_initial[0].rails,
        ld16_initial[1].clocks,ld16_initial[1].resets,ld16_initial[1].rails,
        live.clocks,live.resets,live.rails};
    _Static_assert(sizeof fields==48,"origin schema");
    for (unsigned i=0;i<12;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
#endif
#ifdef EXO_LD16_HANDOFF
#include <display/vic.h>
_Static_assert(PMC_BASE+APBDEV_PMC_PWRGATE_STATUS==0x7000e438,"Nyx vector read");
_Static_assert(LD16_FENCE_SAMPLES==8,"VIC masks");
#ifdef EXO_LD16_PLATFORM
_Static_assert(CLOCK_BASE+CLK_RST_CONTROLLER_RST_CPU_CMPLX_SET==0x60006340 &&
    FLOW_CTLR_BASE+FLOW_CTLR_BPMP_CLUSTER_CONTROL==0x60007098 &&
    CLUSTER_CTRL_ACTIVE_SLOW==1,"vector reset and cluster read");
volatile u32 ld16_vector_pair[5];
#else
volatile u32 ld16_vector_pair[3];
#endif
static size_t ld16_handoff_reply(u8 *out,size_t cap)
{
    u8 scratch[LD16_FENCE_BYTES];
    const struct ld16_fence *f=&ld16_fence;
    const u32 first=ld16_vector_pair[0], second=ld16_vector_pair[1];
    if (!out || cap<60 || ld16_vector_pair[2]!=1 || first==UINT32_MAX ||
        second==UINT32_MAX || ld16_rails(first)!=ld16_rails(second) ||
        ld16_origin_count!=2 || ld16_probe.session!=1 || f->guarded!=255 ||
        (f->readable & ~f->guarded) || (f->idle & ~f->readable) ||
        (f->readable==255 && (!(f->all.clocks&8) || (f->any.resets&8))) ||
        !ld16_fence_reply(f,&ld16_hold,&ld16_window,&ld16_probe,ld16_results,
                          ld16_release.current,scratch,sizeof scratch)) return 0;
    const u32 fields[]={11,ld16_probe.sequence,ld16_probe.session,
        ld16_rails(first),ld16_initial[0].rails,ld16_initial[1].rails,
        f->all.clocks,f->any.resets,f->any.rails,f->all.rails,
        f->count,f->elapsed,f->readable,f->idle,f->guarded};
    _Static_assert(sizeof fields==60,"handoff schema");
    for (unsigned i=0;i<15;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
#endif
#ifdef EXO_LD16_PLATFORM
/* Pre-window observations in a first B trial only. No request for SD,
 * memory allocation, CPU control or other change of hardware state.
 * Retain a separately testable function in the diagnostic ELF. */
__attribute__((noipa))
static size_t ld16_vector_reply(u8 *out,size_t cap)
{
    const u32 rails=ld16_vector_pair[0],rails2=ld16_vector_pair[1];
    const u32 reset=ld16_vector_pair[3];
    if (!out || cap<52 || ld16_vector_pair[2]!=1 || rails==UINT32_MAX ||
        rails2==UINT32_MAX || ld16_rails(rails)!=ld16_rails(rails2) ||
        reset!=ld16_vector_pair[4] || (reset & ~0x61010003u) ||
        ld16_entry_cpu>127 || ld16_entry_slow>1 || ld16_origin_count!=2 ||
        !ld16_probe.sequence || ld16_release.current!=1 ||
        ld16_probe.session || ld16_probe.result) return 0;
    const u32 cluster=FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL);
    const u32 cpu=ld16_cpu_read();
    struct ld16_fence_sample live;
    if (cluster==UINT32_MAX || cpu>127 || !ld16_origin_read(&live) ||
        cpu!=ld16_cpu_read() ||
        cluster!=FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL)) return 0;
    const u32 fields[]={13,ld16_probe.sequence,ld16_release.current,
        ld16_rails(rails),ld16_cpu_fields(reset,0,0),(reset>>1)&1u,
        ld16_entry_cpu,ld16_entry_slow,live.clocks,live.rails,cpu,
        cluster&CLUSTER_CTRL_ACTIVE_SLOW,
        exo_ld16_power_conflict(live.clocks,live.rails,cpu)};
    _Static_assert(sizeof fields==52,"vector schema");
    for (unsigned i=0;i<13;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
static size_t ld16_platform_reply(u8 *out,size_t cap)
{
    u8 handoff[60];
    if (!out || cap<72 || ld16_handoff_reply(handoff,sizeof handoff)!=sizeof handoff)
        return 0;
    const struct ld16_fence *f=&ld16_fence;
    const u32 unknown=UINT32_MAX;
    const u32 fields[]={12,ld16_probe.sequence,ld16_probe.session,f->count,f->elapsed,
        exo_cmd_get(handoff+12),ld16_pre_nyx_valid,
        ld16_pre_nyx_valid?ld16_pre_nyx[0]:unknown,
        ld16_pre_nyx_valid?ld16_pre_nyx[1]:unknown,
        ld16_pre_nyx_valid?ld16_pre_nyx[2]:unknown,
        ld16_pre_nyx_valid?ld16_pre_nyx[3]:unknown,
        ld16_entry_cpu,f->cpu.readable,f->cpu.any,f->cpu.all,
        f->dc.readable,f->dc.any,f->dc.all};
    _Static_assert(sizeof fields==72,"platform schema");
    for (unsigned i=0;i<18;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
#ifdef EXO_LD16_BANKS
static size_t ld16_banks_reply(u8 *out,size_t cap)
{
    u8 scratch[72];
    const struct ld16_fence *f=&ld16_fence;
    if (!out || cap<48 || ld16_banks_busy() || f->banks_held!=255 ||
        f->duplicate_refused!=255 || f->stable>255 ||
        ld16_platform_reply(scratch,sizeof scratch)!=sizeof scratch) return 0;
    const u32 fields[]={14,ld16_probe.sequence,ld16_probe.session,f->count,f->elapsed,
        2048,EXO_LD16_MIN_RAM/SZ_2M,1,f->banks_held,f->duplicate_refused,f->stable,1};
    _Static_assert(sizeof fields==48,"local bank schema");
    for (unsigned i=0;i<12;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
#endif
#endif
int ld16_after_recheck(unsigned ticket,const struct ld16_hold_ops *ops)
{
    struct ld16_fence_context ctx={&ld16_fence,ops,ld16_se_idle,ld16_client_sample
#ifdef EXO_LD16_HANDOFF
        ,vic_ld16_sample
#endif
    };
    return ld16_with_fence(ticket,ld16_fence_probe,&ctx);
}
#endif
static int ld16_hold_idle(void)
{
    return sd_ld16_readonly_active() && !f_volume_occupied("0:") && !sd_fs.open_handles &&
        clock_sdmmc1_is_stopped() && !ld16_busy_mask() && ld16_release_flags()==7 &&
        exo_ld16_sd_exclusive_window();
}
static int ld16_hold_observe(u32 ticket,struct ld16_window_point *p)
{
    struct exo_ld16_mc_snapshot mc;
    return ld16_sample_point(ticket,p,&mc) && !memcmp(&mc,&ld16_window.mc,sizeof mc) &&
        ld16_window_overlap(&mc,&p->overlaps);
}
int ld16_measure_hold(u32 ticket)
{
    const struct ld16_hold_ops ops={get_tmr_us,usleep,ld16_hold_idle,ld16_hold_observe};
    return ld16_hold_run(&ld16_hold,&ld16_window,ticket,&ops);
}
#endif
#endif
#endif
static int ld16_sd_retire(void)
{
#ifdef EXO_LD16_SD_INPUTS
    return exo_ld16_verify_inputs(&ld16_stage, &asset_sha_ops, ld16_results) &&
        clock_sdmmc1_is_stopped();
#else
    return exo_ld16_stop_unmounted_sd() && clock_sdmmc1_is_stopped();
#endif
}
static uint32_t ld16_sd_ticks(void){return get_tmr_ms();}
int exo_usb_ld16_sd_finish(void)
{
    const struct ld16_sd_ops ops={ld16_sd_ticks,ld16_busy_mask,ld16_release_flags,
        ld16_sd_card_state,ld16_sd_after_release,ld16_sd_ready,ld16_sd_retire};
    /* A failed USB stop is not a clean refusal. Do not start discovery
     * or the GUI again while hardware ownership is uncertain. */
    if(mux_link.phase!=ML_OFF||passive.phase!=EXOP_OFF||
       !usb_device_dma_is_quiesced())return 0;
    return ld16_sd_run(&ld16_probe,&ld16_release,&ops);
}
#endif
#ifdef EXO_R228_PROFILE7_LAB
static bool (*admin_r228_can_start)(void);
static bool (*admin_r228_quarantined)(void);
static size_t (*admin_r228_status)(u8 *out,size_t capacity);
static size_t (*admin_r228_read)(u32 run_id,u32 offset,u32 words,
                                u8 *out,size_t capacity);
void exo_usb_admin_set_r228(bool (*can_start)(void),bool (*quarantined)(void),
    size_t (*status)(u8 *,size_t),
    size_t (*read)(u32,u32,u32,u8 *,size_t))
{
    admin_r228_can_start=can_start;
    admin_r228_quarantined=quarantined;
    admin_r228_status=status;
    admin_r228_read=read;
}
#endif
#ifdef EXO_R228_PROFILE14_LAB
static bool (*admin_linux_direct14_can_start)(void);
static bool (*admin_linux_direct14_quarantined)(void);
static size_t (*admin_linux_direct14_status)(u8 *out,size_t capacity);
static size_t (*admin_linux_direct14_read)(u32 run_id,u32 offset,u32 words,
                                          u8 *out,size_t capacity);
void exo_usb_admin_set_linux_direct14(bool (*can_start)(void),
    bool (*quarantined)(void), size_t (*status)(u8 *,size_t),
    size_t (*read)(u32,u32,u32,u8 *,size_t))
{
    admin_linux_direct14_can_start=can_start;
    admin_linux_direct14_quarantined=quarantined;
    admin_linux_direct14_status=status;
    admin_linux_direct14_read=read;
}
#endif
void exo_usb_admin_set_pcie_fps(bool (*capture)(u32 words[8]))
{
    admin_pcie_fps=capture;
}
void exo_usb_admin_set_uphy_clock(bool (*capture)(u32 words[4]))
{
    admin_uphy_clock=capture;
}
void exo_usb_admin_set_pcie_supplies(bool (*capture)(u32 words[8]))
{
    admin_pcie_supplies=capture;
}
void exo_usb_admin_set_pcie_evidence(bool (*capture)(u32 words[8]))
{
    admin_pcie_evidence=capture;
}
void exo_usb_admin_set_ui(u32 (*route)(void),bool (*power_allowed)(void))
{
    admin_route=route;admin_power_allowed=power_allowed;
}
void exo_usb_admin_set_interface(size_t (*exchange)(u32,const u8 *,size_t,u8 *,size_t,int),
    void (*disconnected)(u32))
{
    admin_interface=exchange;admin_interface_disconnected=disconnected;
}
static void admin_drop(void)
{
    if(admin_interface_disconnected)admin_interface_disconnected(admin_gen);
#ifdef EXO_R228_PROFILE14_LAB
    exo_usb_linux_direct14_assets_drop();
#endif
    if(admin_image)free(admin_image);
    admin_image=NULL;admin_size=admin_received=0;
    admin_gen=0;admin_challenged=false;admin_pending=admin_ready=0;admin_pointer=false;
    memset(admin_nonce,0,sizeof admin_nonce);
    mp_clear(&admin_pad);
}
void exo_usb_admin_set_key(const u8 *key)
{
    admin_drop();admin_enabled=key!=NULL;
    memset(admin_key,0,sizeof admin_key);
    if(key)memcpy(admin_key,key,sizeof admin_key);
}
struct admin_update_ctx {
    u8 *buf;
    u8 old_digest[32] __attribute__((aligned(64)));
    const u8 *expected;
    u32 size,old_size;
};
static struct ma_act_report admin_read_image(const char *path,u8 *buf,u32 *size,u8 *digest)
{
    FIL f;UINT got=0;FRESULT fr=f_open(&f,path,FA_READ);
    if(fr!=FR_OK)return ma_result(fr==FR_NO_FILE?ACT_NO_CANDIDATE:ACT_READ_FAILED,fr);
    *size=f_size(&f);
    if(*size<0xa0||*size>MA_MAX_IMAGE){f_close(&f);return ma_result(ACT_IMAGE_INVALID,*size);}
    fr=f_read(&f,buf,*size,&got);
    FRESULT close_r=f_close(&f);
    if(fr!=FR_OK||close_r!=FR_OK||got!=*size)
        return ma_result(ACT_READ_FAILED,fr!=FR_OK?fr:close_r!=FR_OK?close_r:0xffffu);
    if(!ma_image_valid(buf,*size))return ma_result(ACT_IMAGE_INVALID,0);
    if(se_sha_hash_256_oneshot(digest,buf,*size))return ma_result(ACT_HASH_FAILED,0);
    return ma_result(ACT_OK,0);
}
static int ab_running_good(const struct ab_state *s){
    return ab_valid(s)&&s->trial==AB_NONE&&
        nyx_str->rsdv0[AB_RUNTIME_OFFSET]==0xa0+s->good;
}
static unsigned ab_stage_mounted(u8 *buf,u32 len,const u8 *sha,const struct ab_state *s){
    if(!ab_running_good(s)||s->seq==UINT32_MAX)return EXO_BUSY;
    u8 *check=malloc(MA_MAX_IMAGE);if(!check)return EXO_IO;
    u8 digest[32] __attribute__((aligned(64)));u32 size;
    struct ma_act_report v=admin_read_image(ab_image(s->good),check,&size,digest);
    free(check);
    if(v.code||!ma_equal(digest,s->digest[s->good],32))return EXO_HASH;
    const char *path=ab_image(1-s->good);
    FIL f;UINT put=0;FRESULT fr=f_open(&f,path,FA_WRITE|FA_CREATE_ALWAYS);
    if(fr!=FR_OK)return EXO_IO;
    fr=f_write(&f,buf,len,&put);
    if(fr==FR_OK&&put==len)fr=f_sync(&f);
    FRESULT cl=f_close(&f);
    if(fr!=FR_OK||cl!=FR_OK||put!=len)return EXO_IO;
    check=malloc(MA_MAX_IMAGE);if(!check)return EXO_IO;
    v=admin_read_image(path,check,&size,digest);
    free(check);
    return !v.code&&size==len&&ma_equal(digest,sha,32)?EXO_OK:EXO_HASH;
}
static struct ma_act_report ab_activate_mounted(const u8 *expected,bool dry_run,
    const struct ab_state *s,unsigned index){
    if(!ab_running_good(s)||s->seq==UINT32_MAX)return ma_result(ACT_BUSY,0);
    u8 *buf=malloc(MA_MAX_IMAGE);if(!buf)return ma_result(ACT_NO_MEMORY,0);
    u8 digest[32] __attribute__((aligned(64)));u32 size;
    struct ma_act_report v=admin_read_image(ab_image(s->good),buf,&size,digest);
    if(v.code||!ma_equal(digest,s->digest[s->good],32)){v=ma_result(ACT_VERIFY_OLD_FAILED,0);goto done;}
    unsigned slot=1-s->good;
    v=admin_read_image(ab_image(slot),buf,&size,digest);
    if(v.code)goto done;
    if(!ma_equal(digest,expected,32)){v=ma_result(ACT_HASH_MISMATCH,0);goto done;}
    struct ab_state next;
    if(!ab_arm(&next,s,digest)){v=ma_result(ACT_BUSY,0);goto done;}
    if(!dry_run&&!ab_commit(index,s,&next)){v=ma_result(ACT_PROMOTE_FAILED,0);goto done;}
    v=ma_result(ACT_OK,slot);
done:
    free(buf);return v;
}
/* Fixed read-only report. Journal and image hashes are independent evidence.
 * No mounting side effects beyond the existing SD mount lifecycle. */
static int ab_status(u8 *out){
    bool here=!sd_get_card_mounted();
    if(here&&sd_mount())return 0;
    struct ab_state r[2];int j=ab_load(r),ok=0;
    if(j<0)goto done;
    u8 *buf=malloc(MA_MAX_IMAGE);if(!buf)goto done;
    u32 runtime=nyx_str->rsdv0[AB_RUNTIME_OFFSET],mask=0,match=0;
    u8 hashes[2][32] __attribute__((aligned(64)))={{0}};
    for(unsigned i=0;i<2;i++){
        u32 size=0;
        if(!admin_read_image(ab_image(i),buf,&size,hashes[i]).code){
            mask|=1u<<i;
            if(ma_equal(hashes[i],r[j].digest[i],32))match|=1u<<i;
        }else memset(hashes[i],0,32);
    }
    free(buf);
    struct ab_state again[2];int k=ab_load(again);
    if(k!=j||memcmp(&again[k],&r[j],sizeof r[j]))goto done;
    u32 fields[]={r[j].seq,r[j].good,r[j].trial,r[j].tries,
        runtime==0xa0||runtime==0xa1?runtime-0xa0:AB_NONE,mask,match,(u32)j};
    for(unsigned i=0;i<8;i++)exo_cmd_put(out+4*i,fields[i]);
    memcpy(out+32,hashes,sizeof hashes);ok=1;
done:
    if(here)sd_unmount();
    return ok;
}
static struct ma_act_report admin_check_image(void *opaque,const char *path,bool old)
{
    struct admin_update_ctx *c=opaque;
    u32 size=0;u8 actual[32] __attribute__((aligned(64)));
    struct ma_act_report v=admin_read_image(path,c->buf,&size,actual);
    if(v.code)return v;
    if(size!=(old?c->old_size:c->size)||!ma_equal(actual,old?c->old_digest:c->expected,32))
        return ma_result(ACT_HASH_MISMATCH,0);
    return v;
}
static struct ma_act_report admin_verify_new(void *c,const char *p){return admin_check_image(c,p,false);}
static struct ma_act_report admin_verify_old(void *c,const char *p){return admin_check_image(c,p,true);}
static unsigned admin_move(void *ctx,const char *from,const char *to){(void)ctx;return f_rename(from,to);}
struct admin_backup_ctx { FRESULT error; };
static enum ma_backup_state admin_backup_stat(void *opaque,unsigned slot)
{
    struct admin_backup_ctx *ctx=opaque;
    char path[64];
    if(!exo_nyx_backup_path(path,sizeof path,slot))return MA_BACKUP_UNREADABLE;
    FRESULT rc=f_stat(path,NULL);
    if(rc==FR_NO_FILE)return MA_BACKUP_ABSENT;
    if(rc==FR_OK)return MA_BACKUP_OCCUPIED;
    ctx->error=rc;
    return MA_BACKUP_UNREADABLE;
}
/* Both preflight and promotion share all read-only validation. */
static struct ma_act_report admin_activate(const u8 *expected,bool dry_run)
{
    const char *active=EXO_NYX_PATH,*candidate=EXO_NYX_STAGE;
    bool mount_here=!sd_get_card_mounted();
    struct admin_update_ctx c={.expected=expected};
    struct ma_act_report v=ma_result(ACT_SD_ERROR,0);
    u8 actual[32] __attribute__((aligned(64)));
    if(mount_here&&sd_mount())return v;
    struct ab_state r[2];int j=ab_load(r);
    if(j!=-1){
        v=j<0?ma_result(ACT_BOOT_TRACKED,2):ab_activate_mounted(expected,dry_run,&r[j],j);
        goto done;
    }
    u8 tracked_digest[32];
    int tracked=nb_read(NB_MANIFEST,tracked_digest,sizeof tracked_digest);
    if(tracked){v=ma_result(ACT_BOOT_TRACKED,tracked==1?0:1);goto done;}
    c.buf=malloc(MA_MAX_IMAGE);
    if(!c.buf){v=ma_result(ACT_NO_MEMORY,0);goto done;}
    v=admin_read_image(candidate,c.buf,&c.size,actual);
    if(v.code)goto done;
    if(!ma_equal(actual,expected,32)){v=ma_result(ACT_HASH_MISMATCH,0);goto done;}
    v=admin_read_image(active,c.buf,&c.old_size,c.old_digest);
    if(v.code){if(v.code==ACT_NO_CANDIDATE)v.code=ACT_NO_ACTIVE;goto done;}
    FILINFO dir;
    FRESULT rc=f_stat("exoboot/fallback",&dir);
    if(rc!=FR_OK||!(dir.fattrib&AM_DIR)){
        v=ma_result(ACT_BACKUP_PATH,rc!=FR_OK?rc:101);goto done;
    }
    char backup[64];unsigned i;
    struct admin_backup_ctx scan={0};
    if(!ma_find_backup(&scan,admin_backup_stat,&i)||
       !exo_nyx_backup_path(backup,sizeof backup,i)){
        v=ma_result(ACT_BACKUP_PATH,scan.error?scan.error:100);goto done;
    }
    if(dry_run){v=ma_result(ACT_OK,i);goto done;}
    v=ma_promote(&c,admin_move,admin_verify_new,admin_verify_old,active,candidate,backup);
done:
    free(c.buf);
    if(mount_here)sd_unmount();
    return v;
}
static int admin_sha(void *dst,const void *src,uint32_t n){return se_sha_hash_256_oneshot(dst,src,(u32)n);}
static size_t admin_dispatch(uint32_t gen,const struct meapi_packet *p,uint8_t *out,
                             uint32_t *st,uint32_t *a,uint32_t *b)
{
    *st=ML_DENIED;*a=*b=0;
    if(!admin_enabled||p->channel!=MEAPI_MANAGEMENT||p->length<4)return 0;
    if(admin_gen!=gen){admin_drop();admin_gen=gen;}
    u32 op=exo_cmd_get(p->payload);
    if(op==MA_CHALLENGE){
        if(p->length!=4){*st=ML_BAD_REQUEST;return 0;}
        if(!admin_challenged){
            if(se_rng_pseudo(admin_nonce,32))return 0;
            admin_challenged=true;
        }
        memcpy(out,admin_nonce,32);*st=ML_OK;*a=1;*b=MA_MAX_BODY;return 32;
    }
    if(!admin_challenged||!ma_verify(admin_sha,admin_key,admin_nonce,
        gen,p->sequence,p->payload,p->length))return 0;
    size_t n=p->length-MA_TAG;
    const u8 *q=p->payload;
    *st=ML_BAD_REQUEST;
#ifdef EXO_R228_PROFILE7_LAB
    /* An uncertain checked cleanup keeps authenticated status. READ still
     * has the COMPLETE-state gate; mutations and a second start are denied. */
    if(admin_r228_quarantined&&admin_r228_quarantined()&&
       !ma_r228_quarantine_allowed(op)){*st=ML_DENIED;return 0;}
#endif
#ifdef EXO_R228_PROFILE14_LAB
    /* Preserve read-only evidence after any uncertain cache/CPU cleanup. */
    if(admin_linux_direct14_quarantined&&admin_linux_direct14_quarantined()&&
       !ma_linux_direct14_quarantine_allowed(op)){*st=ML_DENIED;return 0;}
#endif
    switch(op){
#ifdef EXO_LD16_INVENTORY
#ifdef EXO_LD16_SD_TRIAL
    case MA_LD16_SD_TEST:
        if(n==12&&mux_link.phase==ML_RUN&&
           exo_usb_gadget_session.owner==EXO_USB_PASSIVE&&
           exo_usb_gadget_session.phase==EXO_USB_RUNNING&&ld16_sd_gate()&&
           ld16_busy_mask()==(EXO_LD16_BUSY_SD|EXO_LD16_BUSY_USB_DMA)&&
           ld16_sd_card_state()==LD16_SD_READY_MASK&&
           ld16_sd_reserve(&ld16_probe,exo_cmd_get(q+4),exo_cmd_get(q+8),ld16_release.current)){
            admin_pending=MA_LD16_SD_ACTION;
            *st=ML_OK;*a=LD16_SD_VERSION;*b=ld16_probe.sequence;
        }else *st=ML_DENIED;
        break;
    case MA_LD16_SD_STATUS:
#ifdef EXO_LD16_WINDOW
#ifdef EXO_LD16_HOLD
#ifdef EXO_LD16_RETAIN
#ifdef EXO_LD16_FENCE
#ifdef EXO_LD16_ORIGIN
#ifdef EXO_LD16_HANDOFF
#ifdef EXO_LD16_PLATFORM
#ifdef EXO_LD16_BANKS
        if(n==8&&exo_cmd_get(q+4)==14){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
            const u32 bytes=ld16_banks_reply(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=14;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==13){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
            const u32 bytes=ld16_vector_reply(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=13;*b=bytes;return bytes;
        }
        if(n==8&&exo_cmd_get(q+4)==12){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
            const u32 bytes=ld16_platform_reply(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=12;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==11){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
            const u32 bytes=ld16_handoff_reply(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=11;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==10){
            const u32 bytes=ld16_origin_reply(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=10;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==LD16_FENCE_VERSION){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
            const u32 bytes=ld16_fence_reply(&ld16_fence,&ld16_hold,&ld16_window,&ld16_probe,
                ld16_results,ld16_release.current,out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=LD16_FENCE_VERSION;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==LD16_RETAIN_VERSION){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
            const u32 bytes=ld16_retained_reply(&ld16_copy,&ld16_hold,&ld16_window,&ld16_probe,
                ld16_results,ld16_release.current,out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=LD16_RETAIN_VERSION;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==LD16_HOLD_VERSION){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation||
               ld16_results[0].code!=LD16_INPUT_VERIFIED||
               ld16_results[1].code!=LD16_INPUT_VERIFIED){*st=ML_DENIED;return 0;}
            const u32 bytes=ld16_hold_reply(&ld16_hold,&ld16_window,&ld16_probe,
                ld16_release.current,out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=LD16_HOLD_VERSION;*b=bytes;return bytes;
        }
#endif
        if(n==8&&exo_cmd_get(q+4)==6){
            const u32 bytes=ld16_sio_report(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=6;*b=bytes;return bytes;
        }
        if(n==8&&exo_cmd_get(q+4)==5){
            const u32 bytes=ld16_ui_report(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=5;*b=bytes;return bytes;
        }
        if(n==8&&exo_cmd_get(q+4)==4){
            const u32 bytes=ld16_admission_report(out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=4;*b=bytes;return bytes;
        }
        if(n==8&&exo_cmd_get(q+4)==LD16_WINDOW_VERSION){
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation||
               ld16_results[0].code!=LD16_INPUT_VERIFIED||
               ld16_results[1].code!=LD16_INPUT_VERIFIED){*st=ML_DENIED;return 0;}
            const u32 bytes=ld16_window_reply(&ld16_window,&ld16_probe,
                ld16_release.current,out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=LD16_WINDOW_VERSION;*b=bytes;return bytes;
        }
#endif
#ifdef EXO_LD16_SD_INPUTS
        if(n==8&&exo_cmd_get(q+4)==LD16_SD_VERSION){
            const u32 bytes=ld16_sd_input_report(&ld16_probe,ld16_release.current,
                ld16_results,out,MEAPI_MUX_PAYLOAD-12);
#else
        if(n==4){
            const u32 bytes=ld16_sd_report(&ld16_probe,ld16_release.current,out,MEAPI_MUX_PAYLOAD-12);
#endif
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=LD16_SD_VERSION;*b=bytes;return bytes;
        }break;
#endif
    case MA_LD16_RESERVATIONS:
        if(n==8&&exo_cmd_get(q+4)==EXO_LD16_RELEASE_VERSION){
            const u32 chip=(APB_MISC(APB_MISC_GP_HIDREV)>>4)&0xf;
            const u32 bytes=exo_ld16_release_reply(&ld16_release,chip,out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=EXO_LD16_RELEASE_VERSION;*b=bytes;return bytes;
        }
        if(n==4||(n==8&&exo_cmd_get(q+4)==EXO_LD16_OBSERVATION_VERSION)){
            const u32 chip=(APB_MISC(APB_MISC_GP_HIDREV)>>4)&0xf;
            const u32 version=n==4?EXO_LD16_INVENTORY_VERSION:EXO_LD16_OBSERVATION_VERSION;
            const u32 bytes=exo_ld16_inventory_version(chip,get_tmr_ms(),version,
                ld16_sample_mc,ld16_busy_mask,out,MEAPI_MUX_PAYLOAD-12);
            if(!bytes){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=version;*b=bytes;return bytes;
        }break;
#endif
    case MA_INTERFACE:
        if(n>=12&&n<=MA_MAX_BODY&&admin_interface&&admin_assets_idle()){
#ifdef EXO_LD16_SD_INPUTS
            /* The owner may tick a preview or repaint even on a read. Keep
             * the retained-memory/quarantine boundary before that callback. */
            if(ld16_stage.quarantined||ld16_stage.ram_ticket||ld16_stage.ticket.generation){
                *st=ML_DENIED;return 0;
            }
#endif
            /* Decode/copy before reply writes: packet and output may alias.
             * Other SD/activation owners keep exclusive mutation access. */
            u8 request[MA_MAX_BODY];memcpy(request,q,n);
            int writable=!admin_image&&!admin_pending&&!admin_ready;
            /* The interface owner also applies its live frontend gate. The
             * power gate additionally rejects unsaved settings, which would
             * incorrectly block a second scalar edit in this transaction. */
            size_t bytes=admin_interface(gen,request,n,out,MEAPI_MUX_PAYLOAD-12,writable);
            if(bytes&&bytes<=MEAPI_MUX_PAYLOAD-12){*st=ML_OK;*a=1;*b=bytes;return bytes;}
            *st=ML_DENIED;
        }break;
    case MA_TELEMETRY_SNAPSHOT:
        if(n==4||(n==8&&(exo_cmd_get(q+4)==2||exo_cmd_get(q+4)==3))||
           (n==16&&exo_cmd_get(q+4)==4)){
            u32 version=n==4?1:exo_cmd_get(q+4);
            u32 offset=version==4?exo_cmd_get(q+8):0;
            u32 anchor=version==4?exo_cmd_get(q+12):0;
            u32 bytes=admin_telemetry_snapshot?
                admin_telemetry_snapshot(version,offset,anchor,out,MEAPI_MUX_PAYLOAD-12):0;
            if(bytes&&bytes<=MEAPI_MUX_PAYLOAD-12){
                *st=ML_OK;*a=version;*b=bytes;return bytes;
            }
            *st=ML_DENIED;
        }break;
    case MA_TELEMETRY_HISTORY:
        if(n==20){
            /* Decode all arguments before writing the aliased reply buffer. */
            u32 id=exo_cmd_get(q+4),age=exo_cmd_get(q+8);
            u32 limit=exo_cmd_get(q+12),anchor=exo_cmd_get(q+16);
            u32 bytes=admin_telemetry_history?
                admin_telemetry_history(id,age,limit,anchor,out,MEAPI_MUX_PAYLOAD-12):0;
            if(bytes&&bytes<=MEAPI_MUX_PAYLOAD-12){
                *st=ML_OK;*a=1;*b=bytes;return bytes;
            }
            *st=ML_DENIED;
        }break;
    case MA_INFO:
        if(n==4){
            *st=ML_OK;*a=48;*b=admin_route?admin_route():0xffffffffu;
            exo_cmd_put(out,admin_pointer_samples);
            exo_cmd_put(out+4,admin_power_allowed&&admin_power_allowed());
            return 8;
        }break;
    case MA_PCIE_EVIDENCE:
        if(n==4){
            u32 words[MA_PCIE_EVIDENCE_WORDS];
            if(!admin_pcie_evidence||!admin_pcie_evidence(words)){
                *st=ML_DENIED;return 0;
            }
            for(unsigned i=0;i<MA_PCIE_EVIDENCE_WORDS;i++)exo_cmd_put(out+4*i,words[i]);
            *st=ML_OK;*a=MA_PCIE_EVIDENCE_VERSION;*b=sizeof words;return sizeof words;
        }break;
    case MA_PCIE_SUPPLIES:
        if(n==4){
            u32 words[MA_PCIE_SUPPLY_WORDS];
            if(!admin_pcie_supplies||!admin_pcie_supplies(words)){
                *st=ML_DENIED;return 0;
            }
            for(unsigned i=0;i<MA_PCIE_SUPPLY_WORDS;i++)exo_cmd_put(out+4*i,words[i]);
            *st=ML_OK;*a=1;*b=sizeof words;return sizeof words;
        }break;
    case MA_UPHY_CLOCK:
        if(n==4){
            u32 words[4];
            if(!admin_uphy_clock||!admin_uphy_clock(words)){
                *st=ML_DENIED;return 0;
            }
            for(unsigned i=0;i<4;i++)exo_cmd_put(out+4*i,words[i]);
            *st=ML_OK;*a=1;*b=sizeof words;return sizeof words;
        }break;
    case MA_PCIE_FPS:
        if(n==4){
            u32 words[8];
            if(!admin_pcie_fps||!admin_pcie_fps(words)){
                *st=ML_DENIED;return 0;
            }
            for(unsigned i=0;i<8;i++)exo_cmd_put(out+4*i,words[i]);
            *st=ML_OK;*a=1;*b=sizeof words;return sizeof words;
        }break;
    case MA_WATCHDOG_STATUS:
        if(n==8&&exo_cmd_get(q+4)==2){
            struct wd_observation v;
            if(!wd_observe(wdt_observe_read,NULL,&v)){*st=ML_DENIED;return 0;}
            exo_cmd_put(out,v.ptv);exo_cmd_put(out+4,v.config);
            *st=ML_OK;*a=2;*b=8;return 8;
        }
        if(n==4){
            u32 words[3];
            exo_usb_watchdog_status(&words[0],&words[1],&words[2]);
            for(unsigned i=0;i<3;i++)exo_cmd_put(out+4*i,words[i]);
            *st=ML_OK;*a=1;*b=sizeof words;return sizeof words;
        }break;
    case MA_AB_STATUS:
        if(n==4&&!admin_image&&!admin_pending&&!admin_ready&&admin_assets_idle()){
            if(!ab_status(out)){*st=ML_DENIED;return 0;}
            *st=ML_OK;*a=1;*b=96;return 96;
        }break;
#ifdef EXO_R228_PROFILE7_LAB
    case MA_R228_START:
        if(n==12&&r228_profile7_start_request_allowed(n,exo_cmd_get(q+4),
           exo_cmd_get(q+8))&&!admin_image&&!admin_pending&&!admin_ready&&
           admin_assets_idle()&&
           admin_power_allowed&&admin_power_allowed()&&
           admin_r228_can_start&&admin_r228_can_start()){
            /* The cooperative poller exposes this action only after the ACK
             * has completed.  The GUI then retires USB ownership before A57. */
            admin_pending=MA_R228_ACTION;
            *st=ML_OK;*a=R228_PROFILE7_VERSION;*b=R228_PROFILE7_TIMEOUT_MS;
        }break;
    case MA_R228_STATUS:
        if(n==4&&admin_r228_status){
            size_t bytes=admin_r228_status(out,MEAPI_MUX_PAYLOAD-12);
            if(bytes==R228_PROFILE7_STATUS_BYTES){
                *st=ML_OK;*a=R228_PROFILE7_VERSION;*b=(u32)bytes;return bytes;
            }
            *st=ML_DENIED;
        }break;
    case MA_R228_READ:
        if(n==16&&admin_r228_read){
            u32 run_id=exo_cmd_get(q+4),offset=exo_cmd_get(q+8),words=exo_cmd_get(q+12);
            size_t bytes=admin_r228_read(run_id,offset,words,out,MEAPI_MUX_PAYLOAD-12);
            if(bytes&&bytes==4u*words){*st=ML_OK;*a=offset;*b=words;return bytes;}
            *st=ML_DENIED;
        }break;
#endif
#ifdef EXO_R228_PROFILE14_LAB
    case MA_LD14_ASSET_STATUS:
        if(n==8&&!admin_image&&!admin_pending&&!admin_ready){
            size_t bytes=exo_usb_linux_direct14_asset_status(
                exo_cmd_get(q+4),out,MEAPI_MUX_PAYLOAD-12);
            if(bytes==LINUX_DIRECT14_ASSET_STATUS_BYTES){
                *st=ML_OK;*a=LINUX_DIRECT14_ASSET_PROTOCOL_VERSION;
                *b=(u32)bytes;return bytes;
            }
            *st=ML_DENIED;
        }break;
    case MA_LD14_ASSET_BEGIN:
        if(n==8&&!admin_image&&!admin_pending&&!admin_ready&&
           admin_input_idle()){
            u32 receipt=0,size=0;
            unsigned result=exo_usb_linux_direct14_asset_begin(
                exo_cmd_get(q+4),&receipt,&size);
            if(!result){admin_pointer=false;mp_clear(&admin_pad);}
            *st=result?ML_DENIED:ML_OK;*a=result?result:receipt;*b=size;
        }break;
    case MA_LD14_ASSET_DATA:
        if(n>8&&!admin_image&&!admin_pending&&!admin_ready){
            u32 received=0,size=0;
            unsigned result=exo_usb_linux_direct14_asset_data(
                exo_cmd_get(q+4),q+8,n-8,&received,&size);
            *st=result?ML_DENIED:ML_OK;*a=result?result:received;*b=size;
        }break;
    case MA_LD14_ASSET_FINISH:
        if(n==8&&!admin_image&&!admin_pending&&!admin_ready){
            u32 receipt=0,size=0;
            unsigned result=exo_usb_linux_direct14_asset_finish(
                exo_cmd_get(q+4),&receipt,&size);
            *st=result?ML_DENIED:ML_OK;*a=result?result:receipt;*b=size;
        }break;
    case MA_LD14_ASSET_ABORT:
        if(n==4&&!admin_image&&!admin_pending&&!admin_ready){
            u32 previous=0;
            unsigned result=exo_usb_linux_direct14_asset_abort(&previous);
            *st=result?ML_DENIED:ML_OK;*a=result?result:0;*b=previous;
        }break;
    case MA_LINUX_DIRECT14_START:
        if(n==12&&linux_direct14_lab_start_request_allowed(n,
           exo_cmd_get(q+4),exo_cmd_get(q+8))&&!admin_image&&!admin_pending&&
           !admin_ready&&admin_power_allowed&&admin_power_allowed()&&
           admin_linux_direct14_can_start&&admin_linux_direct14_can_start()){
            /* Action is released only after the authenticated ACK retires and
             * the cooperative GUI poller has relinquished USB ownership. */
            admin_pending=MA_LINUX_DIRECT14_ACTION;
            *st=ML_OK;*a=LINUX_DIRECT14_LAB_VERSION;
            *b=LINUX_DIRECT14_LAB_TIMEOUT_MS;
        }break;
    case MA_LINUX_DIRECT14_STATUS:
        if(n==4&&admin_linux_direct14_status){
            size_t bytes=admin_linux_direct14_status(out,
                MEAPI_MUX_PAYLOAD-12);
            if(bytes==LINUX_DIRECT14_LAB_STATUS_BYTES){
                *st=ML_OK;*a=LINUX_DIRECT14_LAB_VERSION;*b=(u32)bytes;
                return bytes;
            }
            *st=ML_DENIED;
        }break;
    case MA_LINUX_DIRECT14_READ:
        if(n==16&&admin_linux_direct14_read){
            u32 run_id=exo_cmd_get(q+4),offset=exo_cmd_get(q+8);
            u32 words=exo_cmd_get(q+12);
            size_t bytes=admin_linux_direct14_read(run_id,offset,words,out,
                MEAPI_MUX_PAYLOAD-12);
            if(bytes&&bytes==4u*words){
                *st=ML_OK;*a=offset;*b=words;return bytes;
            }
            *st=ML_DENIED;
        }break;
#endif
    case MA_POWER:
        if(n==8&&!admin_image&&!admin_pending&&!admin_ready&&admin_assets_idle()&&admin_power_allowed&&admin_power_allowed()){
            u32 action=exo_cmd_get(q+4);
            if(action>=EXO_RELOAD&&action<=EXO_POWEROFF){admin_pending=action;*st=ML_OK;*a=action;}
        }break;
    case MA_BEGIN:
        if(n==8&&!admin_image&&admin_assets_idle()){
            u32 size=exo_cmd_get(q+4);
            if(size>=0xa0&&size<=MA_MAX_IMAGE){
                admin_image=malloc(size);
                if(admin_image){admin_size=size;admin_received=0;*st=ML_OK;*a=MA_MAX_BODY-8;*b=size;}
                else *st=ML_DENIED;
            }
        }break;
    case MA_DATA:
        if(n>8&&admin_image&&ma_chunk_valid(exo_cmd_get(q+4),n-8,admin_received,admin_size)){
            memcpy(admin_image+admin_received,q+8,n-8);admin_received+=n-8;
            *st=ML_OK;*a=admin_received;*b=admin_size;
        }break;
    case MA_FINISH:
        if(n==36&&admin_image&&admin_received==admin_size){
            if(ma_image_valid(admin_image,admin_size)&&exo_stage(admin_image,admin_size,1,q+4)==EXO_OK){
                *st=ML_OK;*a=admin_size;
            }else *st=ML_DENIED;
            free(admin_image);admin_image=NULL;admin_size=admin_received=0;
        }break;
    case MA_UPDATE_PREFLIGHT:
    case MA_ACTIVATE:
        if(n==36&&!admin_image&&!admin_pending&&!admin_ready&&admin_assets_idle()){
            struct ma_act_report v=admin_activate(q+4,op==MA_UPDATE_PREFLIGHT);
            *st=v.code?ML_DENIED:ML_OK;*a=v.code;*b=v.detail;
        }else if(n==36){*st=ML_DENIED;*a=ACT_BUSY;}
        break;
    case MA_ABORT:
        if(n==4&&admin_assets_idle()){
            free(admin_image);admin_image=NULL;admin_size=admin_received=0;*st=ML_OK;
        }
        break;
    case MA_GAMEPAD:
        if(admin_assets_idle()&&mp_set(&admin_pad,q,n,get_tmr_ms()))*st=ML_OK;
        break;
    case MA_POINTER:
        if(n==12&&admin_assets_idle()){
            u32 x=exo_cmd_get(q+4),y=exo_cmd_get(q+8);
            if(x<MS_WIDTH&&y<MS_HEIGHT&&!admin_pointer){
                admin_x=x;admin_y=y;admin_pressed_at=get_tmr_ms();admin_pointer=true;*st=ML_OK;
            }else *st=ML_FULL;
        }break;
    default:break;
    }
    return 0;
}
u32 exo_usb_admin_take_action(void)
{
    u32 action=admin_ready;admin_ready=0;return action;
}
int exo_usb_admin_pointer(u32 *x,u32 *y)
{
    *x=admin_x;*y=admin_y;
    if(!admin_assets_idle()){admin_pointer=false;return 0;}
    if(admin_pointer&&(u32)(get_tmr_ms()-admin_pressed_at)>=100u)admin_pointer=false;
    if(admin_pointer)++admin_pointer_samples;
    return admin_pointer;
}
void exo_usb_admin_cancel_pointer(void){admin_pointer=false;}
void exo_usb_admin_cancel_gamepad(void){mp_clear(&admin_pad);}
#ifdef EXO_R228_PROFILE14_LAB
bool exo_usb_admin_input_idle(void){return admin_input_idle();}
#endif
int exo_usb_admin_gamepad(u32 *buttons,u16 axes[4])
{
    if(!admin_assets_idle()){mp_clear(&admin_pad);return 0;}
    if(!mp_live(&admin_pad,get_tmr_ms()))return 0;
    *buttons=admin_pad.buttons;
    if(admin_pad.triggers[0]>=128)*buttons|=1u<<23;
    if(admin_pad.triggers[1]>=128)*buttons|=1u<<7;
    for(unsigned i=0;i<4;i++)axes[i]=(u16)admin_pad.axes[i];
    return 1;
}

static usb_ops_t passive_ops;
static bool passive_edci;
static struct mw_guard passive_watchdog;
#if defined(EXO_MEAPI_WDT_EXPERIMENTAL)
/* Candidate only: exact WDT4/TMR9 programming with stable PTV/CONFIG
 * readback. COMMAND/counter state and physical recovery remain unproved. */
#define PASSIVE_WDT_TICKS (5000000u/2u)
static enum exo_wdt4_tmr9_result passive_wdt_arm(
    struct exo_wdt4_tmr9_receipt *receipt)
{
    return watchdog_start_checked(PASSIVE_WDT_TICKS,receipt);
}
static enum exo_wdt4_tmr9_result passive_wdt_disarm(
    struct exo_wdt4_tmr9_receipt *receipt)
{
    return watchdog_end_checked(PASSIVE_WDT_TICKS,receipt);
}
static const struct mw_ops passive_wdt_ops={passive_wdt_arm,passive_wdt_disarm};
#define PASSIVE_WDT_OPS (&passive_wdt_ops)
#else
#define PASSIVE_WDT_OPS NULL
#endif
void exo_usb_watchdog_status(u32 *completed,u32 *overruns,u32 *max_ms)
{
    *completed=passive_watchdog.completed;
    *overruns=passive_watchdog.overruns;
    *max_ms=passive_watchdog.max_ms;
}
#if defined(EXO_MEAPI_WDT_EXPERIMENTAL)
/* Kept as a source-level qualification hook. No UI, USB or network caller.
 * The receipt is supplied by an independent lab qualifier and is consumed
 * by the next guarded poll. Production builds cannot arm the timer. */
bool exo_usb_watchdog_request_trial(const struct mw_trial_receipt *receipt)
{
    if(passive.phase==EXOP_OFF&&mux_link.phase==ML_OFF)return false;
    return mw_request_trial(&passive_watchdog,receipt,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,PASSIVE_WDT_OPS,&exo_wdt_lease);
}
#else
/* Preserve the production ABI and implementation when the lab candidate is
 * absent. There is deliberately no receipt or arm path in this build. */
bool exo_usb_watchdog_request_trial(void)
{
    return false;
}
#endif
static int passive_result(int r)
{
    return r==USB_RES_OK?EXOP_OK:r==USB_ERROR_TIMEOUT?EXOP_WAIT:EXOP_FAIL;
}
static int passive_enum(void *ctx)
{
    (void)ctx;
    if(!mw_begin(&passive_watchdog,MW_ENUM,get_tmr_ms(),PASSIVE_WDT_OPS,&exo_wdt_lease))return EXOP_FAIL;
    int r=passive_edci?usb_device_exr_poll():xusb_device_exr_poll();
    if(!mw_end(&passive_watchdog,MW_ENUM,get_tmr_ms(),PASSIVE_WDT_OPS))return EXOP_FAIL;
    if(r==USB_RES_OK&&!exo_usb_running(&exo_usb_gadget_session,EXO_USB_PASSIVE))return EXOP_FAIL;
    return passive_result(r);
}
static int passive_receive(void *ctx,uint8_t *buf,size_t n)
{
    (void)ctx;
    return passive_result(passive_ops.usb_device_ep1_out_read(buf,n,NULL,USB_XFER_START));
}
static int passive_bulk(bool in,size_t *n)
{
    if(passive_ops.usb_device_get_suspended()){++passive_bulk_errors;return EXOP_FAIL;}
    int r=passive_ops.usbd_handle_ep0_ctrl_setup(NULL);
    if(r){++passive_bulk_errors;return EXOP_FAIL;}
    u32 bytes=0;
    if(!mw_begin(&passive_watchdog,MW_BULK,get_tmr_ms(),PASSIVE_WDT_OPS,&exo_wdt_lease)){++passive_bulk_errors;return EXOP_FAIL;}
    r=passive_edci?usb_device_exr_bulk_poll(in,&bytes):xusb_device_exr_bulk_poll(in,&bytes);
    if(!mw_end(&passive_watchdog,MW_BULK,get_tmr_ms(),PASSIVE_WDT_OPS)){++passive_bulk_errors;return EXOP_FAIL;}
    *n=bytes;
    if(r==USB_RES_OK){
        if(in)passive_tx_bytes+=bytes;else passive_rx_bytes+=bytes;
    }else if(r!=USB_ERROR_TIMEOUT)++passive_bulk_errors;
    return passive_result(r);
}
static int passive_received(void *ctx,size_t *n){(void)ctx;return passive_bulk(false,n);}
static int passive_send(void *ctx,const uint8_t *buf,size_t n)
{
    (void)ctx;
    return passive_result(passive_ops.usb_device_ep1_in_write((u8*)buf,n,NULL,USB_XFER_START));
}
static int passive_sent(void *ctx,size_t *n){(void)ctx;return passive_bulk(true,n);}
static int passive_stop(void *ctx)
{
    (void)ctx;
    passive_watchdog.trial=false;
#ifdef EXO_LD16_INVENTORY
    const int was_running=exo_usb_gadget_session.owner==EXO_USB_PASSIVE &&
        exo_usb_gadget_session.phase==EXO_USB_RUNNING && !passive_edci;
#endif
    const int stopped=usb_ops_stop_teardown_release(&passive_ops,
        &exo_usb_gadget_session,EXO_USB_PASSIVE,true);
#ifdef EXO_LD16_INVENTORY
    exo_ld16_release_record(&ld16_release,was_running,stopped,get_tmr_ms(),
        ld16_busy_mask,ld16_release_flags);
#endif
    return stopped?EXOP_OK:EXOP_FAIL;
}
static void passive_status(void *ctx,uint32_t *a,uint32_t *b)
{
    (void)ctx;*a=hw_get_chip_id();*b=sd_get_card_mounted()?1:0;
}
static const struct exo_passive_io passive_io={
    passive_enum,passive_receive,passive_received,passive_send,passive_sent,passive_stop,passive_status
};
static int passive_begin(u16 vid,u16 pid,bool provisioned,bool multiplexed)
{
    if(!provisioned||!vid||!pid||vid==0xffff||pid==0xffff||passive.phase!=EXOP_OFF||mux_link.phase!=ML_OFF)
        return USB_ERROR_INIT;
    passive_edci=hw_get_chip_id()==GP_HIDREV_MAJOR_T210;
    memset(&passive_ops,0,sizeof passive_ops);
    if(passive_edci)usb_device_get_ops(&passive_ops);else xusb_device_get_ops(&passive_ops);
    if(!passive_ops.usb_device_init||!passive_ops.usbd_end||
       !passive_ops.usbd_is_quiesced)return USB_ERROR_INIT;
    if(!meapi_usb_request(EXO_USB_PASSIVE))return USB_ERROR_INIT;
#ifdef EXO_LD16_INVENTORY
    exo_ld16_release_begin(&ld16_release);
#endif
    int r=passive_ops.usb_device_init();
    if(!r)r=passive_edci?usb_device_exr_begin(vid,pid,true):xusb_device_exr_begin(vid,pid,true);
    if(r){
        (void)usb_ops_stop_teardown_release(&passive_ops,
            &exo_usb_gadget_session,EXO_USB_PASSIVE,false);
        return r;
    }
    if(multiplexed){meapi_link_start(&mux_link,rx,tx);mux_link.capture=screen_capture_request;mux_link.capture_lz4=screen_capture_lz4;mux_link.capture_delta=screen_capture_delta;mux_link.admin=admin_dispatch;}
    else exo_passive_start(&passive,rx,tx);
    return USB_RES_OK;
}
int exo_usb_passive_begin(u16 vid,u16 pid,bool provisioned)
{
    return passive_begin(vid,pid,provisioned,false);
}
int exo_usb_mux_begin(u16 vid,u16 pid,bool provisioned)
{
    return passive_begin(vid,pid,provisioned,true);
}
int exo_usb_passive_poll(void)
{
    if(mux_link.phase!=ML_OFF){
        if(screen_pixels&&(!mux_link.screen.pixels||
            (u32)(get_tmr_ms()-screen_started)>=300000u))screen_release();
        /* RX can wait indefinitely for a host; a stranded TX cannot. */
        bool pending=mux_link.out==ML_PENDING;
        u32 now=get_tmr_ms();
        if(pending&&(u32)(now-mux_tx_started)>=5000u)meapi_link_cancel(&mux_link);
        u32 before_gen=mux_link.generation;
        meapi_link_step(&mux_link,&passive_io,NULL);
        if(before_gen!=mux_link.generation){admin_drop();delta_reset();}
        if(pending&&mux_link.phase==ML_RUN&&mux_link.out==ML_IDLE&&admin_pending){
            admin_ready=admin_pending;admin_pending=0;
        }
        if(mux_link.phase!=ML_RUN)admin_drop();
        if(!pending&&mux_link.out==ML_PENDING)mux_tx_started=now;
        if(mux_link.phase==ML_OFF){screen_release();delta_reset();}
        return mux_link.phase!=ML_OFF;
    }
    exo_passive_step(&passive,&passive_io,NULL);
    return passive.phase!=EXOP_OFF;
}
void exo_usb_passive_cancel(void)
{
    passive_watchdog.trial=false;
    exo_passive_cancel(&passive);
    admin_drop();
    screen_release();delta_reset();
    meapi_link_cancel(&mux_link);
}
void exo_usb_passive_quiesce(void)
{
    /* Only discovery instances; manual EXR is separate. */
    exo_usb_passive_cancel();
    exo_usb_passive_poll();
}
