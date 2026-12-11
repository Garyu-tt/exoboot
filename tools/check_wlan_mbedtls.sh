#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
src=$(CDPATH= cd -- "${1:?Provide pinned Mbed TLS source tree}" && pwd)
test "$(git -C "$src" rev-parse HEAD)" = 82e69999f91126589a28b70dd75b69fbcabe2711
test -z "$(git -C "$src" status --porcelain --untracked-files=no)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT HUP INT TERM
for test in exoboot_wlan_credential_record exoboot_wlan_lifecycle; do
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -pedantic ${EXTRA_CFLAGS:-} \
    -DMBEDTLS_CONFIG_FILE='"wlan_mbedtls_config.h"' -DWC_MBEDTLS \
    -I"$root/exoboot/core" -I"$src/include" -I"$src/library" \
    "$root/tests/$test.c" "$src/library/aes.c" \
    "$src/library/gcm.c" "$src/library/block_cipher.c" \
    "$src/library/platform_util.c" "$src/library/constant_time.c" \
    -o "$out/wlan"
${RUNNER:-} "$out/wlan"
done
