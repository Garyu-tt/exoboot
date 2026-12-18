#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Create an isolated ext4 file from the stock installed Ubuntu desktop tree.

Package files stay unchanged. Normal image configuration enables the existing
serial getty and systemd-networkd for a private software-test console/network.
Only a new regular disk-image file is formatted; no block device or host mount
is opened. The installed source tree and previous cold-test inputs are kept.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time

KERNEL = "6.8.0-151-generic"
KERNEL_SHA = "fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"
UUID = "8f40a6a7-43c6-40df-8fe1-000000000002"


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for data in iter(lambda: f.read(1024 * 1024), b""):
            h.update(data)
    return h.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--installation", type=Path, required=True)
    parser.add_argument("--completion-receipt", type=Path, required=True)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    completed = json.loads(args.completion_receipt.read_text())
    source = args.installation.resolve() / "rootfs"
    if completed.get("status") != "STOCK_DESKTOP_ROOTFS_INSTALLED" or completed.get("rootfs") != str(source):
        raise SystemExit("Expected completed stock desktop installation")
    if sha(source / "boot" / ("vmlinuz-" + KERNEL)) != KERNEL_SHA:
        raise SystemExit("Stock kernel differs")
    if sha(source / "var/lib/dpkg/status") != completed["installed_dpkg_status_sha256"]:
        raise SystemExit("Package state changed after installation")
    if os.geteuid() != 0 or shutil.disk_usage(args.output.parent).free < 6 * 1024**3:
        raise SystemExit("Root and sufficient space are required for an independent image file")
    args.output.mkdir()
    root = args.output.resolve() / "rootfs"
    record = {"schema": "p1-stock-ubuntu-desktop-disk-v1",
              "start_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "recipe_sha256": sha(Path(__file__)), "source_rootfs": str(source),
              "completion_receipt_sha256": sha(args.completion_receipt),
              "guest_source_patches": [], "host_mounts": [], "physical_operations": False,
              "disk_bytes": 3 * 1024**3, "filesystem_uuid": UUID, "steps": [], "configuration": []}

    def save():
        (args.output / "result.json").write_text(json.dumps(record, indent=2) + "\n")

    def command(argv, timeout):
        index, begin = len(record["steps"]), time.monotonic()
        stdout, stderr = f"step-{index:02d}.stdout", f"step-{index:02d}.stderr"
        with (args.output / stdout).open("xb") as out, (args.output / stderr).open("xb") as err:
            result = subprocess.run(argv, stdin=subprocess.DEVNULL, stdout=out, stderr=err, timeout=timeout)
        record["steps"].append({"argv": argv, "exit_code": result.returncode,
                                "elapsed_seconds": time.monotonic() - begin,
                                "stdout": stdout, "stderr": stderr,
                                "stdout_sha256": sha(args.output / stdout), "stderr_sha256": sha(args.output / stderr)})
        save()
        if result.returncode:
            raise RuntimeError(f"Disk preparation step {index} failed")

    def configure(name, data):
        path = root / name
        if path.is_symlink():
            raise RuntimeError("Refuse to replace a symlink during image configuration: " + name)
        before = sha(path) if path.exists() else None
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(data)
        path.chmod(0o644)
        record["configuration"].append({"path": name, "before_sha256": before,
                                         "after_sha256": sha(path), "content": data})

    try:
        command(["/usr/bin/cp", "-a", "--reflink=auto", str(source), str(root)], 300)
        configure("etc/hostname", "skrillex-ubuntu\n")
        configure("etc/fstab", "UUID=" + UUID + " / ext4 defaults 0 1\n")
        configure("etc/machine-id", "")
        # Replace the native installation resolver with the standard user-net
        # DNS endpoint. Host DNS contents are never retained in this image.
        configure("etc/resolv.conf", "nameserver 10.0.2.3\n")
        configure("etc/systemd/network/80-virtio.network",
                  "[Match]\nDriver=virtio_net\n\n[Network]\nDHCP=ipv4\nIPv6AcceptRA=no\n")
        configure("etc/systemd/system/serial-getty@ttyS0.service.d/10-p1-console.conf",
                  "[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin root --noclear --keep-baud 115200,57600,38400,9600 - $TERM\n")
        wants = root / "etc/systemd/system/multi-user.target.wants"
        wants.mkdir(parents=True, exist_ok=True)
        networkd = wants / "systemd-networkd.service"
        target = "/usr/lib/systemd/system/systemd-networkd.service"
        if not (root / target.lstrip("/")).is_file():
            raise RuntimeError("Original networkd service missing")
        if networkd.is_symlink():
            if os.readlink(networkd) != target:
                raise RuntimeError("Unexpected existing networkd enablement")
        elif networkd.exists():
            raise RuntimeError("Unexpected networkd path")
        else:
            os.symlink(target, networkd)
        record["configuration"].append({"path": str(networkd.relative_to(root)), "symlink": target})
        verification = root / "run/p1-input-verification"
        if verification.exists():
            shutil.rmtree(verification)
        image = args.output / "ubuntu-desktop.ext4"
        with image.open("xb") as f:
            f.truncate(record["disk_bytes"])
        command(["/usr/sbin/mke2fs", "-t", "ext4", "-F", "-b", "4096", "-m", "0",
                 "-U", UUID, "-L", "P1_UBUNTU", "-E", "lazy_itable_init=0,lazy_journal_init=0",
                 "-d", str(root), str(image)], 300)
        command(["/usr/sbin/e2fsck", "-f", "-n", str(image)], 120)
        if sha(source / "var/lib/dpkg/status") != completed["installed_dpkg_status_sha256"]:
            raise RuntimeError("Source installation package state changed")
        record["source_dpkg_state_unchanged"] = True
        record["kernel"] = {"path": str(root / "boot" / ("vmlinuz-" + KERNEL)), "sha256": KERNEL_SHA}
        initrd = root / "boot" / ("initrd.img-" + KERNEL)
        record["initrd"] = {"path": str(initrd), "bytes": initrd.stat().st_size, "sha256": sha(initrd)}
        record["image"] = {"path": str(image), "bytes": image.stat().st_size, "sha256": sha(image)}
        record["status"] = "STOCK_DESKTOP_DISK_PREPARED"
    except Exception as error:
        record["status"] = "FAILED"
        record["error"] = repr(error)
    record["end_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    save()
    print(json.dumps(record, indent=2), flush=True)
    return 0 if record["status"] == "STOCK_DESKTOP_DISK_PREPARED" else 1


if __name__ == "__main__":
    raise SystemExit(main())
