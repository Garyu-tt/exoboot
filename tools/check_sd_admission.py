#!/usr/bin/env python3
"""Exercise exact driver entry functions with synthetic lower-layer callbacks."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent.parent
source = (root / "bdk/storage/sdmmc.c").read_text()
start = source.index("static int _sdmmc_storage_admitted(")
end = source.index("/*\n* MMC specific functions.", start)
fragment = source[start:end]
preamble = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32;
typedef uint8_t u8;
typedef struct {int id;} controller;
typedef struct {controller *sdmmc;int initialized;} sdmmc_storage_t;
#define SDMMC_1 1
#define SDMMC_DAT_BLOCKSIZE 512
#define SDMMC_ADMA_ADDR_ALIGN 1
#define SDMMC_ALT_DMA_BUF_SZ 512
#define SDMMC_ALT_DMA_BUFFER bounce
#define FF_SD_MOUNT_FENCE 1
#define EXO_STORAGE_PROFILE 1
static unsigned guard, calls, policy;
static u8 bounce[512];
static controller sd={1}, emmc={4};
static sdmmc_storage_t sd_storage={&sd,1};
static int sd_guard_active(void){return guard;}
static int exo_profile_write_allowed(unsigned p,int is_sd)
{(void)p;(void)is_sd;return policy;}
static int mc_client_has_access(void *p){return p!=NULL;}
static int _sdmmc_storage_readwrite(sdmmc_storage_t *s,u32 a,u32 n,void *p,u32 w)
{(void)s;(void)a;(void)n;(void)p;(void)w;calls++;return 0;}
'''
test = r'''
int main(void)
{
    unsigned cases=0;
    u8 buf[512];
    sdmmc_storage_t other={&sd,1}, mmc={&emmc,1};
    for(guard=0;guard<2;guard++)
    for(policy=0;policy<2;policy++)
    for(unsigned write=0;write<2;write++)
    for(unsigned origin=0;origin<2;origin++)
    for(unsigned device=0;device<5;device++)
    for(unsigned valid=0;valid<2;valid++){
        sdmmc_storage_t *s=device==0?&sd_storage:device==1?&other:
          device==2?&mmc:device==3?NULL:&(sdmmc_storage_t){0};
        if(origin&&device!=0)continue;
        if(s)s->initialized=valid;
        unsigned before=calls;
        int ok=s&&s->sdmmc&&valid&&(!write||policy)&&
            (!guard||device==2||(device==0&&origin));
        int rc=origin?(write?sdmmc_storage_fat_write(0,1,buf):
                              sdmmc_storage_fat_read(0,1,buf)):
                      (write?sdmmc_storage_write(s,0,1,buf):
                              sdmmc_storage_read(s,0,1,buf));
        assert(rc==!ok&&calls==before+(unsigned)ok);cases++;
    }
    sd_storage.initialized=1;
    unsigned before=calls;
    assert(sdmmc_storage_fat_read(0,1,NULL));
    assert(sdmmc_storage_fat_write(0,0,buf));
    assert(calls==before);cases++;
    printf("SD driver admission: %u cases PASS\n",cases);
}
'''
# Replace only target-specific pointer-width cast for the host harness.
fragment = fragment.replace("(u32)buf", "(uintptr_t)buf")
with tempfile.TemporaryDirectory() as directory:
    src = Path(directory) / "test.c"
    exe = Path(directory) / "test"
    src.write_text(preamble + fragment + test)
    subprocess.run(shlex.split(os.environ.get("CC", "cc")) +
                   ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"] +
                   shlex.split(os.environ.get("EXTRA_CFLAGS", "")) +
                   [str(src), "-o", str(exe)], check=True)
    subprocess.run(shlex.split(os.environ.get("RUNNER", "")) + [str(exe)], check=True)
