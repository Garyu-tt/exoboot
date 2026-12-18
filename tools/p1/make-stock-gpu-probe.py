#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a diagnostic initramfs for an unchanged Ubuntu kernel/GPU module pair.

Reuses the original Alpine archive and the existing preservation/CPIO builder.
Only two original Ubuntu modules are decompressed; their ELF and signature
bytes are not modified. No package install, host mount, host insmod or device
operation is performed. This is a driver diagnostic, not a full distro desktop.
"""
import argparse
import gzip
import importlib.util
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tarfile

sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("alpine_preservation", Path(__file__).with_name("make-alpine-rootfs.py"))
alpine = importlib.util.module_from_spec(spec)
spec.loader.exec_module(alpine)
sha, require = alpine.sha, alpine.require

KERNEL = "6.8.0-151-generic"
KERNEL_SHA = "fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"
PACKAGE_SHA = "b1784b7a049c8b1841bcb464bb2b8d101a0c265bf2263059d815bef1f4aed91a"
CONFIG_SHA = "2a95703373dff24b38861577b0cd79869e2fd7470ed532dca4ec34b37a7701b4"
MODULES = (
    ("kernel/drivers/virtio/virtio_dma_buf.ko.zst", "868b88d80b598d2f36ff8d199a3182d3e7f1d5cdc76ed4149ef946925a0fc2fe", "virtio_dma_buf", ""),
    ("kernel/drivers/gpu/drm/virtio/virtio-gpu.ko.zst", "81f0462f73d92d08c699a9a33a33a6f08957bbd6e7576d831b4d8c4e3f83a89a", "virtio_gpu", "virtio_dma_buf"),
)
IMAGE = "initramfs-p1-stock-gpu-6.8.0-151.cpio.gz"

INIT = b"""#!/p1/busybox sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root TERM=vt100 LC_ALL=C PS1='skrillex-stock-gpu# '
exec </dev/console >/dev/console 2>&1
failed=0
/p1/busybox mount -t devtmpfs devtmpfs /dev || failed=1
/p1/busybox mkdir -p /dev/pts || failed=1
/p1/busybox mount -t proc proc /proc || failed=1
/p1/busybox mount -t sysfs sysfs /sys || failed=1
/p1/busybox mount -t devpts devpts /dev/pts || failed=1
printf 'P1GPU-BEGIN:@NONCE@\\n'
probe() {
    stage="$1"; shift
    printf 'P1GPU-PROBE:@NONCE@ stage=%s begin\\n' "$stage"
    "$@"
    result=$?
    printf 'P1GPU-PROBE:@NONCE@ stage=%s exit=%s\\n' "$stage" "$result"
    [ "$result" = 0 ] || failed=1
}
probe release /bin/cat /etc/alpine-release
probe uname /bin/busybox uname -a
release="$(/bin/busybox uname -r)" || failed=1
[ "$release" = '6.8.0-151-generic' ] || failed=1
probe module-hashes /bin/busybox sha256sum -c /p1/gpu-modules.sha256
if [ "$failed" = 0 ]; then
    probe dma-buf-insmod /bin/busybox insmod /p1/gpu-modules/virtio_dma_buf.ko
fi
if [ "$failed" = 0 ]; then
    probe gpu-insmod /bin/busybox insmod /p1/gpu-modules/virtio-gpu.ko
fi
bound=0
virgl=0
for device in /sys/bus/virtio/devices/*; do
    [ -r "$device/device" ] || continue
    identifier="$(/bin/cat "$device/device")" || continue
    [ "$identifier" = '0x0010' ] || continue
    driver="$(/bin/busybox readlink "$device/driver")" || driver=unbound
    features="$(/bin/cat "$device/features")" || features=unreadable
    path="$(/bin/busybox readlink -f "$device")" || path=unreadable
    printf 'P1GPU-DEVICE:@NONCE@ path=%s driver=%s features=%s\\n' "$path" "$driver" "$features"
    case "$driver" in */virtio_gpu) bound=1 ;; esac
    case "$features" in 1*) virgl=1 ;; esac
done
card=0
render=0
for node in /dev/dri/card*; do [ -c "$node" ] && card=1; done
for node in /dev/dri/renderD*; do [ -c "$node" ] && render=1; done
[ "$bound" = 1 ] && [ "$card" = 1 ] || failed=1
printf 'P1GPU-OBSERVED:@NONCE@ bound=%s card=%s advertised-virgl=%s render-node=%s\\n' "$bound" "$card" "$virgl" "$render"
/bin/busybox ls -l /dev/dri
for item in /sys/class/drm/card*/device/uevent /sys/class/drm/card*-*/status /sys/class/drm/card*-*/modes; do
    [ -r "$item" ] || continue
    printf 'P1GPU-SYSFS:%s\\n' "$item"
    /bin/cat "$item"
done
printf 'P1GPU-DMESG-BEGIN:@NONCE@\\n'
/bin/busybox dmesg
printf 'P1GPU-DMESG-END:@NONCE@\\n'
if [ "$failed" = 0 ]; then
    printf 'P1GPU-DRIVER-PASS:@NONCE@\\n'
else
    printf 'P1GPU-DRIVER-FAIL:@NONCE@\\n'
fi
printf 'P1GPU-SCOPE:driver-load-only guest-rendering-and-presentation-unqualified\\n'
printf 'P1GPU-END:@NONCE@\\n'
cd /root || cd /
while :; do
    /p1/busybox setsid /p1/busybox cttyhack /bin/sh -i
    /p1/busybox setsid /p1/busybox cttyhack /p1/busybox sh -i
    /p1/busybox sleep 1
done
"""


def build(args):
    require(re.fullmatch(r"[0-9a-f]{32}", args.nonce), "nonce must be 32 lowercase hex characters")
    require(not args.output.exists(), "output must be a new directory")
    kernel, package = args.kernel.read_bytes(), args.modules_deb.read_bytes()
    rootfs, rescue = args.rootfs.read_bytes(), args.rescue_busybox.read_bytes()
    require(sha(kernel) == KERNEL_SHA, "original kernel checksum mismatch")
    require(sha(package) == PACKAGE_SHA, "original module package checksum mismatch")
    require(sha(rootfs) == alpine.ALPINE_SHA, "original Alpine checksum mismatch")
    require(sha(rescue) == alpine.BUSYBOX_SHA, "S27 rescue checksum mismatch")
    wanted = {"lib/modules/" + KERNEL + "/" + name for name, *_ in MODULES}
    wanted.add("boot/config-" + KERNEL)
    result = subprocess.run(["dpkg-deb", "--fsys-tarfile", str(args.modules_deb)],
                            capture_output=True, check=True, timeout=120)
    require(len(result.stdout) <= 256 * 1024**2, "module archive too large")
    selected = {}
    with tarfile.open(fileobj=io.BytesIO(result.stdout), mode="r:") as archive:
        for member in archive:
            name = alpine.canonical(member.name)
            if name in wanted:
                require(member.isfile() and name not in selected, "invalid or duplicate module/config member")
                selected[name] = archive.extractfile(member).read()
    require(set(selected) == wanted, "incomplete original module package")
    config = selected["boot/config-" + KERNEL]
    require(sha(config) == CONFIG_SHA, "original kernel config checksum mismatch")
    required = {"CONFIG_DMA_SHARED_BUFFER": "y", "CONFIG_DRM": "y", "CONFIG_DRM_KMS_HELPER": "y",
                "CONFIG_DRM_GEM_SHMEM_HELPER": "y", "CONFIG_VIRTIO": "y", "CONFIG_VIRTIO_MMIO": "y",
                "CONFIG_VIRTIO_MMIO_CMDLINE_DEVICES": "y", "CONFIG_DRM_VIRTIO_GPU": "m",
                "CONFIG_VIRTIO_DMA_SHARED_BUFFER": "m"}
    parsed = dict(line.split("=", 1) for line in config.decode().splitlines() if line.startswith("CONFIG_") and "=" in line)
    require(all(parsed.get(k) == v for k, v in required.items()), "unexpected module closure/configuration")
    tree = alpine.read_distribution(rootfs)
    preserved = len(tree)
    args.output.mkdir()
    module_dir = args.output / "modules"
    module_dir.mkdir()
    alpine.add(tree, "p1", 0o40755)
    alpine.add(tree, "p1/busybox", 0o100755, rescue)
    alpine.add(tree, "p1/gpu-modules", 0o40755)
    records, checksums = [], []
    for path, digest, name, dependency in MODULES:
        packed = selected["lib/modules/" + KERNEL + "/" + path]
        require(sha(packed) == digest, "original compressed module checksum mismatch")
        unpack = subprocess.run(["zstd", "--decompress", "--stdout", "--quiet"], input=packed,
                                capture_output=True, check=True, timeout=30)
        data = unpack.stdout
        require(64 <= len(data) <= 2 * 1024**2 and data[:6] == b"\x7fELF\x02\x01" and
                struct.unpack_from("<HH", data, 16) == (1, 62), "expected original x86-64 ELF module")
        filename = Path(path).name.removesuffix(".zst")
        target = module_dir / filename
        target.write_bytes(data)
        info = {}
        for field in ("name", "vermagic", "depends", "srcversion", "sig_id", "sig_hashalgo"):
            value = subprocess.check_output(["modinfo", "-F", field, str(target)], text=True).strip()
            info[field] = value
        require(info["name"] == name and info["depends"] == dependency and
                info["vermagic"].startswith(KERNEL + " "), "unexpected module dependency or vermagic")
        guest_path = "p1/gpu-modules/" + filename
        alpine.add(tree, guest_path, 0o100644, data)
        checksums.append(sha(data) + "  /" + guest_path + "\n")
        records.append({"package_member": "lib/modules/" + KERNEL + "/" + path,
            "compressed_bytes": len(packed), "compressed_sha256": sha(packed),
            "guest_path": "/" + guest_path, "elf_bytes": len(data), "elf_sha256": sha(data),
            "modinfo": info, "transformation": "zstd decompression only; complete signed ELF bytes retained"})
    alpine.add(tree, "p1/gpu-modules.sha256", 0o100644, "".join(checksums).encode())
    alpine.add(tree, "init", 0o100755, INIT.replace(b"@NONCE@", args.nonce.encode()))
    if "dev/pts" not in tree:
        alpine.add(tree, "dev/pts", 0o40755)
    for name, mode, major, minor in (("console", 0o20600, 5, 1), ("null", 0o20666, 1, 3),
                                   ("tty", 0o20666, 5, 0), ("ttyS0", 0o20600, 4, 64)):
        alpine.add(tree, "dev/" + name, mode, major=major, minor=minor)
    cpio = b"".join(alpine.entry(name, i, entry) for i, (name, entry) in enumerate(sorted(tree.items()), 1))
    trailer = {"mode": 0, "uid": 0, "gid": 0, "mtime": 0, "data": b"", "major": 0, "minor": 0}
    cpio = alpine.pad(cpio + alpine.entry("TRAILER!!!", 0, trailer), 512)
    buffer = io.BytesIO()
    with gzip.GzipFile(filename="", fileobj=buffer, mode="wb", mtime=0, compresslevel=9) as output:
        output.write(cpio)
    image = buffer.getvalue()
    (args.output / IMAGE).write_bytes(image)
    manifest = {"schema": "p1-original-kernel-gpu-module-diagnostic-v1", "nonce": args.nonce,
        "kernel": {"file": args.kernel.name, "bytes": len(kernel), "sha256": sha(kernel), "modified": False},
        "module_package": {"file": args.modules_deb.name, "bytes": len(package), "sha256": sha(package), "modified": False},
        "module_load_order": records, "kernel_config_sha256": sha(config), "required_kernel_config": required,
        "distribution": {"name": "Alpine Linux 3.25.1 x86_64", "source_sha256": sha(rootfs),
                         "members_preserved": preserved, "original_bytes_changed": False},
        "rescue_busybox_sha256": sha(rescue), "recipe_sha256": sha(Path(__file__).read_bytes()),
        "preservation_helper_sha256": sha(Path(alpine.__file__).read_bytes()),
        "image": {"file": IMAGE, "bytes": len(image), "sha256": sha(image)},
        "cpio": {"bytes": len(cpio), "sha256": sha(cpio)},
        "scope": "Original Ubuntu kernel/module loading with original Alpine userspace and a separate diagnostic init; not a full distribution or graphics acceptance.",
        "guest_execution": False, "physical_execution": False,
        "entries": [{"name": name, **{k: v for k, v in e.items() if k != "data"},
                     "bytes": len(e["data"]), "sha256": sha(e["data"])} for name, e in sorted(tree.items())]}
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps({k: v for k, v in manifest.items() if k != "entries"}, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", type=Path, required=True)
    parser.add_argument("--modules-deb", type=Path, required=True)
    parser.add_argument("--rootfs", type=Path, required=True)
    parser.add_argument("--rescue-busybox", type=Path, required=True)
    parser.add_argument("--nonce", required=True)
    parser.add_argument("output", type=Path)
    build(parser.parse_args())
