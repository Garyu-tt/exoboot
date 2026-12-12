#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Source tree is supplied explicitly; no downloads or hardware access.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
src=$(CDPATH= cd -- "${1:?Provide pinned Mbed TLS source tree}" && pwd)
expected=82e69999f91126589a28b70dd75b69fbcabe2711
test "$(git -C "$src" rev-parse HEAD)" = "$expected"
test -z "$(git -C "$src" status --porcelain --untracked-files=no)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT HUP INT TERM
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -pedantic ${EXTRA_CFLAGS:-} \
    -DMBEDTLS_CONFIG_FILE='"ipmi_mbedtls_config.h"' -DIV_MBEDTLS \
    -I"$root/exoboot/core" -I"$src/include" -I"$src/library" \
    "$root/tests/exoboot_ipmi_verifier.c" "$root/exoboot/core/ipmi_mbedtls_memory.c" "$src/library/pkcs5.c" \
    "$src/library/md.c" "$src/library/sha256.c" \
    "$src/library/platform_util.c" "$src/library/constant_time.c" \
    -o "$out/verifier"
${RUNNER:-} "$out/verifier"
