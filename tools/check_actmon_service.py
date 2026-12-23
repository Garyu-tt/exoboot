#!/usr/bin/env python3
"""Host regression for the production cooperative ACTMON service."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TEST = r"""
#include <assert.h>
#include <stdio.h>
#include "actmon_service.h"

static unsigned begins,polls,cancels,reads;
static int begin_rc=ACTMON_DIAG_PENDING,poll_rc=ACTMON_DIAG_PENDING,cancel_rc=ACTMON_DIAG_OK;
static unsigned valid=7;
int actmon_diag_begin(void){++begins;return begin_rc;}
int actmon_diag_poll(actmon_diag_sample_t *v)
{
    ++polls;*v=(actmon_diag_sample_t){10,20,30,valid};
    return poll_rc;
}
int actmon_diag_cancel(void){++cancels;return cancel_rc;}
int actmon_read_existing_count(actmon_dev_t dev,u32 *value)
{
    ++reads;
    *value=(u32)dev;
    return dev==ACTMON_DEV_BPMP;
}
int main(void)
{
    struct exo_actmon_service s={0};
    struct exo_tm_registry r={0};
    uint32_t now=UINT32_MAX-3000;
    exo_actmon_step(&s,&r,now,0);
    assert(!begins&&!r.generation);
    for(unsigned i=0;i<1000;i++){
        unsigned base=begins;
        poll_rc=ACTMON_DIAG_PENDING;
        exo_actmon_step(&s,&r,now,1);
        assert(s.pending&&begins==base+1);
        uint32_t gen=r.generation;
        for(unsigned j=0;j<40;j++){
            exo_actmon_step(&s,&r,now+j,1);
            assert(s.pending&&r.generation==gen);
        }
        poll_rc=ACTMON_DIAG_OK;
        exo_actmon_step(&s,&r,now+40,1);
        assert(!s.pending&&r.generation==gen+3);
        assert(exo_tm_latest(&r,EXO_TM_ACTMON_CPU_COUNT).value==10);
        assert(exo_tm_latest(&r,EXO_TM_ACTMON_BPMP_COUNT).value==20);
        assert(exo_tm_latest(&r,EXO_TM_ACTMON_MC_COUNT).value==30);
        exo_actmon_step(&s,&r,now+5039,1);
        assert(begins==base+1);
        now+=5040;
    }
    assert(begins==1000&&polls==41000&&!reads&&!cancels);
    exo_actmon_step(&s,&r,now,1);
    assert(s.pending);
    exo_actmon_step(&s,&r,now+1,0);
    assert(!s.pending&&cancels==1&&s.interval_ms==30000);
    assert(exo_tm_latest(&r,EXO_TM_ACTMON_CPU_COUNT).state==EXO_TM_FAILED);
    exo_actmon_step(&s,&r,now+30000,1);
    assert(begins==1001);
    now+=30001;
    begin_rc=ACTMON_DIAG_BUSY;
    exo_actmon_step(&s,&r,now,1);
    assert(!s.pending&&reads==3&&s.interval_ms==5000);
    assert(exo_tm_latest(&r,EXO_TM_ACTMON_BPMP_COUNT).state==EXO_TM_VALID);
    assert(exo_tm_latest(&r,EXO_TM_ACTMON_MC_COUNT).state==EXO_TM_FAILED);
    now+=5000;
    begin_rc=ACTMON_DIAG_PENDING;
    exo_actmon_step(&s,&r,now,1);
    poll_rc=ACTMON_DIAG_INVALID;
    exo_actmon_step(&s,&r,now+61,1);
    assert(!s.pending&&s.interval_ms==30000);
    assert(exo_tm_latest(&r,EXO_TM_ACTMON_CPU_COUNT).state==EXO_TM_FAILED);
    now+=30061;
    exo_actmon_step(&s,&r,now,1);
    poll_rc=ACTMON_DIAG_OK;valid=ACTMON_DIAG_MC;
    exo_actmon_step(&s,&r,now+40,1);
    assert(exo_tm_latest(&r,EXO_TM_ACTMON_CPU_COUNT).state==EXO_TM_FAILED);
    assert(exo_tm_latest(&r,EXO_TM_ACTMON_MC_COUNT).value==30);
    now+=5040;
    exo_actmon_step(&s,&r,now,1);
    cancel_rc=ACTMON_DIAG_RESTORE_FAILED;
    exo_actmon_step(&s,&r,now+1,0);
    assert(s.quarantined&&!s.pending);
    unsigned before=begins;
    exo_actmon_step(&s,&r,now+30001,1);
    assert(begins==before);
    puts("PASS: 1000 captures, 40000 pending polls, wrap, backoff, passive fallback, partial results and quarantine");
    return 0;
}
"""

def main():
    with tempfile.TemporaryDirectory(prefix="actmon-service-") as tmp:
        d=Path(tmp)
        (d/"soc").mkdir()
        (d/"utils").mkdir()
        shutil.copyfile(ROOT/"bdk/soc/actmon.h",d/"soc/actmon.h")
        (d/"utils/types.h").write_text("#include <stdint.h>\ntypedef uint32_t u32;\n")
        for name in ("actmon_service.h","telemetry_registry.h"):
            shutil.copyfile(ROOT/"nyx/nyx_gui/frontend/widgets"/name,d/name)
        (d/"test.c").write_text(TEST)
        subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror",
                        "-pedantic","-fsanitize=undefined","-I",str(d),str(d/"test.c"),
                        "-o",str(d/"test")],check=True)
        subprocess.run([str(d/"test")],check=True)

if __name__=="__main__":
    main()
