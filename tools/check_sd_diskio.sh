#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/utils"
sed -e 's/typedef long LONG;/typedef int LONG;/' -e 's/typedef unsigned long DWORD;/typedef unsigned int DWORD;/' "$root/bdk/utils/types.h" > "$tmp/utils/types.h"
${CC:-cc} -std=gnu11 -O2 -Wall -Wextra -Werror ${EXTRA_CFLAGS:-} \
    -I"$root/tests/diskio_mock" -I"$tmp" -I"$root/bdk" \
    "$root/tests/exoboot_sd_diskio.c" "$root/nyx/nyx_gui/libs/fatfs/diskio.c" -o "$tmp/test"
${RUNNER:-} "$tmp/test"
