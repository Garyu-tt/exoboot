#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Install original signed Ubuntu desktop packages in a separate image tree.

Uses a fresh copy of the prepared native-host package cache. A temporary standard
policy-rc.d denies service starts during image preparation; it is removed after
installation. No guest program or kernel source is patched. No host mount or
physical device operation is performed.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import signal
import subprocess
import time

KERNEL_VERSION = "6.8.0-151-generic"
KERNEL_PACKAGE_VERSION = "6.8.0-151.151"
KERNEL_SHA = "fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"
IMAGE_DEB_SHA = "0100b9df02a44fd4038bf4f0b98e3f8699bfb6c398d8eeac3c607af34f96a2f8"
MODULES_DEB_SHA = "b1784b7a049c8b1841bcb464bb2b8d101a0c265bf2263059d815bef1f4aed91a"
POLICY = b"#!/bin/sh\nprintf '%s\\n' \"$*\" >> /run/p1-service-start-denials.log\nexit 101\n"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--kernel-image-package", type=Path, required=True)
    parser.add_argument("--kernel-modules-package", type=Path, required=True)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if os.geteuid() != 0 or platform.machine() != "x86_64":
        raise SystemExit("Native x86-64 root is required")
    source = json.loads((args.cache / "result.json").read_text())
    if source.get("status") != "SIGNED_STOCK_PACKAGE_DOWNLOAD_PASS":
        raise SystemExit("Prepared stock package cache has no successful receipt")
    if sha(args.kernel_image_package) != IMAGE_DEB_SHA or sha(args.kernel_modules_package) != MODULES_DEB_SHA:
        raise SystemExit("Pinned original kernel package differs")
    if sha(args.cache / "rootfs/var/lib/dpkg/status") != source["original_dpkg_status_sha256"]:
        raise SystemExit("Source package cache no longer has the original base status")
    if shutil.disk_usage(args.output.parent).free < 8 * 1024**3:
        raise SystemExit("Insufficient space for an independent desktop image tree")
    args.output.mkdir()
    root = args.output.resolve() / "rootfs"
    # Ubuntu's kernel package only recommends an initramfs implementation.
    # Request the stock implementation explicitly with --no-install-recommends.
    packages = [*source["requested_packages"], "initramfs-tools",
                f"linux-image-{KERNEL_VERSION}={KERNEL_PACKAGE_VERSION}",
                f"linux-modules-{KERNEL_VERSION}={KERNEL_PACKAGE_VERSION}"]
    record = {"schema": "p1-stock-ubuntu-desktop-install-v1", "start_utc": utc(),
              "recipe_sha256": sha(Path(__file__)), "source_cache_receipt_sha256": sha(args.cache / "result.json"),
              "native_host_architecture": platform.machine(), "guest_execution": False,
              "skrillex_execution": False, "physical_execution": False, "host_mounts": [],
              "requested_packages": packages, "steps": []}

    def save():
        (args.output / "result.json").write_text(json.dumps(record, indent=2) + "\n")

    def in_root():
        os.chroot(root)
        os.chdir("/")

    def command(argv, timeout, *, chroot=True):
        index, begin = len(record["steps"]), time.monotonic()
        stdout, stderr = f"step-{index:02d}.stdout", f"step-{index:02d}.stderr"
        env = {"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", "HOME": "/root", "LC_ALL": "C",
               "DEBIAN_FRONTEND": "noninteractive"}
        timed_out = False
        with (args.output / stdout).open("xb") as out, (args.output / stderr).open("xb") as err:
            child = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                     preexec_fn=in_root if chroot else None,
                                     env=env, start_new_session=True)
            try:
                status = child.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                timed_out = True
                os.killpg(child.pid, signal.SIGTERM)
                try:
                    status = child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    os.killpg(child.pid, signal.SIGKILL)
                    status = child.wait()
        record["steps"].append({"argv": argv, "chroot": chroot, "pid": child.pid,
                                "exit_code": status, "timeout": timed_out,
                                "elapsed_seconds": time.monotonic() - begin,
                                "stdout": stdout, "stderr": stderr,
                                "stdout_sha256": sha(args.output / stdout),
                                "stderr_sha256": sha(args.output / stderr)})
        save()
        if status or timed_out:
            raise RuntimeError(f"Stock installation command failed at step {index}")

    policy = root / "usr/sbin/policy-rc.d"
    created_policy = False
    try:
        # cp -a preserves original device nodes, symlinks, hardlinks and owners.
        command(["/usr/bin/cp", "-a", "--reflink=auto", str(args.cache.resolve() / "rootfs"), str(root)],
                300, chroot=False)
        root.chmod(0o755)
        if policy.exists() or policy.is_symlink():
            raise RuntimeError("Unexpected existing service policy; preserve it for review")
        with policy.open("xb") as f:
            f.write(POLICY)
        policy.chmod(0o755)
        created_policy = True
        record["temporary_service_policy_sha256"] = sha(policy)
        cache = root / "var/cache/apt/archives"
        for package in (args.kernel_image_package, args.kernel_modules_package):
            target = cache / package.name
            if target.exists() and sha(target) != sha(package):
                raise RuntimeError("Kernel cache basename collision")
            if not target.exists():
                shutil.copyfile(package, target)
        command(["/usr/bin/apt-get", "--download-only", "--yes", "--no-install-recommends",
                 "install", *packages], 1800)
        # Pin package and signed index bytes before installation. Hardlinking
        # the owned copies preserves them even if APT removes a cache name.
        for relative, destination in (("var/cache/apt/archives", "packages"),
                                       ("var/lib/apt/lists", "indices")):
            output = args.output / destination
            output.mkdir()
            entries = []
            for path in sorted((root / relative).iterdir()):
                if path.name == "lock" or not path.is_file() or path.is_symlink():
                    continue
                os.link(path, output / path.name)
                entries.append({"file": path.name, "bytes": path.stat().st_size, "sha256": sha(path)})
            record[destination] = entries
        save()
        command(["/usr/bin/apt-get", "--no-download", "--yes", "--no-install-recommends",
                 "install", *packages], 1800)
        command(["/usr/bin/dpkg", "--audit"], 60)
        command(["/usr/bin/dpkg-query", "--show", "--showformat=${binary:Package}\t${Version}\t${db:Status-Abbrev}\n"], 60)
        command(["/usr/bin/dpkg", "--verify"], 120)
        kernel = root / "boot" / ("vmlinuz-" + KERNEL_VERSION)
        if sha(kernel) != KERNEL_SHA:
            raise RuntimeError("Installed original kernel differs from the accepted package")
        record["installed_kernel_sha256"] = sha(kernel)
        initrd = root / "boot" / ("initrd.img-" + KERNEL_VERSION)
        if not initrd.exists():
            command(["/usr/sbin/update-initramfs", "-c", "-k", KERNEL_VERSION], 900)
        record["stock_tools_generated_initrd"] = {"bytes": initrd.stat().st_size, "sha256": sha(initrd)}
        record["installed_dpkg_status_sha256"] = sha(root / "var/lib/dpkg/status")
        # Keep package archives in the separate retained input directory;
        # avoid wasting the final guest filesystem on a duplicate cache.
        for package in cache.glob("*.deb"):
            package.unlink()
        record["status"] = "STOCK_DESKTOP_ROOTFS_INSTALLED"
    except Exception as error:
        record["status"] = "FAILED"
        record["error"] = repr(error)
    finally:
        if created_policy:
            if not policy.is_file() or policy.is_symlink() or sha(policy) != hashlib.sha256(POLICY).hexdigest():
                record["status"] = "FAILED"
                record["error"] = "Temporary service policy unexpectedly changed; left for review"
            else:
                policy.unlink()
                record["temporary_service_policy_removed"] = True
        denied = root / "run/p1-service-start-denials.log"
        if denied.exists():
            shutil.copyfile(denied, args.output / "service-start-denials.log")
            record["service_start_denials_sha256"] = sha(denied)
            denied.unlink()
        record["end_utc"] = utc()
        save()
    print(json.dumps({k: v for k, v in record.items() if k not in ("packages", "indices")}, indent=2), flush=True)
    return 0 if record["status"] == "STOCK_DESKTOP_ROOTFS_INSTALLED" else 1


if __name__ == "__main__":
    raise SystemExit(main())
