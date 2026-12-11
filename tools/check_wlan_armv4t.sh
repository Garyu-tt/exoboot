#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Compile-only target dependency audit; no runtime image or device operations.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
archive=$(realpath "${1:?Provide pinned wpa_supplicant 2.11 archive}")
test "$(sha256sum "$archive" | cut -d ' ' -f1)" = 912ea06f74e30a8e36fbb68064d6cdff218d8d591db0fc5d75dee6c81ac7fc0a
elf=
if [ -n "${2:-}" ]; then elf=$(realpath -m "$2"); fi
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT HUP INT TERM
tar -xzf "$archive" -C "$out"
cd "$out"
src=wpa_supplicant-2.11/src
cp "$root/exoboot/core/wlan_armv4t_compat.h" compat.h
for f in rsn_supp/wpa.c rsn_supp/wpa_ie.c rsn_supp/pmksa_cache.c \
    common/wpa_common.c common/ieee802_11_common.c \
    crypto/sha1.c crypto/sha1-internal.c crypto/sha1-pbkdf2.c crypto/sha1-prf.c \
    crypto/sha256.c crypto/sha256-internal.c crypto/sha256-prf.c \
    crypto/md5.c crypto/md5-internal.c crypto/rc4.c \
    crypto/aes-internal.c crypto/aes-internal-enc.c crypto/aes-internal-dec.c \
    crypto/aes-unwrap.c crypto/aes-omac1.c utils/wpabuf.c utils/common.c; do
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -mtune=arm7tdmi -Os -std=gnu11 \
        -ffreestanding -ffunction-sections -fdata-sections \
        -DCONFIG_NO_STDOUT_DEBUG -DCONFIG_NO_WPA_MSG -DCONFIG_CRYPTO_INTERNAL \
        -include compat.h -I"$src" -I"$src/utils" \
        -c "$src/$f" -o "$(basename "$f" .c).o"
done
"${LD:-arm-none-eabi-ld}" -r -o core.o ./*.o
"${READELF:-arm-none-eabi-readelf}" -A core.o | tee attributes.txt
grep -q 'Tag_CPU_arch: v4T' attributes.txt
"${SIZE:-arm-none-eabi-size}" core.o
"${NM:-arm-none-eabi-nm}" -u core.o | tee unresolved.txt
printf 'ARMv4T compile and relocatable link PASS; unresolved platform symbols remain\n'

if [ -n "$elf" ]; then
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -mtune=arm7tdmi -Os -ffreestanding \
        -ffunction-sections -fdata-sections -include compat.h -I"$src" -I"$src/utils" \
        -c "$root/tests/exoboot_wlan_armv4t.c" -o vector.o
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -c "$root/tests/exoboot_wlan_armv4t_start.S" -o start.o
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -nostartfiles --specs=nosys.specs \
        -Wl,--gc-sections,-e,_start,-Ttext=0x10000 start.o vector.o core.o -o "$elf"
    "${READELF:-arm-none-eabi-readelf}" -A "$elf"
    printf 'ARMv4T public-vector ELF built (run separately under qemu-arm)\n'
fi
