#!/usr/bin/env python3
"""Compile actual benchmark header with simulated timer and ACTMON lease."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
TEST=r"""
#include <assert.h>
#include <stdio.h>
#include "soc/actmon_bench.h"

static uint32_t clock_us, tick, start, active, begins, cancels, polls;
static int begin_rc=ACTMON_DIAG_PENDING, cancel_rc=ACTMON_DIAG_OK;
static uint32_t now(void){uint32_t n=clock_us;clock_us+=tick;return n;}
int actmon_diag_begin(void){
    ++begins;
    if(begin_rc==ACTMON_DIAG_PENDING){active=1;start=clock_us;}
    return begin_rc;
}
int actmon_diag_poll(actmon_diag_sample_t *v){
    ++polls;assert(active);*v=(actmon_diag_sample_t){0};
    if(clock_us-start<40000)return ACTMON_DIAG_PENDING;
    active=0;
    if(clock_us-start>60000)return ACTMON_DIAG_INVALID;
    *v=(actmon_diag_sample_t){11,22,33,7};
    return ACTMON_DIAG_OK;
}
int actmon_diag_cancel(void){++cancels;active=0;return cancel_rc;}
static void reset(void){
    assert(!active);clock_us=UINT32_MAX-20000u;tick=0;begins=cancels=polls=0;
    begin_rc=ACTMON_DIAG_PENDING;cancel_rc=ACTMON_DIAG_OK;
}
int main(void){
    struct exo_bench b={0};
    struct exo_bench_receipt r;
    uint32_t src[129],dst[131];
    for(unsigned i=0;i<129;i++)src[i]=i*17u+3u;
    for(unsigned mode=0;mode<=EXO_BENCH_COPY;mode++){
        for(unsigned i=0;i<1000;i++){
            reset();
            for(unsigned j=0;j<131;j++)dst[j]=0xdeadbeef;
            assert(exo_bench_begin(&b,mode,mode==EXO_BENCH_COPY?src:NULL,
                mode==EXO_BENCH_COPY?dst+1:NULL,mode==EXO_BENCH_COPY?129:0,now)==ACTMON_DIAG_PENDING);
            assert(exo_bench_begin(&b,mode,NULL,NULL,0,now)==ACTMON_DIAG_BUSY);
            for(unsigned j=0;j<40;j++){
                clock_us=b.started_us+j*1000;tick=10;
                assert(exo_bench_step(&b,now,&r)==ACTMON_DIAG_PENDING);
                assert(!r.counter.valid_mask&&!polls);
            }
            clock_us=b.started_us+40000;tick=0;
            assert(exo_bench_step(&b,now,&r)==ACTMON_DIAG_OK);
            assert(!active&&!b.running&&begins==1&&polls==1&&!cancels);
            assert(r.counter.valid_mask==7&&r.counter.bpmp==22&&r.elapsed_us==40000&&r.mode==mode);
            assert(r.slices==(mode==EXO_BENCH_IDLE?0:40));
            assert(r.work_us==(mode==EXO_BENCH_IDLE?0:400));
            if(mode==EXO_BENCH_COPY){
                assert(r.copied_bytes==(13u*129u+64u)*4u);
                for(unsigned j=0;j<129;j++)assert(dst[j+1]==src[j]);
                assert(dst[0]==0xdeadbeef&&dst[130]==0xdeadbeef);
            }else assert(!r.copied_bytes);
        }
    }
    for(unsigned mode=EXO_BENCH_IDLE;mode<=EXO_BENCH_COPY;mode++){
        for(uint32_t elapsed=40000;elapsed<=60000;elapsed+=20000){
            reset();
            assert(exo_bench_begin(&b,mode,mode==EXO_BENCH_COPY?src:NULL,
                mode==EXO_BENCH_COPY?dst:NULL,mode==EXO_BENCH_COPY?129:0,now)==ACTMON_DIAG_PENDING);
            clock_us=b.started_us+elapsed;
            int rc=exo_bench_step(&b,now,&r);
            assert(!active&&!b.running&&!r.slices&&!r.copied_bytes);
            if(mode==EXO_BENCH_IDLE)
                assert(rc==ACTMON_DIAG_OK&&r.counter.valid_mask==7&&polls==1&&!cancels);
            else
                assert(rc==ACTMON_DIAG_INVALID&&!r.counter.valid_mask&&!polls&&cancels==1);
        }
    }
    reset();
    assert(exo_bench_begin(&b,EXO_BENCH_COPY,src,src+1,128,now)==ACTMON_DIAG_INVALID);
    assert(exo_bench_begin(&b,EXO_BENCH_COPY,src,dst,0,now)==ACTMON_DIAG_INVALID);
    assert(exo_bench_begin(&b,EXO_BENCH_COPY,src,dst,EXO_BENCH_WORDS_MAX+1,now)==ACTMON_DIAG_INVALID);
    assert(exo_bench_begin(&b,EXO_BENCH_BPMP,src,dst,129,now)==ACTMON_DIAG_INVALID);
    assert(!begins);
    begin_rc=ACTMON_DIAG_BUSY;
    assert(exo_bench_begin(&b,EXO_BENCH_IDLE,NULL,NULL,0,now)==ACTMON_DIAG_BUSY&&!b.running);
    begin_rc=ACTMON_DIAG_PENDING;
    assert(exo_bench_begin(&b,EXO_BENCH_IDLE,NULL,NULL,0,now)==ACTMON_DIAG_PENDING);
    clock_us=b.started_us+60001;
    assert(exo_bench_step(&b,now,&r)==ACTMON_DIAG_INVALID&&!r.counter.valid_mask&&!active);
    assert(cancels==1);
    assert(exo_bench_begin(&b,EXO_BENCH_BPMP,NULL,NULL,0,now)==ACTMON_DIAG_PENDING);
    tick=60001;
    cancel_rc=ACTMON_DIAG_RESTORE_FAILED;
    assert(exo_bench_step(&b,now,&r)==ACTMON_DIAG_RESTORE_FAILED&&!r.counter.valid_mask&&!active);
    assert(cancels==2);
    puts("PASS: 3000 benchmark windows, 120000 pending steps, copy guards, wrap, cancellation and timeout");
    return 0;
}
"""
def main():
    with tempfile.TemporaryDirectory(prefix="actmon-bench-") as tmp:
        d=Path(tmp)
        (d/"soc").mkdir()
        (d/"utils").mkdir()
        for name in ("actmon.h","actmon_bench.h"):
            shutil.copyfile(ROOT/"bdk/soc"/name,d/"soc"/name)
        (d/"utils/types.h").write_text("#include <stdint.h>\ntypedef uint32_t u32;\n")
        (d/"test.c").write_text(TEST)
        subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror",
                        "-pedantic","-fsanitize=undefined","-I",str(d),str(d/"test.c"),
                        "-o",str(d/"test")],check=True)
        subprocess.run([str(d/"test")],check=True)

if __name__=="__main__":
    main()
