#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
set -eu
if [ "$#" -ne 3 ]; then
    echo "usage: $0 STRINGS SELECTED NYX_BIN" >&2
    exit 2
fi
inspector=$1
selected=$2
image=$3
case "$selected" in
    native-v4|native-fixed128|native-profile|native-live) ;;
    *) echo "Unknown Profile15 variant: $selected" >&2; exit 2 ;;
esac
test -s "$image"
export LC_ALL=C
paths=$(mktemp)
trap 'rm -f "$paths"' EXIT
"$inspector" -a "$image" > "$paths"
for suffix in .bin .bin.part; do
    wanted="skrillex/linux-direct-elf4-${selected}${suffix}"
    if ! grep -Fxq -- "$wanted" "$paths"; then
        echo "Linked Nyx is missing $wanted" >&2
        exit 1
    fi
    for other in native-v4 native-fixed128 native-profile native-live; do
        [ "$other" = "$selected" ] && continue
        unwanted="skrillex/linux-direct-elf4-${other}${suffix}"
        if grep -Fxq -- "$unwanted" "$paths"; then
            echo "Linked Nyx contains unexpected path $unwanted" >&2
            exit 1
        elif [ "$?" -ne 1 ]; then
            echo "Could not inspect linked Nyx path $unwanted" >&2
            exit 1
        fi
    done
done
