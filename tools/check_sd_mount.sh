#!/bin/sh
set -eu
input_flags=
input_libs=
case $# in
    0) ;;
    2) input_flags="-DTEST_LD16_INPUTS -DEXO_LD16_SD_INPUTS -DEXO_LD16_RAM_GUARD -DEXO_LD16_WINDOW -DEXO_LD16_HOLD -DEXO_LD16_RETAIN -DEXO_LD16_FENCE"; input_libs=-lcrypto ;;
    *) echo "Usage: $0 [KERNEL INITRAMFS]" >&2; exit 2 ;;
esac
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/utils"
sed -e 's/typedef long LONG;/typedef int LONG;/' -e 's/typedef unsigned long DWORD;/typedef unsigned int DWORD;/' "$root/bdk/utils/types.h" > "$tmp/utils/types.h"
${CC:-cc} -std=gnu11 -O2 -g -ffunction-sections -fdata-sections \
    -I"$root/tests/sd_mount_mock" -I"$tmp" -I"$root/bdk" \
    -DFFCFG_INC='"../nyx/nyx_gui/libs/fatfs/ffconf.h"' -DGFX_INC='"gfx_utils.h"' ${EXTRA_CFLAGS:-} $input_flags \
    "$root/tests/exoboot_sd_mount.c" "$root/bdk/storage/sd.c" "$root/bdk/storage/ramdisk.c" \
    "$root/nyx/nyx_gui/libs/fatfs/diskio.c" "$root/bdk/libs/fatfs/ff.c" \
    "$root/bdk/libs/fatfs/ffunicode.c" -Wl,--gc-sections $input_libs -o "$tmp/test"
${RUNNER:-} "$tmp/test"
for mode in 1 2 3 4 5 6 7 8; do
    ${RUNNER:-} "$tmp/test" "$mode"
done
if [ "$#" -eq 2 ]; then
    for mode in verified missing size hash start update end oneshot stale dirty fsinfo sync retire ram-replaced hold-busy hold-short retain-kernel retain-initrd retain-full retain-provider fence-busy fence-lost; do
        ${RUNNER:-} "$tmp/test" "$mode" "$1" "$2"
    done
fi
