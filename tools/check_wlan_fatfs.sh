#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/utils"
# BDK targets ILP32; preserve 32-bit FatFs LONG/DWORD on LP64 hosts.
sed -e 's/typedef long LONG;/typedef int LONG;/' -e 's/typedef unsigned long DWORD;/typedef unsigned int DWORD;/' \
    "$root/bdk/utils/types.h" > "$tmp/utils/types.h"
printf '%s\n' 'void gfx_printf(const char *, ...);' > "$tmp/host_gfx.h"
${CC:-cc} -std=gnu11 -O2 -g -ffunction-sections -fdata-sections \
    -I"$tmp" -I"$root/bdk" -DFFCFG_INC='"../nyx/nyx_gui/libs/fatfs/ffconf.h"' \
    -DGFX_INC='"host_gfx.h"' ${EXTRA_CFLAGS:-} \
    "$root/tests/exoboot_wlan_fatfs.c" "$root/bdk/libs/fatfs/ff.c" \
    "$root/bdk/libs/fatfs/ffunicode.c" -Wl,--gc-sections -o "$tmp/test"
${RUNNER:-} "$tmp/test"
for mode in 1 2 3 4; do
    ${RUNNER:-} "$tmp/test" "$mode"
done
