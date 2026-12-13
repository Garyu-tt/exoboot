#!/usr/bin/env python3
"""Compile the production ACTMON driver against a synthetic CAR/MMIO model."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FILES = {
    "utils/types.h": r"""
#ifndef TEST_TYPES_H
#define TEST_TYPES_H
#include <stdint.h>
typedef uint32_t u32;
typedef volatile u32 vu32;
#define BIT(n) (UINT32_C(1) << (n))
#endif
""",
    "clock.h": r"""
#include <utils/types.h>
extern u32 car[256];
#define CLK_V_ACTMON 23
#define CLK_RST_CONTROLLER_CLK_OUT_ENB_V 0x360
#define CLK_RST_CONTROLLER_RST_DEVICES_V 0x358
#define CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON 0x3e8
#define CLK_SRC_DIV(d) (((d)-1)*2)
#define CLOCK(off) car[(off)/4]
void clock_enable_actmon(void);
void clock_disable_actmon(void);
""",
    "t210.h": r"""
#include <utils/types.h>
extern u32 mmio[256];
#define ACTMON_BASE ((uintptr_t)mmio)
#define ACTMON(off) mmio[(off)/4]
""",
    "timer.h": r"""
#include <utils/types.h>
u32 get_tmr_us(void);
void usleep(u32 us);
""",
    "test.c": r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "actmon.h"
#include "clock.h"
#include "t210.h"
#include "timer.h"

u32 car[256], mmio[256];
static unsigned enables, disables, sleeps, fault;
static u32 time_us;
#define MASK BIT(CLK_V_ACTMON)
#define GATE CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V)
#define RESET CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_V)
#define SOURCE CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON)
#define COUNT(dev) ACTMON(0x80+0x40*(dev)+0x1c)
#define INTR(dev) ACTMON(0x80+0x40*(dev)+0x24)

void clock_enable_actmon(void)
{
    ++enables;
    assert(!(GATE&MASK) && (RESET&MASK));
    if(fault==3)return;
    memset(mmio,0,sizeof mmio);
    SOURCE=fault==4?0:(6u<<29);
    GATE|=MASK; RESET&=~MASK;
}
void clock_disable_actmon(void)
{
    ++disables;
    if(fault==6)return;
    RESET|=MASK; GATE&=~MASK;
}
u32 get_tmr_us(void){return time_us;}
void usleep(u32 us)
{
    ++sleeps;
    assert(us==40000u);
    assert((GATE&MASK)&&!(RESET&MASK));
    assert(ACTMON(4)==19);
    COUNT(ACTMON_DEV_CPU)=100;
    COUNT(ACTMON_DEV_BPMP)=200;
    COUNT(ACTMON_DEV_MC_ALL)=300;
    if(fault==5)INTR(ACTMON_DEV_BPMP)=BIT(26);
    time_us+=fault==1?39999u:fault==2?60001u:us;
}
static void setup(unsigned gate,unsigned reset,unsigned kind)
{
    GATE=gate?MASK:0;RESET=reset?MASK:0;SOURCE=0x12345678;
    enables=disables=sleeps=0;fault=kind;
    time_us=UINT32_MAX-20000u;
}
static void restored(void)
{
    assert(!(GATE&MASK)&&(RESET&MASK)&&SOURCE==0x12345678);
    assert(enables==1&&disables==1);
}
int main(int argc,char **argv)
{
    actmon_diag_sample_t s;
    (void)argv;
    if(argc>1){
        setup(0,1,0);
        assert(actmon_diag_begin()==ACTMON_DIAG_PENDING);
        SOURCE=0x87654321;
        assert(actmon_diag_poll(&s)==ACTMON_DIAG_RESTORE_FAILED);
        assert(!s.valid_mask&&!disables&&SOURCE==0x87654321);
        assert(actmon_diag_cancel()==ACTMON_DIAG_RESTORE_FAILED);
        assert(actmon_diag_begin()==ACTMON_DIAG_RESTORE_FAILED);
        puts("PASS: foreign clock change quarantines without resetting another owner");
        return 0;
    }
    assert(actmon_diag_capture(NULL)==ACTMON_DIAG_INVALID);
    for(unsigned g=0;g<2;g++)for(unsigned r=0;r<2;r++){
        if(!g&&r)continue;
        setup(g,r,0);
        s=(actmon_diag_sample_t){1,2,3,7};
        assert(actmon_diag_capture(&s)==ACTMON_DIAG_BUSY);
        assert(!enables&&!disables&&!s.valid_mask&&SOURCE==0x12345678);
    }
    for(unsigned i=0;i<1000;i++){
        setup(0,1,0);
        assert(actmon_diag_capture(&s)==ACTMON_DIAG_OK);
        assert(s.valid_mask==7&&s.cpu==100&&s.bpmp==200&&s.mc==300);
        restored();
        assert(sleeps==1);
    }
    for(unsigned kind=1;kind<=4;kind++){
        setup(0,1,kind);
        assert(actmon_diag_capture(&s)==ACTMON_DIAG_INVALID);
        assert(!s.valid_mask&&!s.cpu&&!s.bpmp&&!s.mc);
        restored();
        assert(sleeps==(kind<=2));
    }
    setup(0,1,5);
    assert(actmon_diag_capture(&s)==ACTMON_DIAG_OK);
    assert(s.valid_mask==(ACTMON_DIAG_CPU|ACTMON_DIAG_MC)&&s.bpmp==0);
    restored();
    /* Cooperative windows cross timer wrap and never sleep during polling. */
    for(unsigned i=0;i<1000;i++){
        setup(0,1,0);
        assert(actmon_diag_begin()==ACTMON_DIAG_PENDING);
        assert(actmon_diag_begin()==ACTMON_DIAG_BUSY);
        u32 hidden=0xdeadbeef;
        assert(!actmon_read_existing_count(ACTMON_DEV_CPU,&hidden)&&hidden==0xdeadbeef);
        for(unsigned step=0;step<40;step++){
            assert(actmon_diag_poll(&s)==ACTMON_DIAG_PENDING);
            assert(!s.valid_mask&&!sleeps&&!disables);
            time_us+=1000;
        }
        COUNT(ACTMON_DEV_CPU)=123;
        COUNT(ACTMON_DEV_BPMP)=456;
        COUNT(ACTMON_DEV_MC_ALL)=789;
        assert(actmon_diag_poll(&s)==ACTMON_DIAG_OK);
        assert(s.valid_mask==7&&s.cpu==123&&s.bpmp==456&&s.mc==789);
        restored();
        assert(!sleeps);
        assert(actmon_diag_poll(&s)==ACTMON_DIAG_INVALID&&!s.valid_mask);
        assert(actmon_diag_cancel()==ACTMON_DIAG_OK&&disables==1);
    }
    setup(0,1,0);
    assert(actmon_diag_begin()==ACTMON_DIAG_PENDING);
    assert(actmon_diag_cancel()==ACTMON_DIAG_OK);
    restored();
    assert(!sleeps);
    setup(0,1,0);
    assert(actmon_diag_begin()==ACTMON_DIAG_PENDING);
    time_us+=60001u;
    assert(actmon_diag_poll(&s)==ACTMON_DIAG_INVALID&&!s.valid_mask);
    restored();
    setup(0,1,0);
    assert(actmon_diag_begin()==ACTMON_DIAG_PENDING);
    time_us+=60000u;
    assert(actmon_diag_poll(&s)==ACTMON_DIAG_OK);
    restored();
    setup(0,1,6);
    assert(actmon_diag_capture(&s)==ACTMON_DIAG_RESTORE_FAILED);
    assert(!s.valid_mask&&enables==1&&disables==1);
    u32 count=0xdeadbeef;
    assert(!actmon_read_existing_count(ACTMON_DEV_CPU,&count)&&count==0xdeadbeef);
    setup(0,1,0);
    assert(actmon_diag_capture(&s)==ACTMON_DIAG_RESTORE_FAILED);
    assert(!enables&&!disables&&!sleeps);
    puts("PASS: 1000 synchronous captures, 1000 cooperative captures, 40000 pending polls, cancel, deadline, wrap and quarantine");
    return 0;
}
""",
}

def main():
    with tempfile.TemporaryDirectory(prefix="actmon-diag-") as tmp:
        d = Path(tmp)
        for name in ("actmon.c", "actmon.h"):
            shutil.copyfile(ROOT / "bdk/soc" / name, d / name)
        for name, content in FILES.items():
            dest = d / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_text(content)
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                        "-Werror", "-pedantic", "-fsanitize=undefined", "-I", str(d),
                        str(d / "actmon.c"), str(d / "test.c"), "-o", str(d / "test")],
                       check=True)
        subprocess.run([str(d / "test")], check=True)
        subprocess.run([str(d / "test"), "lost"], check=True)

if __name__ == "__main__":
    main()
