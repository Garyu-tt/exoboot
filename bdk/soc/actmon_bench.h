/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ACTMON_BENCH_H
#define EXO_ACTMON_BENCH_H
#include <stdint.h>
#include <soc/actmon.h>

/* Explicit laboratory workload, not a production sampler or calibration.
 * Caller owns disjoint scratch buffers and serializes ACTMON use. Clock
 * callback must be the same monotonic microsecond timer as the driver.
 * The caller must step or cancel before handoff. No allocation or sleeps. */
enum exo_bench_mode { EXO_BENCH_IDLE, EXO_BENCH_BPMP, EXO_BENCH_COPY };
#define EXO_BENCH_WORDS_MAX 16384u
#define EXO_BENCH_SLICE_WORDS 64u
#define EXO_BENCH_WINDOW_US 40000u
#define EXO_BENCH_LIMIT_US 60000u
struct exo_bench {
    const volatile uint32_t *src;
    volatile uint32_t *dst;
    uint32_t words, cursor, mode, running, started_us, work_us, slices;
    uint32_t checksum;
    uint64_t copied_bytes;
};
struct exo_bench_receipt {
    actmon_diag_sample_t counter;
    uint32_t elapsed_us, work_us, slices, checksum, mode;
    uint64_t copied_bytes;
};
static inline int exo_bench_begin(struct exo_bench *b,unsigned mode,
    const volatile uint32_t *src,volatile uint32_t *dst,uint32_t words,
    uint32_t (*now)(void))
{
    if(!b||!now||mode>EXO_BENCH_COPY)return ACTMON_DIAG_INVALID;
    if(b->running)return ACTMON_DIAG_BUSY;
    if(mode==EXO_BENCH_COPY){
        if(!src||!dst||!words||words>EXO_BENCH_WORDS_MAX)return ACTMON_DIAG_INVALID;
        uintptr_t a=(uintptr_t)src,d=(uintptr_t)dst,n=(uintptr_t)words*4u;
        if((a|d)&3u||a>UINTPTR_MAX-n||d>UINTPTR_MAX-n||
           (a<d+n&&d<a+n))return ACTMON_DIAG_INVALID;
    }else if(src||dst||words)return ACTMON_DIAG_INVALID;
    int rc=actmon_diag_begin();
    if(rc!=ACTMON_DIAG_PENDING)return rc;
    *b=(struct exo_bench){.src=src,.dst=dst,.words=words,.mode=mode,
        .running=1,.started_us=now(),.checksum=1};
    return ACTMON_DIAG_PENDING;
}
static inline int exo_bench_cancel(struct exo_bench *b)
{
    if(!b)return ACTMON_DIAG_INVALID;
    if(!b->running)return ACTMON_DIAG_OK;
    b->running=0;
    return actmon_diag_cancel();
}
static inline int exo_bench_step(struct exo_bench *b,uint32_t (*now)(void),
    struct exo_bench_receipt *out)
{
    if(!b||!now||!out)return ACTMON_DIAG_INVALID;
    *out=(struct exo_bench_receipt){0};
    if(!b->running)return ACTMON_DIAG_INVALID;
    uint32_t before=now(),elapsed=before-b->started_us;
    if(elapsed<EXO_BENCH_WINDOW_US){
        if(b->mode==EXO_BENCH_IDLE)return ACTMON_DIAG_PENDING;
        if(b->mode==EXO_BENCH_BPMP){
            /* A dependent integer chain; this runs on the bootloader CPU. */
            volatile uint32_t x=b->checksum;
            for(unsigned i=0;i<EXO_BENCH_SLICE_WORDS;i++)x=x*1664525u+1013904223u;
            b->checksum=x;
        }else{
            uint32_t n=b->words-b->cursor;
            if(n>EXO_BENCH_SLICE_WORDS)n=EXO_BENCH_SLICE_WORDS;
            for(uint32_t i=0;i<n;i++){
                uint32_t v=b->src[b->cursor+i];
                b->dst[b->cursor+i]=v;
                b->checksum^=v;
            }
            b->copied_bytes+=(uint64_t)n*4u;
            b->cursor+=n;
            if(b->cursor==b->words)b->cursor=0;
        }
        uint32_t end=now(),cost=end-before;
        if(cost>EXO_BENCH_LIMIT_US||b->work_us>EXO_BENCH_LIMIT_US-cost||
           b->slices==UINT32_MAX){
            int rc=exo_bench_cancel(b);
            return rc==ACTMON_DIAG_OK?ACTMON_DIAG_INVALID:rc;
        }
        b->work_us+=cost;
        ++b->slices;
        elapsed=end-b->started_us;
        if(elapsed<EXO_BENCH_WINDOW_US)return ACTMON_DIAG_PENDING;
    }
    /* A late first step cannot label an idle window as active work. */
    if(elapsed>EXO_BENCH_LIMIT_US||b->work_us>elapsed||
       (b->mode!=EXO_BENCH_IDLE&&!b->slices)){
        int rc=exo_bench_cancel(b);
        return rc==ACTMON_DIAG_OK?ACTMON_DIAG_INVALID:rc;
    }
    actmon_diag_sample_t sample={0};
    int rc=actmon_diag_poll(&sample);
    if(rc==ACTMON_DIAG_PENDING)return rc;
    b->running=0;
    if(rc==ACTMON_DIAG_OK){
        *out=(struct exo_bench_receipt){.counter=sample,.elapsed_us=elapsed,
            .work_us=b->work_us,.slices=b->slices,.checksum=b->checksum,
            .mode=b->mode,.copied_bytes=b->copied_bytes};
    }
    return rc;
}
#endif
