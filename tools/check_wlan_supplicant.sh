#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Local host-only build of pinned, unmodified upstream source.
# Does not start wpa_supplicant, access radio devices or create interfaces.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
archive=$(realpath "${1:?Provide pinned wpa_supplicant 2.11 release archive}")
mbed=$(CDPATH= cd -- "${2:?Provide pinned Mbed TLS source tree}" && pwd)
test "$(sha256sum "$archive" | cut -d ' ' -f1)" = 912ea06f74e30a8e36fbb68064d6cdff218d8d591db0fc5d75dee6c81ac7fc0a
test "$(git -C "$mbed" rev-parse HEAD)" = 82e69999f91126589a28b70dd75b69fbcabe2711
test -z "$(git -C "$mbed" status --porcelain --untracked-files=no)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT HUP INT TERM
tar -xzf "$archive" -C "$out"
src="$out/wpa_supplicant-2.11"
cat > "$src/wpa_supplicant/.config" <<'CONFIG'
CONFIG_DRIVER_NONE=y
CONFIG_L2_PACKET=none
CONFIG_CTRL_IFACE=y
CONFIG_SAE=y
CONFIG_TLS=openssl
CONFIG_HS20=y
CONFIG_EAP_MSCHAPV2=y
CONFIG_EAP_SIM=y
CONFIG_MODULE_TESTS=y
CONFIG_EXT_PASSWORD_TEST=y
CONFIG_IPV6=y
CONFIG_AP=y
NEED_AP_MLME=y
CONFIG
make -C "$src/wpa_supplicant" -j"${JOBS:-4}" wpa_supplicant wpa_passphrase >"$out/build.log" 2>&1 || { tail -40 "$out/build.log"; exit 1; }
"$src/wpa_supplicant/wpa_supplicant" -v
# Link the exact objects built by upstream, replacing only executable entry points.
# mktemp and upstream filenames have no whitespace.
cc -O2 -I"$src/src" -I"$src/src/utils" -DCONFIG_SAE \
    -DMBEDTLS_CONFIG_FILE='"wlan_mbedtls_config.h"' \
    -I"$root/exoboot/core" -I"$mbed/include" -I"$mbed/library" \
    "$root/tests/exoboot_wlan_supplicant.c" \
    "$mbed/library/aes.c" "$mbed/library/gcm.c" "$mbed/library/block_cipher.c" \
    "$mbed/library/platform_util.c" "$mbed/library/constant_time.c" \
    $(find "$src/build/wpa_supplicant" -name '*.o' ! -name main.o ! -name wpa_passphrase.o) \
    -lssl -lcrypto -o "$out/test"
"$out/test"
# Exercise both original WPA state machines using an in-memory queue only.
cc -O2 -I"$src/src" -I"$src/src/utils" -DCONFIG_SAE \
    "$root/tests/exoboot_wlan_handshake.c" "$root/exoboot/core/wlan_station.c" "$root/exoboot/core/wlan_eapol.c" "$root/bdk/net/meapi_wlan.c" "$root/bdk/net/meapi_fullmac.c" \
    $(find "$src/build/wpa_supplicant" -name '*.o' ! -name main.o ! -name wpa_passphrase.o) \
    -lssl -lcrypto -o "$out/handshake"
"$out/handshake"

# Independently verify the portable scope using the same pinned headers.
cc -std=gnu11 -O2 -Wall -Wextra -Werror \
    -isystem "$src/src" -isystem "$src/src/utils" \
    "$root/tests/exoboot_wlan_scope.c" \
    "$root/exoboot/core/wlan_supplicant_runtime.c" \
    "$root/exoboot/core/wlan_supplicant_time.c" \
    "$root/exoboot/core/wlan_supplicant_memory.c" -o "$out/scope"
for mode in 0 1 2 3 4 5 6 7; do "$out/scope" "$mode"; done

cc -std=gnu11 -O2 -Wall -Wextra -Werror \
    -isystem "$src/src" -isystem "$src/src/utils" \
    "$root/tests/exoboot_wlan_owner.c" "$root/exoboot/core/wlan_owner.c" \
    "$root/exoboot/core/wlan_supplicant_runtime.c" \
    "$root/exoboot/core/wlan_supplicant_time.c" \
    "$root/exoboot/core/wlan_supplicant_memory.c" -o "$out/owner"
for mode in 0 1 2 3; do "$out/owner" "$mode"; done
