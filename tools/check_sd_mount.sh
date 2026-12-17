#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/utils"
sed -e 's/typedef long LONG;/typedef int LONG;/' -e 's/typedef unsigned long DWORD;/typedef unsigned int DWORD;/' "$root/bdk/utils/types.h" > "$tmp/utils/types.h"
${CC:-cc} -std=gnu11 -O2 -g -ffunction-sections -fdata-sections \
    -I"$root/tests/sd_mount_mock" -I"$tmp" -I"$root/bdk" \
    -DFFCFG_INC='"../nyx/nyx_gui/libs/fatfs/ffconf.h"' -DGFX_INC='"gfx_utils.h"' ${EXTRA_CFLAGS:-} \
    "$root/tests/exoboot_sd_mount.c" "$root/bdk/storage/sd.c" \
    "$root/nyx/nyx_gui/libs/fatfs/diskio.c" "$root/bdk/libs/fatfs/ff.c" \
    "$root/bdk/libs/fatfs/ffunicode.c" -Wl,--gc-sections -o "$tmp/test"
${RUNNER:-} "$tmp/test"
for mode in 1 2 3 4 5 6 7 8; do
    ${RUNNER:-} "$tmp/test" "$mode"
done
