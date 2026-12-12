#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Host-only witness: synthetic ISO around the original, signed Debian GRUB.
# Run from this checkout:
# bash tools/verify-signed-grub-iso.sh GRUB.efi Debian-ca.der /path/to/skrillex
# Obtain the pinned GRUB and CA from authenticated Debian APT. Requires
# Linux file sealing, system Python (or PYTHON3 with seal support), a C toolchain,
# sbverify, dosfstools,
# mtools and genisoimage. No physical disk, deployment or firmware changes.
set -euo pipefail
if (( $# != 3 )); then
    echo "usage: $0 GRUB.efi Debian-ca.der /path/to/skrillex" >&2
    exit 2
fi
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
IFS= read -r -d '' grub < <(realpath -e -z -- "$1")
IFS= read -r -d '' ca < <(realpath -e -z -- "$2")
IFS= read -r -d '' skr < <(realpath -e -z -- "$3")
python=${PYTHON3:-/usr/bin/python3}
for tool in cc "$python" make sha256sum sbverify mkfs.fat mmd mcopy genisoimage; do
    command -v "$tool" >/dev/null || { echo "missing tool: $tool" >&2; exit 2; }
done
if ! "$python" -c 'import fcntl, os; (os.memfd_create, os.MFD_CLOEXEC, os.MFD_ALLOW_SEALING, fcntl.F_ADD_SEALS, fcntl.F_SEAL_WRITE, fcntl.F_SEAL_GROW, fcntl.F_SEAL_SHRINK, fcntl.F_SEAL_SEAL)' 2>/dev/null; then
    echo "Python must support Linux memfd file sealing: $python" >&2
    exit 2
fi
assert_digest() {
    local actual
    actual=$(sha256sum < "$1")
    if [[ "${actual%% *}" != "$2" ]]; then
        echo "input digest mismatch: $1" >&2
        return 1
    fi
}
assert_digest "$grub" 970bccf30d50a10b6f8559474a8de0f61218431c0f969a22231f8c8542573565
assert_digest "$ca" 079646974bce09b1f04da67bd722d1fb0947ae4c4010bccdbba52d5b23cbf1a2
# Only replay the known lab source; do not borrow artifacts from a working tree.
skr_commit=82a7a826eed7236c8a9a9f0cea73b3762789dfda
temp_dir=$(mktemp -d)
trap 'rm -rf -- "$temp_dir"' EXIT
mkdir "$temp_dir/skr" "$temp_dir/tree"
git -C "$skr" archive "$skr_commit" | tar -x -C "$temp_dir/skr"
make -C "$temp_dir/skr" -j2 build/debian-grub-entry build/debian-grub-map
truncate -s 16M "$temp_dir/tree/boot.img"
mkfs.fat -F 16 -s 1 "$temp_dir/tree/boot.img"
mmd -i "$temp_dir/tree/boot.img" ::/EFI ::/EFI/BOOT
mcopy -i "$temp_dir/tree/boot.img" "$grub" ::/EFI/BOOT/BOOTX64.EFI
genisoimage -quiet -e boot.img -no-emul-boot -boot-load-size 32768 \
    -o "$temp_dir/grub.iso" "$temp_dir/tree"
cat >"$temp_dir/read.c" <<'EOF_C'
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include "efi_image.h"
#include "fat_boot.h"

static int read_iso(void *f, uint64_t offset, void *p, size_t n) {
    return offset > INT64_MAX || fseeko(f, (off_t)offset, SEEK_SET) || fread(p, 1, n, f) != n;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    FILE *iso = fopen(argv[1], "rb");
    if (!iso || fseeko(iso, 0, SEEK_END)) return 2;
    off_t size = ftello(iso);
    if (size <= 0 || size % 2048) return 2;
    unsigned char optical[2048], fat_sector[512];
    const struct exo_block_ops ops = {read_iso, 0, 0};
    const struct exo_block source = {&ops, iso, (uint64_t)size / 2048, 2048, 1};
    struct exo_block boot;
    struct exo_et_catalog catalog;
    struct exo_efi_image image;
    struct exo_fat fat;
    struct exo_fat_entry entry;
    if (exo_et_inspect(&source, optical, sizeof optical, &catalog)) return 3;
    unsigned index = 0;
    while (index < catalog.count && catalog.entries[index].platform != EXO_ET_EFI) ++index;
    if (index == catalog.count ||
        exo_efi_image_attach(&image, &boot, &source, index, optical, sizeof optical)) return 4;
    if (exo_fat_open(&fat, &boot, fat_sector, sizeof fat_sector) ||
        exo_fat_boot_entry(&fat, 0, &entry)) return 5;
    if (!entry.size || entry.size > 8u*1024u*1024u) return 6;
    unsigned char *out = malloc(entry.size);
    size_t used = 0;
    if (!out || exo_fat_read_file(&fat, &entry, out, entry.size, &used) || used != entry.size) return 7;
    FILE *file = fopen(argv[2], "wbx");
    if (!file || fwrite(out, 1, used, file) != used || fclose(file)) return 8;
    free(out);
    if (fclose(iso)) return 9;
    printf("Exoboot FAT%u ISO extraction: %zu bytes\n", fat.bits, used);
    return 0;
}
EOF_C
cc -std=c11 -Wall -Wextra -Werror -I"$repo/exoboot/storage" "$temp_dir/read.c" -o "$temp_dir/exo-read"
"$temp_dir/exo-read" "$temp_dir/grub.iso" "$temp_dir/from-iso.efi"
cmp -- "$grub" "$temp_dir/from-iso.efi"
# The verified host harness receives the extracted bytes, not the package file.
"$python" "$temp_dir/skr/experiments/efi_host/debian_grub_preflight.py" --next-service \
    "$temp_dir/from-iso.efi" "$ca" | tee "$temp_dir/replay.log"
grep -Fq 'Entry stop: retired=1962 RIP=0x150fb ' "$temp_dir/replay.log"
grep -Fq 'Entry indirect call: R15=0x0 offset=0x48 target unavailable' "$temp_dir/replay.log"
test "$(grep -c '^Entry runtime query:' "$temp_dir/replay.log")" -eq 1
grep -Fxq 'Entry runtime query: SecureBoot global GUID size=0 attrs_arg=null data_arg=null (not dispatched)' "$temp_dir/replay.log"
printf '%s\n' 'Signed GRUB ISO bridge witness passed (pre-menu diagnostic only).'
