#!/usr/bin/env python3
"""Test actual storage shutdown entry with synthetic controller callbacks."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent.parent
source = (root / "bdk/storage/sdmmc.c").read_text()
policy = (root / "bdk/storage/sdmmc_end_policy.h").read_text()
helper = source[source.index("static int _sdmmc_management_allowed("):source.index("int sdmmc_storage_vendor_cmd(")]
end = source[source.index("static int _sdmmc_end_quiesced("):source.index("static int _sdmmc_storage_handle_io_error(")]
for name in ("sdmmc_storage_vendor_cmd", "sdmmc_storage_gen_cmd", "sdmmc_storage_vendor_sandisk_report"):
    body = source.split("int " + name + "(", 1)[1].split("{", 1)[1]
    assert body.lstrip().startswith("if (!_sdmmc_management_allowed(storage)")
diagnostics = [
    "sd_storage_get_ext_reg", "sd_storage_get_scr", "sd_storage_get_ssr",
    "sd_storage_get_fmodes", "sd_storage_get_ddr200_support",
    "sd_storage_parse_perf_enhance", "sd_storage_get_ext_regs",
    "mmc_storage_get_ext_csd", "sdmmc_storage_set_mmc_partition",
]
for name in diagnostics:
    body = source.split(("bool " if name=="sd_storage_get_ddr200_support" else "void " if name=="sd_storage_get_ext_regs" else "int ") + name + "(", 1)[1].split("{", 1)[1]
    assert body.lstrip().startswith("if (!_sdmmc_management_allowed(storage)"), name
body = source.split("int sdmmc_storage_init_sd(", 1)[1].split("{", 1)[1]
assert body.lstrip().startswith("if (!storage || !sdmmc || sd_guard_active())")
preamble = r"""
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
typedef struct { int id, quiesced; } controller;
typedef struct { controller *sdmmc; int initialized; } sdmmc_storage_t;
#define SDMMC_1 1
#define FF_SD_MOUNT_FENCE 1
#define DPRINTF(...) ((void)0)
static int guard, fail, idle_calls, end_calls;
static int sd_guard_active(void){return guard;}
static int sdmmc_storage_is_quiesced(const sdmmc_storage_t *s)
{return s && !s->initialized && (!s->sdmmc || s->sdmmc->quiesced);}
static int _sdmmc_storage_go_idle_state(sdmmc_storage_t *s)
{assert(s&&s->sdmmc);idle_calls++;return fail;}
static void sdmmc_end(controller *c){assert(c);end_calls++;c->quiesced=1;}
"""
test = r"""
int main(void)
{
    unsigned cases=0;
    controller sd={1,0},mmc={4,0};
    for(guard=0;guard<2;guard++)
    for(fail=0;fail<2;fail++)
    for(unsigned device=0;device<4;device++){
        sd.quiesced=mmc.quiesced=0;
        sdmmc_storage_t obj={device==0?&sd:device==1?&mmc:NULL,1};
        sdmmc_storage_t *s=device==3?NULL:&obj;
        int allowed=device<2&&!(guard&&device==0);
        idle_calls=end_calls=0;
        assert(_sdmmc_management_allowed(s)==allowed);
        assert(sdmmc_storage_end(s)==(!allowed||fail));
        assert(idle_calls==allowed&&end_calls==(allowed&&!fail));
        assert(obj.initialized==!(allowed&&!fail));cases++;
    }
    sdmmc_storage_t stopped={&sd,0};
    sd.quiesced=1;guard=1;fail=1;idle_calls=end_calls=0;
    assert(sdmmc_storage_end(&stopped)==0);
    assert(!idle_calls&&!end_calls);cases++;
    printf("SD management admission: %u cases PASS\n",cases);
}
"""
with tempfile.TemporaryDirectory() as directory:
    src = Path(directory) / "test.c"
    exe = Path(directory) / "test"
    src.write_text(preamble + policy + helper + end + test)
    subprocess.run(shlex.split(os.environ.get("CC", "cc")) +
                   ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"] +
                   shlex.split(os.environ.get("EXTRA_CFLAGS", "")) +
                   [str(src), "-o", str(exe)], check=True)
    subprocess.run(shlex.split(os.environ.get("RUNNER", "")) + [str(exe)], check=True)
