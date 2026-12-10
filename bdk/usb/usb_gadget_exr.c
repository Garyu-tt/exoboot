/* SPDX-License-Identifier: GPL-2.0-only */
#include <bdk.h>
#include <stdlib.h>
#include <libs/fatfs/ff.h>
#include "../../exoboot/remote/usb_command.h"
#include "../../exoboot/remote/usb_rx.h"
#include "../../exoboot/remote/usb_passive.h"
#include "../../exoboot/remote/meapi_link.h"
#include <usb/usbd.h>
#include <usb/usb_session.h>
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
    static const char *const part[]={NULL,"exoboot/usb-nyx.part","exoboot/usb-skrillex.part"};
    static const char *const dst[]={NULL,"exoboot/usb-nyx.bin","exoboot/usb-skrillex.bin"};
    u8 actual[32] __attribute__((aligned(16)));
    if(slot<1||slot>2||!buf||!len||len>EXO_STAGE_MAX)return EXO_BAD_ARGUMENT;
    if(se_sha_hash_256_oneshot(actual,buf,len)||memcmp(actual,sha,32))return EXO_HASH;
    bool mount_here=!sd_get_card_mounted();
    if(mount_here&&sd_mount())return EXO_IO;
    unsigned status=EXO_IO;
    FIL f; UINT n=0; FRESULT fr;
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
    if(!ops.usb_device_init||!ops.usbd_end||!ops.usb_device_ep1_out_read||
       !ops.usb_device_ep1_out_reading_finish||!ops.usb_device_ep1_in_write||
       !ops.usbd_handle_ep0_ctrl_setup||!ops.usb_device_get_suspended)return result;
    if(!meapi_usb_request(EXO_USB_REMOTE))return USB_ERROR_INIT;
    result=ops.usb_device_init();
    if(result){
        exo_usb_stopping(&exo_usb_gadget_session,EXO_USB_REMOTE);
        ops.usbd_end(false,true);
        exo_usb_release(&exo_usb_gadget_session,EXO_USB_REMOTE);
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
    exo_usb_stopping(&exo_usb_gadget_session,EXO_USB_REMOTE);
    ops.usbd_end(true,false);
    exo_usb_release(&exo_usb_gadget_session,EXO_USB_REMOTE);
    if(allocation)free(allocation);
    if(!result)*action=pending;
    return result;
}

/* No UI references; scheduler may service this adapter between local tasks.
 * Only PING/STATUS/EXIT are accepted. Privileged commands stay in the
 * explicit local-consent path until authentication and arbitration exist. */
static struct exo_passive passive;
static struct meapi_link mux_link;
static u8 *screen_pixels;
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
static usb_ops_t passive_ops;
static bool passive_edci;
static int passive_result(int r)
{
    return r==USB_RES_OK?EXOP_OK:r==USB_ERROR_TIMEOUT?EXOP_WAIT:EXOP_FAIL;
}
static int passive_enum(void *ctx)
{
    (void)ctx;
    int r=passive_edci?usb_device_exr_poll():xusb_device_exr_poll();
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
    if(passive_ops.usb_device_get_suspended())return EXOP_FAIL;
    int r=passive_ops.usbd_handle_ep0_ctrl_setup(NULL);
    if(r)return EXOP_FAIL;
    u32 bytes=0;
    r=passive_edci?usb_device_exr_bulk_poll(in,&bytes):xusb_device_exr_bulk_poll(in,&bytes);
    *n=bytes;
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
    if(!exo_usb_stopping(&exo_usb_gadget_session,EXO_USB_PASSIVE))return EXOP_FAIL;
    passive_ops.usbd_end(true,false);
    return exo_usb_release(&exo_usb_gadget_session,EXO_USB_PASSIVE)?EXOP_OK:EXOP_FAIL;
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
    if(!meapi_usb_request(EXO_USB_PASSIVE))return USB_ERROR_INIT;
    passive_edci=hw_get_chip_id()==GP_HIDREV_MAJOR_T210;
    memset(&passive_ops,0,sizeof passive_ops);
    if(passive_edci)usb_device_get_ops(&passive_ops);else xusb_device_get_ops(&passive_ops);
    int r=passive_ops.usb_device_init();
    if(!r)r=passive_edci?usb_device_exr_begin(vid,pid,true):xusb_device_exr_begin(vid,pid,true);
    if(r){
        exo_usb_stopping(&exo_usb_gadget_session,EXO_USB_PASSIVE);
        passive_ops.usbd_end(false,true);
        exo_usb_release(&exo_usb_gadget_session,EXO_USB_PASSIVE);
        return r;
    }
    if(multiplexed){meapi_link_start(&mux_link,rx,tx);mux_link.capture=screen_capture_request;}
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
        meapi_link_step(&mux_link,&passive_io,NULL);
        if(!pending&&mux_link.out==ML_PENDING)mux_tx_started=now;
        if(mux_link.phase==ML_OFF)screen_release();
        return mux_link.phase!=ML_OFF;
    }
    exo_passive_step(&passive,&passive_io,NULL);
    return passive.phase!=EXOP_OFF;
}
void exo_usb_passive_cancel(void)
{
    exo_passive_cancel(&passive);

    screen_release();
    meapi_link_cancel(&mux_link);
}
void exo_usb_passive_quiesce(void)
{
    /* Only discovery instances; manual EXR is separate. */
    exo_usb_passive_cancel();
    exo_usb_passive_poll();
}