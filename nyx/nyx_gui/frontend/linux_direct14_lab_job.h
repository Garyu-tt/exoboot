/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_LAB_JOB_H
#define EXOBOOT_LINUX_DIRECT14_LAB_JOB_H

#ifdef EXO_R228_PROFILE15_PROFILE
#include "../../../exoboot/remote/linux_direct15_profile.h"
#endif
#ifdef EXO_R228_PROFILE15_LIVE
#include "../../../exoboot/remote/linux_direct15_live.h"
_Static_assert(LD15_LIVE_OFFSET>=LD15_PROFILE_OFFSET+LD15_PROFILE_WORDS*4u,"live overlaps receipt");
_Static_assert(LD15_LIVE_OFFSET+LD15_LIVE_WORDS*4u<=0x1000u,"live exceeds mailbox");
#endif
#ifdef EXO_R228_PROFILE15_TIMED
#include "../../../exoboot/remote/linux_direct15_timing.h"
_Static_assert(LD15_TIMING_OFFSET>=LD15_LIVE_OFFSET+LD15_LIVE_WORDS*4u,"timing overlaps live");
_Static_assert(LD15_TIMING_OFFSET+LD15_TIMING_WORDS*4u<=0x1000u,"timing exceeds mailbox");
#endif
/* Included only by gui.c after its MEAPI/UI ownership state is declared. */
struct exo_linux_direct14_job {
    u32 state,run_id,verdict,error,elapsed_ms,mailbox_words,timeout_ms;
    u32 stop_observed,poll_count,quiesce_result,content_check,flags;
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
    u32 thermal_flags,thermal_sample_count,thermal_sample_failures;
    u8 thermal_start,thermal_maximum,thermal_last;
#endif
    u8 runtime_sha[32],kernel_sha[32],initramfs_sha[32],snapshot_sha[32];
    struct exo_p0_ccplex_report start_power,stop_power;
    struct exo_p0_bpmp_cache_line_receipt stop_invalidate;
    uint32_t mailbox[LINUX_DIRECT14_SNAPSHOT_WORDS];
#ifdef EXO_R228_PROFILE15_PROFILE
    uint32_t profile[LD15_PROFILE_WORDS],profile_ready;
    u8 profile_sha[32];
#endif
#ifdef EXO_R228_PROFILE15_LIVE
    struct ld15_live_ring live;
    u32 live_ready;
#endif
#ifdef EXO_R228_PROFILE15_TIMED
    uint32_t timing[LD15_TIMING_WORDS];
    u32 timing_ready;
    u8 timing_sha[32];
#endif
};

_Static_assert(sizeof(struct exo_p0_ccplex_report)==16,
    "profile14 checked-power target ABI changed");
_Static_assert(sizeof(struct exo_p0_bpmp_cache_line_receipt)==60,
    "profile14 addressed-cache receipt changed");
_Static_assert(EXO_SHA256_STREAM_MAX_CHUNK==SE_LL_MAX_SIZE,
    "profile14 streaming SHA limit diverged from Tegra210 SE");
_Static_assert(LINUX_DIRECT14_RUNTIME_ADDRESS==PSTORE_ADDR+PSTORE_SZ,
    "profile14 runtime must follow the panic-storage reservation");
_Static_assert(LINUX_DIRECT14_RUNTIME_ADDRESS>=RAM_DISK_ADDR&&
    LINUX_DIRECT14_INITRAMFS_END<=RAM_DISK_ADDR+RAM_DISK_SZ,
    "profile14 file assets must stay inside the retired RAM-disk window");
_Static_assert(LINUX_DIRECT14_GUEST_ADDRESS==SDMMC_ALT_DMA_BUFFER,
    "profile14 guest must match the retired alternate SD DMA window");
_Static_assert(LINUX_DIRECT14_GUEST_END<=NYX_STORAGE_ADDR,
    "profile14 guest overlaps persistent Nyx storage");
#ifdef EXO_R228_PROFILE15_NATIVE
_Static_assert(LINUX_DIRECT15_NATIVE_ARENA_ADDRESS>=RAM_DISK_ADDR&&
    LINUX_DIRECT15_NATIVE_ARENA_END<=RAM_DISK_ADDR+RAM_DISK_SZ,
    "profile15 native arena must stay inside the retired RAM-disk window");
#endif

static struct exo_linux_direct14_job exo_linux_direct14_job;
static bool exo_linux_direct14_trial_active;
static bool exo_linux_direct14_quarantined;
extern bool exo_usb_linux_direct14_assets_ready(void) __attribute__((weak));
extern bool nyx_payload_chainloader_is_inactive(void);

static void _exo_linux_direct14_fail(u32 error)
{
    exo_linux_direct14_job.error=error;
    exo_linux_direct14_job.verdict=LINUX_DIRECT14_LAB_ERROR;
    __asm__ volatile("":::"memory");
    exo_linux_direct14_job.state=LINUX_DIRECT14_LAB_FAILED;
}

static void _exo_linux_direct14_quarantine(void)
{
    exo_linux_direct14_quarantined=true;
    exo_linux_direct14_job.flags|=LINUX_DIRECT14_LAB_FLAG_QUARANTINED;
}

#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
static int _exo_linux_direct14_arm_fan(void)
{
    u32 duty=0;
    exo_linux_direct14_fan_hold=true;
    fan_set_duty(LINUX_DIRECT14_DIAGNOSTIC_FAN_DUTY);
    fan_get_speed(&duty,NULL);
    if(duty!=LINUX_DIRECT14_DIAGNOSTIC_FAN_DUTY){
        exo_linux_direct14_job.thermal_flags|=
            LINUX_DIRECT14_DIAGNOSTIC_THERMAL_ABORTED;
        _exo_linux_direct14_fail(
            LINUX_DIRECT14_DIAGNOSTIC_ERROR_FAN_ARM);
        return 0;
    }
    exo_linux_direct14_job.thermal_flags|=
        LINUX_DIRECT14_DIAGNOSTIC_FAN_ARMED;
    return 1;
}

static int _exo_linux_direct14_sample_thermal(void)
{
    u8 temp=0;
    if(!tmp451_get_soc_temp_checked(&temp)){
        ++exo_linux_direct14_job.thermal_sample_failures;
        exo_linux_direct14_job.thermal_flags|=
            LINUX_DIRECT14_DIAGNOSTIC_THERMAL_ABORTED;
        _exo_linux_direct14_fail(
            LINUX_DIRECT14_DIAGNOSTIC_ERROR_THERMAL_SENSOR);
        return 0;
    }
    if(!exo_linux_direct14_job.thermal_sample_count)
        exo_linux_direct14_job.thermal_start=temp;
    exo_linux_direct14_job.thermal_last=temp;
    if(temp>exo_linux_direct14_job.thermal_maximum)
        exo_linux_direct14_job.thermal_maximum=temp;
    ++exo_linux_direct14_job.thermal_sample_count;
    exo_linux_direct14_job.thermal_flags|=
        LINUX_DIRECT14_DIAGNOSTIC_THERMAL_SAMPLED;
    if(!linux_direct14_thermal_sample_allowed(temp)){
        exo_linux_direct14_job.thermal_flags|=
            LINUX_DIRECT14_DIAGNOSTIC_THERMAL_ABORTED;
        _exo_linux_direct14_fail(
            LINUX_DIRECT14_DIAGNOSTIC_ERROR_THERMAL_LIMIT);
        return 0;
    }
    return 1;
}

static void _exo_linux_direct14_release_fan_after_cleanup(void)
{
    u8 temp=0;
    if(!exo_linux_direct14_quarantined&&
       tmp451_get_soc_temp_checked(&temp)&&
       linux_direct14_thermal_sample_allowed(temp)){
        fan_set_from_temp(temp);
        exo_linux_direct14_fan_hold=false;
    }
}
#endif

static int _exo_linux_direct14_sha_oneshot(void *context,void *hash,
    const void *source,uint32_t size)
{
    (void)context;return se_sha_hash_256_oneshot(hash,source,size);
}
static int _exo_linux_direct14_sha_start(void *context,void *hash,
    const void *source,uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_start(hash,source,size,true);
}
static int _exo_linux_direct14_sha_update(void *context,void *hash,
    const void *source,uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_update(hash,source,size,true);
}
static int _exo_linux_direct14_sha_end(void *context,void *hash,
    uint64_t total_size,const void *source,uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_end(hash,total_size,source,size,true);
}
static const struct exo_sha256_stream_ops exo_linux_direct14_sha_ops={
    _exo_linux_direct14_sha_oneshot,_exo_linux_direct14_sha_start,
    _exo_linux_direct14_sha_update,_exo_linux_direct14_sha_end,0
};

static int _exo_linux_direct14_read_file(const char *path,void *destination,
    u32 size,const u8 expected[32],u8 actual[32],u32 read_error,
    u32 hash_error)
{
    FIL f;UINT got=0;FRESULT fr=f_open(&f,path,FA_READ|FA_OPEN_EXISTING);
    if(fr!=FR_OK){_exo_linux_direct14_fail(read_error);return 0;}
    if(f_size(&f)!=size)fr=FR_INVALID_PARAMETER;
    else fr=f_read(&f,destination,size,&got);
    FRESULT close_fr=f_close(&f);
    if(fr!=FR_OK||close_fr!=FR_OK||got!=size){
        _exo_linux_direct14_fail(read_error);return 0;
    }
    if(exo_sha256_stream_memory(actual,destination,size,
       &exo_linux_direct14_sha_ops)||
       memcmp(actual,expected,32)){
        _exo_linux_direct14_fail(hash_error);return 0;
    }
    return 1;
}

static bool _exo_linux_direct14_can_start(void)
{
    return exo_usb_linux_direct14_assets_ready&&
        exo_usb_linux_direct14_assets_ready()&&
        exo_linux_direct14_trial_active&&
        exo_linux_direct14_job.state==LINUX_DIRECT14_LAB_IDLE&&
        !sd_get_card_mounted()&&
        nyx_payload_chainloader_is_inactive()&&
        exo_passive_trial&&exo_mux_trial&&
        !do_auto_reload&&!nyx_options_get_ini_changes_made()&&
        !exo_interface_dirty();
}

static bool _exo_linux_direct14_is_quarantined(void)
{
    return exo_linux_direct14_quarantined;
}

static void _exo_linux_direct14_put_power(u8 *out,
    const struct exo_p0_ccplex_report *report)
{
    const u32 fields[]={report->result,report->phase,report->repair_wait,
        report->failures,report->mutations,
        (u32)report->release_attempted|((u32)report->stop_attempted<<1)};
    for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++)
        exo_cmd_put(out+4*i,fields[i]);
}

static size_t _exo_linux_direct14_status(u8 *out,size_t capacity)
{
    if(!out||capacity<LINUX_DIRECT14_LAB_STATUS_BYTES)return 0;
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
    const u32 thermal_packed=linux_direct14_thermal_pack(
        exo_linux_direct14_job.thermal_start,
        exo_linux_direct14_job.thermal_maximum,
        exo_linux_direct14_job.thermal_last,
        (exo_linux_direct14_job.thermal_flags&
            LINUX_DIRECT14_DIAGNOSTIC_FAN_ARMED)?
                LINUX_DIRECT14_DIAGNOSTIC_FAN_DUTY:0);
    const u32 thermal_counts=
        (exo_linux_direct14_job.thermal_sample_count&0xffffu)|
        ((exo_linux_direct14_job.thermal_sample_failures&0xffffu)<<16);
#define EXO_LD14_RESERVED_STATUS exo_linux_direct14_job.thermal_flags, \
    thermal_packed,thermal_counts
#else
#define EXO_LD14_RESERVED_STATUS 0,0,0
#endif
    const u32 fields[]={LINUX_DIRECT14_LAB_VERSION,
        exo_linux_direct14_job.state,exo_linux_direct14_job.run_id,
        exo_linux_direct14_job.verdict,exo_linux_direct14_job.error,
        exo_linux_direct14_job.elapsed_ms,
        exo_linux_direct14_job.mailbox_words,
        exo_linux_direct14_job.timeout_ms,
        exo_linux_direct14_job.stop_observed,
        exo_linux_direct14_job.poll_count,
        exo_linux_direct14_job.quiesce_result,
        exo_linux_direct14_job.content_check,
        exo_linux_direct14_job.flags,EXO_LD14_RESERVED_STATUS};
#undef EXO_LD14_RESERVED_STATUS
    for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++)
        exo_cmd_put(out+4*i,fields[i]);
    memcpy(out+64,exo_linux_direct14_job.runtime_sha,32);
    memcpy(out+96,exo_linux_direct14_job.kernel_sha,32);
    memcpy(out+128,exo_linux_direct14_job.initramfs_sha,32);
    memcpy(out+160,exo_linux_direct14_job.snapshot_sha,32);
    _exo_linux_direct14_put_power(out+192,
        &exo_linux_direct14_job.start_power);
    _exo_linux_direct14_put_power(out+216,
        &exo_linux_direct14_job.stop_power);
    const struct exo_p0_bpmp_cache_line_receipt *r=
        &exo_linux_direct14_job.stop_invalidate;
    const u32 line[]={r->requested_address,r->initial_config,r->initial_events,
        r->armed_config,r->armed_events,r->observed_address,r->final_config,
        r->final_events,r->final_address,r->post_clear_events,r->request,
        r->flags,r->clear_count,r->result,r->failure};
    for(unsigned i=0;i<sizeof line/sizeof line[0];i++)
        exo_cmd_put(out+240+4*i,line[i]);
    return LINUX_DIRECT14_LAB_STATUS_BYTES;
}

static size_t _exo_linux_direct14_read(u32 run_id,u32 offset,u32 words,
    u8 *out,size_t capacity)
{
    if(!out||!run_id||run_id!=exo_linux_direct14_job.run_id||
       (exo_linux_direct14_job.state!=LINUX_DIRECT14_LAB_COMPLETE&&
        exo_linux_direct14_job.state!=LINUX_DIRECT14_LAB_FAILED)||
       exo_linux_direct14_job.mailbox_words!=LINUX_DIRECT14_SNAPSHOT_WORDS||
       !words||words>LINUX_DIRECT14_LAB_READ_WORDS||
       offset>LINUX_DIRECT14_SNAPSHOT_WORDS||
       words>LINUX_DIRECT14_SNAPSHOT_WORDS-offset||capacity<4u*words)
        return 0;
    for(u32 i=0;i<words;i++)
        exo_cmd_put(out+4*i,exo_linux_direct14_job.mailbox[offset+i]);
    return 4u*words;
}

#ifdef EXO_R228_PROFILE15_PROFILE
/* Immutable terminal receipt; never read live shared memory here. */
static size_t _exo_linux_direct15_profile_read(u32 run_id,u8 *out,size_t capacity)
{
    const struct exo_linux_direct14_job *j=&exo_linux_direct14_job;
    if(!out || capacity<264 || !run_id || run_id!=j->run_id ||
       j->state!=LINUX_DIRECT14_LAB_COMPLETE || j->verdict!=LINUX_DIRECT14_LAB_PASS ||
       exo_linux_direct14_quarantined || j->flags!=0xfe ||
       !j->profile_ready || j->mailbox_words!=LINUX_DIRECT14_SNAPSHOT_WORDS ||
       memcmp(j->runtime_sha,linux_direct14_runtime_sha256,32))
        return 0;
    exo_cmd_put(out,1);exo_cmd_put(out+4,run_id);
    memcpy(out+8,j->runtime_sha,32);
    memcpy(out+40,j->snapshot_sha,32);
    memcpy(out+72,j->profile_sha,32);
    for(unsigned i=0;i<LD15_PROFILE_WORDS;i++)
        exo_cmd_put(out+104+4*i,j->profile[i]);
    return 264;
}
#endif

#ifdef EXO_R228_PROFILE15_LIVE
/* Read retained, immutable history only after successful checked cleanup.
 * Two records fit in a single management response. All pages bind to the
 * same run, runtime, legacy receipt and terminal extension identity. */
static size_t _exo_linux_direct15_history_read(u32 run,u32 offset,u8 *out,size_t cap)
{
    const struct exo_linux_direct14_job *j=&exo_linux_direct14_job;
    const struct ld15_live_ring *r=&j->live;
    if(!out||!run||run!=j->run_id||j->state!=LINUX_DIRECT14_LAB_COMPLETE||
       j->verdict!=LINUX_DIRECT14_LAB_PASS||j->flags!=0xfe||
       exo_linux_direct14_quarantined||!j->profile_ready||!j->live_ready||
       memcmp(j->runtime_sha,linux_direct14_runtime_sha256,32)||
       !r->count||r->count>LD15_LIVE_CAPACITY||offset>=r->count||(offset&1u))return 0;
    u32 count=r->count-offset;
    if(count>2)count=2;
    size_t bytes=132+count*176u;
    if(cap<bytes)return 0;
    u32 header[9]={1,run,r->count,offset,count,r->attempts,r->rejected,r->duplicates,r->overwritten};
    for(unsigned i=0;i<9;i++)exo_cmd_put(out+4*i,header[i]);
    memcpy(out+36,j->runtime_sha,32);
    memcpy(out+68,j->snapshot_sha,32);
    memcpy(out+100,j->profile_sha,32);
    for(unsigned i=0;i<count;i++){
        const uint32_t *record=ld15_live_at(r,offset+i);
        for(unsigned k=0;k<LD15_LIVE_WORDS;k++)exo_cmd_put(out+132+i*176u+k*4u,record[k]);
    }
    return bytes;
}
#endif

#ifdef EXO_R228_PROFILE15_TIMED
static size_t _exo_linux_direct15_timing_read(u32 run,u8 *out,size_t cap)
{
    const struct exo_linux_direct14_job *j=&exo_linux_direct14_job;
    if(!out||cap<236||!run||run!=j->run_id||j->state!=LINUX_DIRECT14_LAB_COMPLETE||
       j->verdict!=LINUX_DIRECT14_LAB_PASS||j->flags!=0xfe||exo_linux_direct14_quarantined||
       !j->timing_ready||!j->profile_ready||memcmp(j->runtime_sha,linux_direct14_runtime_sha256,32))return 0;
    exo_cmd_put(out,1);exo_cmd_put(out+4,run);
    memcpy(out+8,j->runtime_sha,32);memcpy(out+40,j->snapshot_sha,32);
    memcpy(out+72,j->profile_sha,32);memcpy(out+104,j->timing_sha,32);
    for(unsigned i=0;i<LD15_TIMING_WORDS;i++)exo_cmd_put(out+136+4*i,j->timing[i]);
    return 236;
}
#endif

static int _exo_linux_direct14_cache_maintenance(u32 op,u32 failure)
{
    enum exo_p0_wait_result result=bpmp_p0_cache_maintenance_checked(op,
        LINUX_DIRECT14_LAB_CACHE_BUDGET_US,
        LINUX_DIRECT14_LAB_CACHE_MAX_READS);
    if(result==EXO_P0_WAIT_READY)return 1;
    _exo_linux_direct14_quarantine();
    _exo_linux_direct14_fail(failure);
    return 0;
}

static int _exo_linux_direct14_poll_stop(void)
{
    enum exo_p0_wait_result result=bpmp_p0_cache_invalid_line_checked(
        LINUX_DIRECT14_STOP_ADDRESS,LINUX_DIRECT14_LAB_CACHE_BUDGET_US,
        LINUX_DIRECT14_LAB_CACHE_MAX_READS,
        &exo_linux_direct14_job.stop_invalidate);
    if(result!=EXO_P0_WAIT_READY){
        _exo_linux_direct14_quarantine();
        return -1;
    }
    u32 stop=*(volatile u32 *)(uintptr_t)LINUX_DIRECT14_STOP_ADDRESS;
    if(stop==LINUX_DIRECT14_STOP_VALUE){
        exo_linux_direct14_job.stop_observed=1;
        exo_linux_direct14_job.flags|=LINUX_DIRECT14_LAB_FLAG_STOP_OBSERVED;
        return 1;
    }
    return stop? -2:0;
}

#ifdef EXO_R228_PROFILE14_CACHE_MMU
static int _exo_linux_direct14_record_stop_poll(void)
{
    ++exo_linux_direct14_job.poll_count;
    int observed=_exo_linux_direct14_poll_stop();
    if(observed<0)
        exo_linux_direct14_job.error=observed==-1?
            LINUX_DIRECT14_LAB_ERROR_STOP_INVALIDATE:
            LINUX_DIRECT14_LAB_ERROR_STOP_VALUE;
    return observed;
}
#endif

#ifdef EXO_R228_PROFILE15_LIVE
/* Invalidate only the six lines covering the fixed read-only journal.
 * Never touch the STOP-line receipt or enable USB while the guest runs. */
static int _exo_ld15_live_read(uint32_t out[LD15_LIVE_WORDS],u32 started)
{
    const u32 address=LINUX_DIRECT14_MAILBOX_ADDRESS+LD15_LIVE_OFFSET;
    struct exo_p0_bpmp_cache_line_receipt receipt;
    for(unsigned offset=0;offset<LD15_LIVE_WORDS*4u;offset+=32u){
        u32 elapsed=(u32)(get_tmr_us()-started);
        if(elapsed>=2000u)return 0;
        if(bpmp_p0_cache_invalid_line_checked(address+offset,2000u-elapsed,
            LINUX_DIRECT14_LAB_CACHE_MAX_READS,&receipt)!=EXO_P0_WAIT_READY)
            return -1;
    }
    volatile const u32 *mailbox=(volatile const u32 *)(uintptr_t)address;
    for(unsigned i=0;i<LD15_LIVE_WORDS;i++)out[i]=mailbox[i];
    return 1;
}
static int _exo_ld15_live_tick(void)
{
    struct ld15_live_ring *ring=&exo_linux_direct14_job.live;
    if(!ld15_live_due(ring,get_tmr_ms()))return 1;
    uint32_t a[LD15_LIVE_WORDS],b[LD15_LIVE_WORDS];
    u32 started=get_tmr_us();
    int status=_exo_ld15_live_read(a,started);
    if(status>0)status=_exo_ld15_live_read(b,started);
    if(status<0){
        _exo_linux_direct14_quarantine();
        exo_linux_direct14_job.error=LINUX_DIRECT14_LAB_ERROR_STOP_INVALIDATE;
        return -1;
    }
    if(status>0)(void)ld15_live_push(ring,a,b);
    else ++ring->rejected;
    return 1;
}
#endif

static int _exo_linux_direct14_capture(void)
{
    volatile uint32_t *mailbox=(volatile uint32_t *)(uintptr_t)
        LINUX_DIRECT14_MAILBOX_ADDRESS;
    for(unsigned i=0;i<LINUX_DIRECT14_SNAPSHOT_WORDS;i++)
        exo_linux_direct14_job.mailbox[i]=mailbox[i];
    exo_linux_direct14_job.mailbox_words=LINUX_DIRECT14_SNAPSHOT_WORDS;
    if(se_sha_hash_256_oneshot(exo_linux_direct14_job.snapshot_sha,
       exo_linux_direct14_job.mailbox,
       sizeof exo_linux_direct14_job.mailbox)){
        _exo_linux_direct14_fail(LINUX_DIRECT14_LAB_ERROR_SNAPSHOT_HASH);
        return 0;
    }
    exo_linux_direct14_job.content_check=linux_direct14_check_snapshot_content(
        exo_linux_direct14_job.mailbox,LINUX_DIRECT14_SNAPSHOT_WORDS);
#ifdef EXO_R228_PROFILE15_PROFILE
    const u32 required=LINUX_DIRECT14_LAB_FLAG_CPU_STOPPED|
        LINUX_DIRECT14_LAB_FLAG_FINAL_INVALID|LINUX_DIRECT14_LAB_FLAG_ASSETS_VERIFIED|
        LINUX_DIRECT14_LAB_FLAG_STOP_OBSERVED;
    if((exo_linux_direct14_job.flags&required)==required &&
       !exo_linux_direct14_quarantined &&
       exo_linux_direct14_job.content_check==LINUX_DIRECT14_CHECK_PASS &&
       !memcmp(exo_linux_direct14_job.runtime_sha,linux_direct14_runtime_sha256,32)){
        for(unsigned i=0;i<LD15_PROFILE_WORDS;i++)
            exo_linux_direct14_job.profile[i]=mailbox[LD15_PROFILE_OFFSET/4u+i];
        if(ld15_profile_valid(exo_linux_direct14_job.profile,LD15_PROFILE_WORDS,
           exo_linux_direct14_job.mailbox,LINUX_DIRECT14_SNAPSHOT_WORDS) &&
           !se_sha_hash_256_oneshot(exo_linux_direct14_job.profile_sha,
              exo_linux_direct14_job.profile,sizeof exo_linux_direct14_job.profile))
            exo_linux_direct14_job.profile_ready=1;
        else memset(exo_linux_direct14_job.profile,0,sizeof exo_linux_direct14_job.profile);
#ifdef EXO_R228_PROFILE15_LIVE
#ifdef EXO_R228_PROFILE15_TIMED
        if(exo_linux_direct14_job.profile_ready){
            for(unsigned i=0;i<LD15_TIMING_WORDS;i++)
                exo_linux_direct14_job.timing[i]=mailbox[LD15_TIMING_OFFSET/4u+i];
            if(ld15_timing_valid(exo_linux_direct14_job.timing,exo_linux_direct14_job.mailbox,
                exo_linux_direct14_job.profile)&&
               !se_sha_hash_256_oneshot(exo_linux_direct14_job.timing_sha,
                exo_linux_direct14_job.timing,sizeof exo_linux_direct14_job.timing))
                exo_linux_direct14_job.timing_ready=1;
        }
#endif
        if(exo_linux_direct14_job.profile_ready){
            uint32_t final[LD15_LIVE_WORDS];
            for(unsigned i=0;i<LD15_LIVE_WORDS;i++)final[i]=mailbox[LD15_LIVE_OFFSET/4u+i];
            /* Only publish the retained history if its terminal boundary
             * equals the immutable, independently validated SFP1 receipt. */
            if(ld15_live_valid(final)&&
               !memcmp(final+8,exo_linux_direct14_job.profile+5,136)&&
               ld15_live_push(&exo_linux_direct14_job.live,final,final)>=0)
                exo_linux_direct14_job.live_ready=1;
        }
#endif
    }
#endif
    return 1;
}

struct exo_linux_direct14_transaction_context {
    u32 started;
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
    u32 thermal_last_ms;
#endif
};

static int _exo_linux_direct14_transaction_call(void *opaque,
    enum linux_direct14_transaction_step step)
{
    struct exo_linux_direct14_transaction_context *context=opaque;
    switch(step){
    case LINUX_DIRECT14_TX_RAMDISK_RETIRE:
        if(ram_disk_deinit()||ram_disk_is_active()){
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_RAM_DISK_BUSY);return 0;
        }
        return 1;
    case LINUX_DIRECT14_TX_SD_MOUNT:
        if(sd_get_card_mounted()||sd_mount()){
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_SD_MOUNT);return 0;
        }
        return 1;
    case LINUX_DIRECT14_TX_RUNTIME_READ_HASH_CLOSE:
        return _exo_linux_direct14_read_file(LINUX_DIRECT14_RUNTIME_PATH,
            (void *)(uintptr_t)LINUX_DIRECT14_RUNTIME_ADDRESS,
            LINUX_DIRECT14_RUNTIME_BYTES,linux_direct14_runtime_sha256,
            exo_linux_direct14_job.runtime_sha,
            LINUX_DIRECT14_LAB_ERROR_RUNTIME_READ,
            LINUX_DIRECT14_LAB_ERROR_RUNTIME_HASH);
    case LINUX_DIRECT14_TX_KERNEL_READ_HASH_CLOSE:
        return _exo_linux_direct14_read_file(LINUX_DIRECT14_KERNEL_PATH,
            (void *)(uintptr_t)LINUX_DIRECT14_KERNEL_ADDRESS,
            LINUX_DIRECT14_KERNEL_BYTES,linux_direct14_kernel_sha256,
            exo_linux_direct14_job.kernel_sha,
            LINUX_DIRECT14_LAB_ERROR_KERNEL_READ,
            LINUX_DIRECT14_LAB_ERROR_KERNEL_HASH);
    case LINUX_DIRECT14_TX_INITRAMFS_READ_HASH_CLOSE:
        if(!_exo_linux_direct14_read_file(LINUX_DIRECT14_INITRAMFS_PATH,
           (void *)(uintptr_t)LINUX_DIRECT14_INITRAMFS_ADDRESS,
           LINUX_DIRECT14_INITRAMFS_BYTES,linux_direct14_initramfs_sha256,
           exo_linux_direct14_job.initramfs_sha,
           LINUX_DIRECT14_LAB_ERROR_INITRAMFS_READ,
           LINUX_DIRECT14_LAB_ERROR_INITRAMFS_HASH))return 0;
        exo_linux_direct14_job.flags|=
            LINUX_DIRECT14_LAB_FLAG_ASSETS_VERIFIED;
        return 1;
    case LINUX_DIRECT14_TX_SD_UNMOUNT:
        if(linux_direct14_transaction_checked_unmount(
           sd_unmount_checked())<0){
            _exo_linux_direct14_quarantine();
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_SD_UNMOUNT);return -1;
        }
        return 1;
    case LINUX_DIRECT14_TX_STORAGE_QUIESCE:{
        enum skr_r228_profile13_platform_quiesce_result quiesce=
            skr_r228_profile13_platform_quiesce();
        exo_linux_direct14_job.quiesce_result=quiesce;
        if(linux_direct14_transaction_checked_quiesce(
           quiesce==SKR_R228_PROFILE13_PLATFORM_QUIESCED)<0){
            _exo_linux_direct14_quarantine();
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_STORAGE_QUIESCE);return -1;
        }
        exo_linux_direct14_job.flags|=
            LINUX_DIRECT14_LAB_FLAG_STORAGE_QUIESCED;
        return 1;
    }
    case LINUX_DIRECT14_TX_GUEST_ZERO:
        memset((void *)(uintptr_t)LINUX_DIRECT14_GUEST_ADDRESS,0,
            LINUX_DIRECT14_GUEST_BYTES);
#ifdef EXO_R228_PROFILE15_NATIVE
        memset((void *)(uintptr_t)LINUX_DIRECT15_NATIVE_ARENA_ADDRESS,0,
            LINUX_DIRECT15_NATIVE_ARENA_BYTES);
#endif
        return 1;
    case LINUX_DIRECT14_TX_INPUT_PREPARE:{
        volatile uint32_t *mailbox=(volatile uint32_t *)(uintptr_t)
            LINUX_DIRECT14_MAILBOX_ADDRESS;
        memset((void *)mailbox,0,LINUX_DIRECT14_SNAPSHOT_BYTES);
#ifdef EXO_R228_PROFILE15_PROFILE
        memset((void *)(mailbox+LD15_PROFILE_OFFSET/4u),0,LD15_PROFILE_WORDS*4u);
#endif
#ifdef EXO_R228_PROFILE15_LIVE
        memset((void *)(mailbox+LD15_LIVE_OFFSET/4u),0,LD15_LIVE_WORDS*4u);
#endif
#ifdef EXO_R228_PROFILE15_TIMED
        memset((void *)(mailbox+LD15_TIMING_OFFSET/4u),0,LD15_TIMING_WORDS*4u);
#endif
        if(!linux_direct14_write_inputs((uint32_t *)mailbox,
           LINUX_DIRECT14_SNAPSHOT_WORDS)){
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_INPUT_PREPARE);return 0;
        }
        if(mailbox[LINUX_DIRECT14_STOP_WORD]!=0){
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_STOP_VALUE);return 0;
        }
        exo_linux_direct14_job.flags|=
            LINUX_DIRECT14_LAB_FLAG_INPUTS_PUBLISHED;
        return 1;
    }
    case LINUX_DIRECT14_TX_CACHE_CLEAN:
        return _exo_linux_direct14_cache_maintenance(
            BPMP_MMU_MAINT_CLN_INV_WAY,
            LINUX_DIRECT14_LAB_ERROR_CACHE_CLEAN)?1:-1;
    case LINUX_DIRECT14_TX_CPU_START:{
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
        if(!_exo_linux_direct14_arm_fan()||
           !_exo_linux_direct14_sample_thermal())return 0;
#endif
        context->started=get_tmr_ms();
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
        context->thermal_last_ms=context->started;
#endif
        enum exo_p0_ccplex_result power=ccplex_boot_cpu0_checked(
            LINUX_DIRECT14_RUNTIME_ADDRESS,
            &exo_linux_direct14_job.start_power);
        if(power==EXO_P0_CCPLEX_OK){
            exo_linux_direct14_job.flags|=
                LINUX_DIRECT14_LAB_FLAG_CPU_STARTED;
            return 1;
        }
        exo_linux_direct14_job.elapsed_ms=
            (u32)(get_tmr_ms()-context->started);
        if(power==EXO_P0_CCPLEX_UNCERTAIN||
           exo_linux_direct14_job.start_power.phase==
               EXO_P0_CCPLEX_QUARANTINED)
            _exo_linux_direct14_quarantine();
        if(!exo_linux_direct14_quarantined&&
           exo_linux_direct14_job.start_power.stop_attempted&&
           _exo_linux_direct14_cache_maintenance(
               BPMP_MMU_MAINT_INVALID_WAY,
               LINUX_DIRECT14_LAB_ERROR_CACHE_INVALID))
            exo_linux_direct14_job.flags|=
                LINUX_DIRECT14_LAB_FLAG_FINAL_INVALID;
        if(exo_linux_direct14_job.state!=LINUX_DIRECT14_LAB_FAILED)
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_POWER_START);
        return exo_linux_direct14_quarantined?-1:0;
    }
    case LINUX_DIRECT14_TX_STOP_POLL:
        while((u32)(get_tmr_ms()-context->started)<
              LINUX_DIRECT14_LAB_TIMEOUT_MS){
#ifdef EXO_R228_PROFILE14_CACHE_MMU
            int observed=_exo_linux_direct14_record_stop_poll();
            if(observed>0)return 1;
            if(observed<0)return observed==-1?-1:0;
#else
            ++exo_linux_direct14_job.poll_count;
            int observed=_exo_linux_direct14_poll_stop();
            if(observed>0)return 1;
            if(observed<0){
                exo_linux_direct14_job.error=observed==-1?
                    LINUX_DIRECT14_LAB_ERROR_STOP_INVALIDATE:
                    LINUX_DIRECT14_LAB_ERROR_STOP_VALUE;
                return observed==-1?-1:0;
            }
#endif
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
            u32 now=get_tmr_ms();
            if(linux_direct14_thermal_due(now,context->thermal_last_ms)){
                context->thermal_last_ms=now;
                if(!_exo_linux_direct14_sample_thermal())return 0;
            }
#endif
#ifdef EXO_R228_PROFILE15_LIVE
            if((u32)(get_tmr_ms()-context->started)<LINUX_DIRECT14_LAB_TIMEOUT_MS-10u &&
               _exo_ld15_live_tick()<0)return -1;
#endif
            u32 elapsed=(u32)(get_tmr_ms()-context->started);
            if(elapsed>=LINUX_DIRECT14_LAB_TIMEOUT_MS)break;
            u32 remaining=LINUX_DIRECT14_LAB_TIMEOUT_MS-elapsed;
            msleep(remaining<LINUX_DIRECT14_LAB_POLL_MS?remaining:
                LINUX_DIRECT14_LAB_POLL_MS);
        }
#ifdef EXO_R228_PROFILE14_CACHE_MMU
        /* The last bounded sleep may end at the deadline after STOP became
         * visible. Take exactly one terminal cache-line sample so that the
         * interval between the final pre-deadline poll and the deadline is
         * not a blind window. This adds no second guest execution period. */
        int observed=_exo_linux_direct14_record_stop_poll();
        if(observed>0)return 1;
        if(observed<0)return observed==-1?-1:0;
#endif
        exo_linux_direct14_job.error=LINUX_DIRECT14_LAB_ERROR_TIMEOUT;
        return 0;
    case LINUX_DIRECT14_TX_CPU_STOP:{
        enum exo_p0_ccplex_result power=ccplex_powergate_cpu0_checked(
            &exo_linux_direct14_job.stop_power);
        exo_linux_direct14_job.elapsed_ms=
            (u32)(get_tmr_ms()-context->started);
        if(power!=EXO_P0_CCPLEX_OK){
            _exo_linux_direct14_quarantine();
            _exo_linux_direct14_fail(
                LINUX_DIRECT14_LAB_ERROR_POWER_STOP);return -1;
        }
        exo_linux_direct14_job.flags|=
            LINUX_DIRECT14_LAB_FLAG_CPU_STOPPED;
        return 1;
    }
    case LINUX_DIRECT14_TX_FINAL_INVALID:
        if(!_exo_linux_direct14_cache_maintenance(
           BPMP_MMU_MAINT_INVALID_WAY,
           LINUX_DIRECT14_LAB_ERROR_CACHE_INVALID))return -1;
        exo_linux_direct14_job.flags|=
            LINUX_DIRECT14_LAB_FLAG_FINAL_INVALID;
        return 1;
    case LINUX_DIRECT14_TX_SNAPSHOT:
    {
        int captured=_exo_linux_direct14_capture();
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
        if(captured)_exo_linux_direct14_release_fan_after_cleanup();
#endif
        return captured;
    }
    default:return 0;
    }
}

static void _exo_linux_direct14_execute(void)
{
    const bool assets_ready=exo_usb_linux_direct14_assets_ready&&
        exo_usb_linux_direct14_assets_ready();
    memset(&exo_linux_direct14_job,0,sizeof exo_linux_direct14_job);
    exo_linux_direct14_quarantined=false;
    exo_linux_direct14_job.state=LINUX_DIRECT14_LAB_RUNNING;
    exo_linux_direct14_job.run_id=1;
    exo_linux_direct14_job.timeout_ms=LINUX_DIRECT14_LAB_TIMEOUT_MS;
    exo_linux_direct14_job.quiesce_result=
        SKR_R228_PROFILE13_PLATFORM_INVALID_ARGUMENT;
    exo_linux_direct14_job.content_check=LINUX_DIRECT14_CHECK_BAD_ARGUMENT;
    if(!exo_linux_direct14_trial_active){
        _exo_linux_direct14_fail(LINUX_DIRECT14_LAB_ERROR_NOT_TRIAL);return;
    }
    if(!nyx_payload_chainloader_is_inactive()){
        _exo_linux_direct14_fail(
            LINUX_DIRECT14_LAB_ERROR_CHAINLOADER_BUSY);return;
    }
    if(!assets_ready||!exo_passive_trial||!exo_mux_trial||do_auto_reload||
       nyx_options_get_ini_changes_made()||exo_interface_dirty()){
        _exo_linux_direct14_fail(LINUX_DIRECT14_LAB_ERROR_PRECONDITION);return;
    }
    if(!linux_direct14_lab_ownership_allowed(
       exo_usb_gadget_session.owner==EXO_USB_NONE,
       exo_usb_gadget_session.phase==EXO_USB_IDLE,
       usb_device_dma_is_quiesced(),
       nyx_payload_chainloader_is_inactive())){
        _exo_linux_direct14_fail(LINUX_DIRECT14_LAB_ERROR_USB_BUSY);return;
    }

    struct exo_linux_direct14_transaction_context context={0};
    struct linux_direct14_transaction_result transaction=
        linux_direct14_transaction_run(
            _exo_linux_direct14_transaction_call,&context);
    if(transaction.quarantined)_exo_linux_direct14_quarantine();
    if(transaction.outcome==LINUX_DIRECT14_TX_COMPLETE){
        exo_linux_direct14_job.verdict=
            exo_linux_direct14_job.content_check==LINUX_DIRECT14_CHECK_PASS?
            LINUX_DIRECT14_LAB_PASS:LINUX_DIRECT14_LAB_DIFFERENT;
        __asm__ volatile("":::"memory");
        exo_linux_direct14_job.state=LINUX_DIRECT14_LAB_COMPLETE;
        return;
    }
    if(exo_linux_direct14_job.error==LINUX_DIRECT14_LAB_ERROR_NONE)
        exo_linux_direct14_job.error=
            LINUX_DIRECT14_LAB_ERROR_PRECONDITION;
    _exo_linux_direct14_fail(exo_linux_direct14_job.error);
    return;

}

#endif
