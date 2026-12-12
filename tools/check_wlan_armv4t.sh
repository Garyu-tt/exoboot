#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Target dependency audit and optional user-mode QEMU test ELFs only.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
archive=$(realpath "${1:?Provide pinned wpa_supplicant 2.11 archive}")
test "$(sha256sum "$archive" | cut -d ' ' -f1)" = 912ea06f74e30a8e36fbb68064d6cdff218d8d591db0fc5d75dee6c81ac7fc0a
elf=
lab=
station=
if [ -n "${4:-}" ]; then station=$(realpath -m "$4"); fi
if [ -n "${3:-}" ]; then lab=$(realpath -m "$3"); fi
if [ -n "${2:-}" ]; then elf=$(realpath -m "$2"); fi
lab_defs=
if [ -n "$lab" ] || [ -n "$station" ]; then lab_defs="-DCONFIG_NO_RANDOM_POOL -DEXO_WPA_ARENA"; fi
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
        -DCONFIG_NO_STDOUT_DEBUG -DCONFIG_NO_WPA_MSG -DCONFIG_CRYPTO_INTERNAL $lab_defs \
        -include compat.h -I"$root/exoboot/core" -I"$src" -I"$src/utils" \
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
        -ffunction-sections -fdata-sections -include compat.h -I"$root/exoboot/core" -I"$src" -I"$src/utils" \
        -c "$root/tests/exoboot_wlan_armv4t.c" -o vector.o
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -c "$root/tests/exoboot_wlan_armv4t_start.S" -o start.o
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -nostartfiles --specs=nosys.specs \
        -Wl,--gc-sections,-e,_start,-Ttext=0x10000 start.o vector.o core.o -o "$elf"
    "${READELF:-arm-none-eabi-readelf}" -A "$elf"
    printf 'ARMv4T public-vector ELF built (run separately under qemu-arm)\n'
fi

if [ -n "$lab" ]; then
    for f in ap/wpa_auth.c ap/wpa_auth_ie.c ap/pmksa_cache_auth.c crypto/aes-wrap.c; do
        "${CC:-arm-none-eabi-gcc}" -march=armv4t -mtune=arm7tdmi -Os -std=gnu11 \
            -ffreestanding -ffunction-sections -fdata-sections \
            -DCONFIG_NO_STDOUT_DEBUG -DCONFIG_NO_WPA_MSG -DCONFIG_CRYPTO_INTERNAL \
            -DEXO_ARM_LAB -DEXO_WPA_ARENA -DCONFIG_NO_RANDOM_POOL -DCONFIG_NO_RADIUS -DCONFIG_NO_VLAN \
            -include compat.h -I"$root/exoboot/core" -I"$src" -I"$src/utils" -c "$src/$f" -o "lab-$(basename "$f" .c).o"
    done
    for f in tests/exoboot_wlan_arm_lab.c tests/exoboot_wlan_handshake.c bdk/net/meapi_wlan.c bdk/net/meapi_fullmac.c exoboot/core/wlan_supplicant_time.c exoboot/core/wlan_supplicant_memory.c exoboot/core/wlan_supplicant_runtime.c exoboot/core/wlan_station.c exoboot/core/wlan_diag_format.c exoboot/core/wlan_owner.c exoboot/core/wlan_eapol.c; do
        "${CC:-arm-none-eabi-gcc}" -march=armv4t -mtune=arm7tdmi -Os -std=gnu11 \
            -ffreestanding -ffunction-sections -fdata-sections \
            -DEXO_ARM_LAB -DEXO_WPA_ARENA -DCONFIG_NO_STDOUT_DEBUG -DCONFIG_NO_WPA_MSG \
            -DCONFIG_NO_RANDOM_POOL -DCONFIG_NO_RADIUS -DCONFIG_NO_VLAN \
            -include compat.h -I"$root/exoboot/core" -I"$src" -I"$src/utils" -c "$root/$f" -o "lab-$(basename "$f" .c).o"
    done
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -c "$root/tests/exoboot_wlan_arm_lab_start.S" -o lab-start.o
    "${CC:-arm-none-eabi-gcc}" -march=armv4t -nostartfiles --specs=nosys.specs \
        -Wl,--gc-sections,-e,_start,-Ttext=0x10000 lab-*.o core.o -o "$lab"
    "${READELF:-arm-none-eabi-readelf}" -A "$lab"
    printf 'ARMv4T handshake laboratory ELF built\n'
fi

if [ -n "$station" ]; then
    for f in wlan_station wlan_supplicant_time wlan_supplicant_memory wlan_supplicant_runtime wlan_diag_format wlan_owner wlan_eapol; do
        "${CC:-arm-none-eabi-gcc}" -march=armv4t -mtune=arm7tdmi -Os -std=gnu11 \
            -ffreestanding -ffunction-sections -fdata-sections \
            -DEXO_WPA_ARENA -DCONFIG_NO_RANDOM_POOL -DCONFIG_NO_STDOUT_DEBUG -DCONFIG_NO_WPA_MSG \
            -include compat.h -I"$root/exoboot/core" -I"$src" -I"$src/utils" \
            -c "$root/exoboot/core/$f.c" -o "station-$f.o"
    done
    "${LD:-arm-none-eabi-ld}" -r --gc-sections \
        -u we_encode -u we_decode -u wo_begin -u wo_poll -u wo_end -u wo_ready -u wo_status -u wo_peak \
        -u wst_open -u wst_close -u wsr_begin -u wsr_end -u wsr_poll -u wso_wall_set -u os_get_time \
        -u wpa_sm_set_pmk -u wpa_sm_notify_assoc -u wpa_sm_rx_eapol \
        -o "$station" core.o station-*.o
    "${SIZE:-arm-none-eabi-size}" "$station"
    "${NM:-arm-none-eabi-nm}" -u "$station"
    "${READELF:-arm-none-eabi-readelf}" -A "$station" >station-attributes.txt
    grep -q 'Tag_CPU_arch: v4T' station-attributes.txt
    "${NM:-arm-none-eabi-nm}" "$station" >station-symbols.txt
    if grep -Eq '[[:space:]](wpa_auth_.*|exo_lab_.*|_start|main)$' station-symbols.txt; then
        echo 'Unexpected laboratory/authenticator symbol in station object' >&2
        exit 1
    fi
    printf 'Station-only relocatable link PASS; not a firmware image\n'
fi
