#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Verify link evidence only, never execute or install the candidate.
set -eu
elf=${1:?Provide candidate ELF}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${NM:-arm-none-eabi-nm}" -u "$elf" >"$tmp/unresolved"
test ! -s "$tmp/unresolved"
"${NM:-arm-none-eabi-nm}" "$elf" >"$tmp/symbols"
for symbol in we_encode we_decode wo_begin wo_poll wo_end wo_ready wo_status wo_peak wst_open wst_close wsr_begin wsr_poll wsr_end wpa_sm_set_pmk wpa_sm_notify_assoc wpa_sm_rx_eapol wso_wall_set os_get_time; do
    grep -Eq "[[:space:]][Tt][[:space:]]+$symbol$" "$tmp/symbols"
done
if grep -Eq '[[:space:]](_sbrk_r|_malloc_r|wpa_auth_.*|exo_lab_.*)$' "$tmp/symbols"; then
    echo 'Unexpected allocator, authenticator or laboratory symbol' >&2
    exit 1
fi
"${READELF:-arm-none-eabi-readelf}" -A "$elf" >"$tmp/attrs"
grep -q 'Tag_CPU_arch: v4T' "$tmp/attrs"
"${STRINGS:-arm-none-eabi-strings}" "$elf" >"$tmp/strings"
grep -Fxq 'WPA2 client linked (offline candidate). Radio unavailable.' "$tmp/strings"
"${SIZE:-arm-none-eabi-size}" "$elf"
printf 'Nyx offline candidate link and UI identity PASS\n'
