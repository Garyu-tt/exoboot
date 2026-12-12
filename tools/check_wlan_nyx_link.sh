#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Offline link audit against Nyx objects. No bin conversion or deployment.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
station=$(realpath "${1:?Provide the station-only ARM object}")
out="$root/build/wlan-nyx-audit"
mkdir -p "$out"
cat >"$out/audit.mk" <<'MAKE'
.PHONY: wlan-link-audit
wlan-link-audit: $(OBJS)
	$(CC) $(LDFLAGS) -T $(SOURCEDIR)/link.ld $(OBJS) "$(WLAN_STATION)" -Wl,-u,wst_open,-u,wst_close,-u,wsr_begin,-u,wsr_poll,-u,wsr_end,-u,wpa_sm_set_pmk,-u,wpa_sm_notify_assoc,-u,wpa_sm_rx_eapol,-u,wso_wall_set,-u,os_get_time -Wl,-Map,"$(WLAN_AUDIT)/nyx-station.map" -o "$(WLAN_AUDIT)/nyx-station.elf"
MAKE
make -C "$root/nyx" -f Makefile -f "$out/audit.mk" wlan-link-audit \
    WLAN_STATION="$station" WLAN_AUDIT="$out" NYXECHO=echo
"${NM:-arm-none-eabi-nm}" -u "$out/nyx-station.elf" >"$out/unresolved.txt"
test ! -s "$out/unresolved.txt"
"${NM:-arm-none-eabi-nm}" "$out/nyx-station.elf" >"$out/symbols.txt"
for symbol in wst_open wst_close wsr_begin wsr_poll wsr_end wpa_sm_set_pmk wpa_sm_notify_assoc wpa_sm_rx_eapol wso_wall_set os_get_time; do
    grep -Eq "[[:space:]][Tt][[:space:]]+$symbol$" "$out/symbols.txt"
done
if grep -Eq '[[:space:]](_sbrk_r|_malloc_r|wpa_auth_.*|exo_lab_.*)$' "$out/symbols.txt"; then
    echo 'Unexpected allocator, authenticator or laboratory symbol' >&2
    exit 1
fi
"${SIZE:-arm-none-eabi-size}" "$out/nyx-station.elf"
printf 'Nyx station link audit PASS (ELF only, not deployable)\n'
